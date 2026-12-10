"""Build the GNOME USB edition from the user's unmodified WinterOS 0.1.3 ISO."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

STOCK = '0353206099de2a5daad9c3845ec6d995bca803012158368d180599fcd79408f9'
SFS = '/arch/x86_64/airootfs.sfs'
CONFIGS = ['/boot/grub/grub.cfg', '/boot/grub/loopback.cfg',
           '/boot/syslinux/archiso_sys-linux.cfg']
LIVE = ['etc/sddm.conf.d/95-winter-live.conf', 'etc/systemd/system/winter-greeter.service',
        'usr/local/lib/winteros/live-greeter', 'usr/local/lib/winteros/live-packages',
        'usr/local/lib/winteros/to-target', 'usr/local/bin/winter-setup', 'usr/share/applications/winter-setup.desktop']


def digest(path, kind='sha256'):
    with Path(path).open('rb') as f:
        return hashlib.file_digest(f, kind).hexdigest()


def boot_config(original):
    count = 0
    lines = []
    for line in original.splitlines(keepends=True):
        if 'archisobasedir=' in line and re.match(r'^\s*(linux(?:efi)?|append)\s', line, re.I):
            if re.search(r'\binit=', line):
                raise ValueError('Неожиданный параметр init в меню загрузки')
            line = re.sub(r'\barchisobasedir=', 'init=/winter-boot/init archisobasedir=', line, count=1)
            count += 1
        lines.append(line)
    if not count:
        raise ValueError('В меню не найдена загрузочная запись WinterOS')
    return ''.join(lines)


def check_source(path):
    if digest(path) != STOCK:
        raise ValueError('SHA-256 отличается от оригинального WinterOS 0.1.3. Проверь файл сборщиком.')
    print('SHA-256 оригинального ISO совпал.', flush=True)


def make_iso(source, output, asset, bundle):
    check_source(source)
    for tool in ('xorriso', 'mksquashfs', 'unsquashfs'):
        if not shutil.which(tool):
            raise ValueError('Нужны libisoburn и squashfs-tools. В EndeavourOS: sudo pacman -S --needed libisoburn squashfs-tools')
    if os.path.lexists(output):
        raise ValueError(f'Файл уже существует: {output}')
    if shutil.disk_usage(output.parent).free < source.stat().st_size + 3_300_000_000:
        raise ValueError('Для сборки нужно около 11 ГБ свободного места в папке результата.')
    with tempfile.TemporaryDirectory(prefix='.winter-gnome-', dir=output.parent) as temp:
        w = Path(temp)
        def run(*cmd):
            subprocess.run([str(x) for x in cmd], check=True)

        def extract(iso, pairs):
            args = []
            for old, new in pairs:
                args.extend(['-extract', old, str(new)])
            run('xorriso', '-osirrox', 'on', '-indev', 'stdio:'+str(iso), *args)

        configs = [(name, w / Path(name).name) for name in CONFIGS]
        sfs = w / 'airootfs.sfs'
        checksum = w / 'airootfs.sha512'
        extract(source, [(SFS, sfs), (SFS[:-3] + 'sha512', checksum), *configs])
        sfs.chmod(0o644)
        boot = w / 'winter-boot'
        boot.mkdir()
        boot.chmod(0o755)
        (boot / 'init').write_bytes(asset('boot/init'))
        (boot / 'init').chmod(0o755)
        run('mksquashfs', boot, sfs, '-keep-as-directory', '-all-root', '-root-mode', '0755', '-no-progress',
            '-no-recovery', '-processors', '2')
        result = subprocess.check_output(['unsquashfs', '-cat', str(sfs), 'winter-boot/init'])
        if result != (boot / 'init').read_bytes():
            raise ValueError('В записанной Live-системе не совпал загрузочный скрипт.')
        line = checksum.read_text()
        if not re.fullmatch(r'[0-9a-f]{128}\s+\*?(?:\./)?airootfs\.sfs\s*', line):
            raise ValueError('Неизвестный формат контрольной суммы SquashFS')
        checksum.chmod(0o644)
        checksum.write_text(digest(sfs, 'sha512') + line[128:])
        mappings = [(sfs, SFS), (checksum, SFS[:-3] + 'sha512')]
        for name, cfg in configs:
            cfg.chmod(0o644)
            cfg.write_text(boot_config(cfg.read_text()))
            mappings.append((cfg, name))
        for name in LIVE:
            local = w / 'payload' / name
            local.parent.mkdir(exist_ok=True, parents=True)
            local.write_bytes(asset('live/' + name))
            local.chmod(0o755 if '/lib/winteros/' in name or '/bin/' in name else 0o644)
            mappings.append((local, '/winter/live/' + name))
        launcher = w / 'WinterOS-Setup.pyz'
        shutil.copyfile(bundle, launcher)
        launcher.chmod(0o644)
        mappings.append((launcher, '/winter/WinterOS-Setup.pyz'))
        args = []
        for local, internal in mappings:
            args.extend(['-map', str(local), internal])
        tmp = w / 'gnome.iso'
        run('xorriso', '-indev', 'stdio:'+str(source), '-outdev', 'stdio:'+str(tmp), '-uid', '0', '-gid', '0',
            *args, '-boot_image', 'any', 'replay', '-volume_date', 'uuid',
            '2026112210413100', '-commit', '-end')
        check = w / 'check'
        check.mkdir()
        extract(tmp, [('/winter/WinterOS-Setup.pyz', check/'setup'), (CONFIGS[1], check/'loopback')])
        if digest(check/'setup') != digest(bundle) or 'init=/winter-boot/init' not in (check/'loopback').read_text():
            raise ValueError('Проверка выходного ISO не пройдена')
        out_digest = digest(tmp)
        # Exclusive publication, including if two builders race.
        os.link(tmp, output)
        print(f'Готово: {output}\nSHA-256: {out_digest}')
