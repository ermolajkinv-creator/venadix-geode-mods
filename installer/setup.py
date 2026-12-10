"""Install WinterOS to an inactive ext4 partition from a verified CachyOS bootstrap."""
import contextlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import uuid

from branding import deploy
from image import check_source, SFS
from transaction import AREA, activate, rollback

ESP_TYPE = 'c12a7328-f81f-11d2-ba4b-00a0c93ec93b'
LINUX_TYPES = {'0fc63daf-8483-4772-8e79-3d69d8477de4', '4f68bce3-e8cd-4db1-96e7-fbcaf984b709'}


def run(*args, **kw):
    return subprocess.run([str(x) for x in args], check=True, **kw)


def output(*args):
    return run(*args, stdout=subprocess.PIPE, text=True).stdout.strip()


def devices():
    fields = 'PATH,PKNAME,TYPE,FSTYPE,PARTTYPE,PARTUUID,UUID,MOUNTPOINTS,RO,RM,SIZE'
    return json.loads(output('lsblk', '--list', '--json', '--paths', '--bytes', '--output', fields))['blockdevices']


def available(row, kind):
    if row['type'] != 'part' or row['ro'] or row['rm'] or not row['uuid'] or not row['partuuid']:
        return False
    if kind == 'root':
        return (row['fstype'] == 'ext4' and row['parttype'] in LINUX_TYPES
                and not any(row['mountpoints'] or []) and not holders(row['path'])
                and not mounted_by_host(row['path']))
    return row['fstype'] == 'vfat' and row['parttype'] == ESP_TYPE


def mounted_by_host(path):
    device = os.stat(path).st_rdev
    number = f"{os.major(device)}:{os.minor(device)}"
    return any(line.split()[2] == number for line in Path('/proc/1/mountinfo').read_text().splitlines())


def holders(path):
    return any((Path('/sys/class/block') / Path(path).name / 'holders').iterdir())


def choose(rows, title):
    if not rows:
        raise ValueError(f'Нет подходящего раздела: {title}. Проверь вывод lsblk -f.')
    print(title)
    for i, row in enumerate(rows, 1):
        print(f"  {i}. {row['path']}   {row['size'] / 2**30:.1f} ГиБ   {row['fstype']}   UUID {row['uuid']}")
    n = input('Номер (Enter — отмена): ').strip()
    if not n.isdecimal() or not 1 <= int(n) <= len(rows):
        raise ValueError('Выбор отменён.')
    return rows[int(n) - 1]


def validate_rows(root, esp=None):
    rows = devices()
    selections = [(root, 'root')]
    if esp:
        selections.append((esp, 'efi'))
    for chosen, kind in selections:
        matches = [r for r in rows if r['uuid'] == chosen['uuid']]
        if len(matches) != 1 or any(matches[0][key] != chosen[key]
                                   for key in ('path', 'partuuid', 'pkname', 'size')):
            raise ValueError('Список дисков изменился или UUID неоднозначен.')
        if not available(matches[0], kind):
            raise ValueError(f"Раздел занят: {chosen['path']}")
    if esp and (root['pkname'] != esp['pkname'] or root['path'] == esp['path']):
        raise ValueError('EFI и целевой раздел должны находиться на одном диске.')


@contextlib.contextmanager
def mount(src, dst, *opts, recursive=False):
    dst.mkdir(parents=True, exist_ok=True)
    run('mount', *opts, src, dst)
    try:
        yield dst
    finally:
        run('umount', *(['-R'] if recursive else []), dst)


def plain_file(parent, relative):
    file = parent / relative
    if parent not in file.resolve().parents or not file.is_file():
        return ''
    with file.open('r', errors='replace') as f:
        return f.read(16384)


def system_name(root):
    for rel in ('usr/lib/os-release', 'etc/os-release'):
        data = plain_file(root, rel)
        if data:
            fields = dict(line.split('=', 1) for line in data.splitlines() if '=' in line)
            return tuple(fields.get(k, '').strip('"') for k in ('ID', 'PRETTY_NAME'))
    return '', ''


def boot_registration(root, esp, relative):
    number = (Path('/sys/class/block') / Path(esp['path']).name / 'partition').read_text().strip()
    run('efibootmgr', '--create', '--disk', root['pkname'], '--part', number,
        '--label', 'WinterOS', '--loader', chr(92) + str(relative).replace('/', chr(92)))


