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


def stage_root(w, area, media, root, esp, profile, username, read, *, resume=False):
    # All temporary mounts live in an isolated mount namespace. Package manager
    # state, mirror configuration, and signing keys come from the selected ISO.
    lower = w / 'base'
    # A resumed installation always uses a new bootstrap; never run code from
    # an interrupted attempt's writable system overlay or script directory.
    build = w if resume else area
    upper, work = build / 'upper', build / 'work'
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
        scratch = build / 'stage'
        scratch.mkdir()
        (scratch / 'provision.sh').write_bytes(read('provision.sh'))
        if not resume:
            deploy(read, scratch / 'root', 'root')
            for directory in [scratch / 'root', *(scratch / 'root').rglob('*')]:
                if directory.is_dir():
                    directory.chmod(0o755)
        m(scratch, boot / 'winter-stage', '--bind')
        if not resume:
            resolver = boot / 'etc/resolv.conf'
            resolver.unlink(missing_ok=True)
            shutil.copyfile('/etc/resolv.conf', resolver)
        run('unshare', '--pid', '--fork', '--kill-child', 'chroot', boot, '/usr/bin/env', '-i', 'HOME=/root', 'PATH=/usr/local/bin:/usr/bin',
            'TERM=' + os.environ.get('TERM', 'linux'), '/bin/bash', '/winter-stage/provision.sh',
            profile, username, root['uuid'], esp['uuid'], *(['--resume-services'] if resume else []))
    return scratch / 'loader.efi'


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
        if plain_file(area / 'new', 'etc/sudoers.d/10-winter-wheel') and system_name(area / 'new')[0] == 'winteros':
            print('При сбое после ввода пароля режим resume может завершить эту установку без повторной загрузки.')
        if input('Очистить файлы незавершённой подготовки WinterOS? Введите ДА: ') == 'ДА':
            shutil.rmtree(area)
            return
    raise ValueError(f'Найден предыдущий сеанс в {AREA}. При прерванном переключении используй recover.')


def install_medium(source):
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
    return live


def install(source, read):
    live = install_medium(source)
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
            loader = stage_root(w, area, media, root, esp, 'full' if not profile else 'gnome', username, read)
            finish(w, target, root, esp, loader)


def finish(w, target, root, esp, loader):
    area = target / AREA
    # Known private build trees only; both overlay mounts have closed.
    for name in ('work', 'upper'):
        if os.path.lexists(area / name):
            shutil.rmtree(area / name)
    run('sync','-f', target)
    if mounted_by_host(root['path']):
        raise ValueError('Целевой раздел подключён вне установщика. Старая система сохранена.')
    relative = Path('EFI') / ('WinterOS-' + str(uuid.uuid4())[:8]) / 'grubx64.efi'
    with mount(esp['path'], w/'efi','-t','vfat','-o','umask=0077') as efi:
        final = efi / relative
        final.parent.mkdir(parents=True, exist_ok=False)
        shutil.copyfile(loader, final)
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