def stage_root(w, area, media, root, esp, profile, username, read):
    # All temporary mounts live in an isolated mount namespace. Package manager
    # state, mirror configuration, and signing keys come from the selected ISO.
    lower = w / 'base'
    upper, work = area / 'upper', area / 'work'
    upper.mkdir()
    work.mkdir()
    with contextlib.ExitStack() as stack:
        m = lambda *a, **k: stack.enter_context(mount(*a, **k))
        m(media / SFS.lstrip('/'), lower, '-t', 'squashfs', '-o', 'loop,ro')
        boot = m('overlay', w / 'bootstrap', '-t', 'overlay', '-o',
                 f'lowerdir={lower},upperdir={upper},workdir={work}')
        m('/dev', boot / 'dev', '--rbind', recursive=True)
        m('/sys', boot / 'sys', '--rbind', recursive=True)
        m('proc', boot / 'proc', '-t', 'proc')
        m('tmpfs', boot / 'run', '-t', 'tmpfs', '-o', 'mode=755,nosuid,nodev')
        if Path('/run/udev').is_dir():
            m('/run/udev', boot / 'run/udev', '--bind')
        m(media / 'winter', boot / 'winter', '--bind')
        m(area / 'new', boot / 'mnt', '--bind')
        scratch = area / 'stage'
        scratch.mkdir()
        (scratch / 'provision.sh').write_bytes(read('provision.sh'))
        deploy(read, scratch / 'branding', 'root', branding_only=True)
        for directory in [scratch / 'branding', *(scratch / 'branding').rglob('*')]:
            if directory.is_dir():
                directory.chmod(0o755)
        m(scratch, boot / 'winter-stage', '--bind')
        resolver = boot / 'etc/resolv.conf'
        resolver.unlink(missing_ok=True)
        shutil.copyfile('/etc/resolv.conf', resolver)
        run('unshare', '--pid', '--fork', '--kill-child', 'chroot', boot, '/usr/bin/env', '-i', 'HOME=/root', 'PATH=/usr/local/bin:/usr/bin',
            'TERM=' + os.environ.get('TERM', 'linux'), '/bin/bash', '/winter-stage/provision.sh',
            profile, username, root['uuid'], esp['uuid'])


def area_ok(area):
    st = area.lstat()
    return stat.S_ISDIR(st.st_mode) and st.st_uid == 0 and stat.S_IMODE(st.st_mode) == 0o700


def previous_attempt(area):
    if not os.path.lexists(area):
        return
    if not area_ok(area):
        raise ValueError(f'На разделе уже занят служебный путь {AREA}.')
    marker = area / 'building'
    previous = area / 'previous'
    if (marker.is_file() and not marker.is_symlink() and marker.read_text() == 'WinterOS Setup 1\n'
            and not (area/'state.json').exists() and previous.is_dir() and not any(previous.iterdir())):
        if input('Очистить файлы незавершённой подготовки WinterOS? Введите ДА: ') == 'ДА':
            shutil.rmtree(area)
            return
    raise ValueError(f'Найден предыдущий сеанс в {AREA}. При прерванном переключении используй recover.')


def install(source, read):
    if not Path('/sys/firmware/efi/efivars').is_dir():
        raise ValueError('Требуется загрузить компьютер в режиме UEFI.')
    sb = Path('/sys/firmware/efi/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c')
    if not sb.is_file() or sb.read_bytes()[4:5] != b'\x00':
        raise ValueError('Для неподписанного загрузчика WinterOS требуется выключенный Secure Boot.')
    for tool in ('lsblk', 'mount', 'umount', 'chroot', 'efibootmgr'):
        if not shutil.which(tool):
            raise ValueError(f'Не найдена программа {tool}')
    output('efibootmgr')
    live = Path('/run/archiso/bootmnt')
    if source is not None:
        check_source(source)
    else:
        status = output('findmnt', '-rn', '--mountpoint', live, '-o', 'FSTYPE,OPTIONS').split()
        if (len(status) != 2 or status[0] != 'iso9660' or 'ro' not in status[1].split(',')
                or not (live/'winter/root/usr/local/bin/winter-ai').is_file()):
            raise ValueError('Из установленной системы укажи исходный ISO WinterOS 0.1.3.')
        print('Источник: загруженный Live-носитель WinterOS.')
    rows = devices()
    root = choose([d for d in rows if available(d, 'root')], 'Целевой раздел Nyarch')
    esp = choose([d for d in rows if d['pkname'] == root['pkname'] and available(d, 'efi')],
                 'Существующий раздел EFI (сохраняется)')
    validate_rows(root, esp)
    with tempfile.TemporaryDirectory(prefix='winter-setup-', dir='/run') as temp:
        w = Path(temp)
        with mount(root['path'], w/'info', '-t', 'ext4', '-o', 'ro,noload,nosuid,nodev,noexec') as info:
            osid, name = system_name(info)
            print(f"На {root['path']}: {name or 'Linux не опознан'}, свободно {shutil.disk_usage(info).free/2**30:.1f} ГиБ.")
            if osid not in ('arch', 'nyarch', 'nyarchlinux') and any(p.name != 'lost+found' for p in info.iterdir()):
                raise ValueError('Для замены выбери Nyarch/Arch или пустой раздел ext4.')
        username = input('Имя нового пользователя: ').strip()
        if not re.fullmatch('[a-z_][a-z0-9_-]{0,30}', username) or username in ('root','nobody'):
            raise ValueError('Нужно обычное имя пользователя латиницей.')
        profile = input('Полный комплект окружений [Enter] или только GNOME и ИИ [g]? ').strip().lower()
        if profile not in ('','g'):
            raise ValueError('Выбор отменён.')
        print(f"WinterOS будет загружаться с {root['path']}. Прежние файлы останутся в /{AREA}/previous.\n"
              f"Загрузчик WinterOS будет добавлен на {esp['path']} и в меню UEFI. Разделы не форматируются.")
        if input(f"Для установки введи полный PARTUUID раздела Nyarch: {root['partuuid']}\n> ").lower() != root['partuuid'].lower():
            raise ValueError('Установка отменена.')
        validate_rows(root, esp)
        medium = mount(source,w/'iso','-t','iso9660','-o','loop,ro,nodev,nosuid') if source is not None else contextlib.nullcontext(live)
        with medium as media, \
             mount(root['path'], w/'target', '-t','ext4') as target:
            area = target / AREA
            previous_attempt(area)
            area.mkdir(mode=0o700)
            for name in ('new','previous'):
                (area/name).mkdir()
            (area/'building').write_text('WinterOS Setup 1\n')
            stage_root(w, area, media, root, esp, 'full' if not profile else 'gnome', username, read)
            # Known private build trees only; both overlay mounts have closed.
            shutil.rmtree(area/'work')
            shutil.rmtree(area/'upper')
            run('sync','-f', target)
            relative = Path('EFI') / ('WinterOS-' + str(uuid.uuid4())[:8]) / 'grubx64.efi'
            with mount(esp['path'], w/'efi','-t','vfat','-o','umask=0077') as efi:
                final = efi / relative
                final.parent.mkdir(parents=True, exist_ok=False)
                shutil.copyfile(area/'stage/loader.efi', final)
                run('sync','-f',efi)
            if mounted_by_host(root['path']):
                raise ValueError('Целевой раздел подключён вне установщика. Старая система сохранена.')
            (area/'efi-path').write_text(str(relative)+'\n')
            run('sync','-f',target)
            activate(target)
            try:
                boot_registration(root, esp, relative)
            except subprocess.CalledProcessError:
                print(f'WinterOS установлена. Для запуска выбери в UEFI файл {relative}.')
                return
            print('WinterOS установлена. После перезагрузки выбери WinterOS и войди в GNOME.')


def recover():
    rows = devices()
    root = choose([d for d in rows if available(d,'root')], 'Раздел с прерванной установкой')
    validate_rows(root)
    with tempfile.TemporaryDirectory(dir='/run') as t:
        path=Path(t)
        with mount(root['path'],path,'-o','ro,noload') as target:
            if not area_ok(target/AREA):
                raise ValueError('Каталог установки не найден.')
            state=json.loads((target/AREA/'state.json').read_text())
            print('Состояние:',state['phase'])
        if input(f"Для возврата прежних файлов введи {root['partuuid']}: ") != root['partuuid']:
            raise ValueError('Отменено.')
        validate_rows(root)
        with mount(root['path'],path,'-t','ext4') as target:
            rollback(target)
            print('Исходные файлы возвращены.')