def staged_settings(target, root, read):
    """Recognize the original installer *after* account and system setup."""
    area = target / AREA
    if not os.path.lexists(area) or not area_ok(area):
        raise ValueError('На разделе нет защищённой папки прежней установки WinterOS.')
    previous = area / 'previous'
    new = area / 'new'
    if (plain_file(area, 'building') != 'WinterOS Setup 1\n' or (area/'building').is_symlink()
            or any(os.path.lexists(area/name) for name in ('state.json', 'state.tmp', 'efi-path'))
            or not previous.is_dir() or previous.is_symlink() or any(previous.iterdir())
            or not new.is_dir() or new.is_symlink()):
        raise ValueError('Для продолжения нужен незавершённый этап подготовки до переключения корня.')
    for directory in ('etc', 'boot', 'dev', 'proc', 'sys', 'run', 'tmp', 'var', 'usr', 'var/lib/pacman/local'):
        path = new / directory
        if not path.is_dir() or path.resolve() != path:
            raise ValueError(f'Некорректный каталог подготовленной системы: /{directory}')
    if (plain_file(new, 'etc/winteros-release') != read('root/etc/winteros-release').decode()
            or system_name(new)[0] != 'winteros'
            or plain_file(new, 'usr/local/lib/winteros/preselect-session')
            != read('root/usr/local/lib/winteros/preselect-session').decode()):
        raise ValueError('Подготовка WinterOS не завершила настройку системы и оформления.')

    # 1.0 wrote these exact two records before prompting for an account password.
    rows = [line.split() for line in plain_file(new, 'etc/fstab').splitlines() if line.strip()]
    if (len(rows) != 2 or rows[0] != ['UUID=' + root['uuid'], '/', 'ext4', 'defaults', '0', '1']
            or len(rows[1]) != 6 or rows[1][1:] != ['/boot/efi', 'vfat', 'umask=0077,noauto', '0', '2']
            or not re.fullmatch(r'UUID=[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}', rows[1][0])):
        raise ValueError('Запись fstab подготовленной системы не соответствует выбранному разделу.')

    wheel = set()
    for line in plain_file(new, 'etc/group').splitlines():
        fields = line.split(':')
        if len(fields) == 4 and fields[0] == 'wheel':
            wheel.update(fields[-1].split(','))
    active = {fields[0] for line in plain_file(new, 'etc/shadow').splitlines()
              if len(fields := line.split(':')) >= 2 and fields[1] and fields[1][0] not in '!*'}
    admins = wheel & active
    accounts = []
    for line in plain_file(new, 'etc/passwd').splitlines():
        fields = line.split(':')
        if (len(fields) == 7 and fields[0] in admins and fields[0] not in ('root','nobody')
                and re.fullmatch(r'[a-z_][a-z0-9_-]{0,30}', fields[0])
                and fields[5:] == ['/home/' + fields[0], '/bin/bash']):
            accounts.append(fields[0])
    if len(accounts) != 1 or plain_file(new, 'etc/sudoers.d/10-winter-wheel') != '%wheel ALL=(ALL:ALL) ALL\n':
        raise ValueError('Не найдена настроенная учётная запись с паролем. Продолжение с этапа служб невозможно.')

    db = new/'var/lib/pacman/local'
    full_packages = [any((pkg/'desc').is_file() for pkg in db.glob(name + '-[0-9]*'))
                     for name in ('hyprland', 'xfce4-session')]
    if full_packages[0] != full_packages[1]:
        raise ValueError('Не удалось однозначно определить профиль установленных рабочих столов.')
    return rows[1][0][5:], accounts[0], 'full' if all(full_packages) else 'gnome'


def resume(read):
    live = install_medium(None)
    devices_now = devices()
    root = choose([d for d in devices_now if available(d, 'root')], 'Раздел с подготовленной WinterOS')
    validate_rows(root)
    with tempfile.TemporaryDirectory(prefix='winter-resume-', dir='/run') as temp:
        w = Path(temp)
        with mount(root['path'], w/'info', '-t', 'ext4', '-o', 'ro,noload,nosuid,nodev,noexec') as info:
            settings = staged_settings(info, root, read)
        esp_uuid, username, profile = settings
        candidates = [d for d in devices_now if d['pkname'] == root['pkname'] and available(d, 'efi')
                      and d['uuid'].lower() == esp_uuid.lower()]
        if len(candidates) != 1:
            raise ValueError('Не найден единственный EFI-раздел из fstab на том же диске.')
        esp = candidates[0]
        validate_rows(root, esp)
        print(f"Готовая система на {root['path']}, пользователь {username}, профиль {profile}.\n"
              f"Будут завершены настройка служб и загрузка через {esp['path']}. "
              f"После переключения старые файлы будут в /{AREA}/previous.")
        if input(f"Для продолжения введи PARTUUID выбранного раздела: {root['partuuid']}\n> ").strip().lower() != root['partuuid'].lower():
            raise ValueError('Продолжение отменено.')
        validate_rows(root, esp)
        with mount(root['path'], w/'target', '-t', 'ext4') as target:
            # Recheck after the read-write mount replays the ext4 journal.
            if staged_settings(target, root, read) != settings:
                raise ValueError('Состояние подготовки изменилось. Продолжение отменено.')
            loader = stage_root(w, target/AREA, live, root, esp, profile, username, read, resume=True)
            finish(w, target, root, esp, loader)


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
