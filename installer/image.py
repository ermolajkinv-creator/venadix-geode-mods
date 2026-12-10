"""Build the GNOME USB edition from the user's unmodified WinterOS 0.1.3 ISO."""
import hashlib
import zipfile

import boot_brand
from branding import deploy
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
INIT = '/winterl-boot/init'
R2_INIT = '/winter-brand-boot/init'
PREVIOUS_INIT = '/winter-boot/init'
PREVIOUS_SETUP = '7c1aee35babbe3db02d10f8140304eca41aa6a1f89dce6e34f426fcf828d7221'
R2_SETUP = 'e0034ae3fedca29253efdc13a78dcea9a0ec025455e87874bd721e5ccf5952fc'
R2_IMAGES = {
    '060990d02468641eea43fa9a3b83d102e8add0c991f3df53bcaae62cd2b42796',
    'c3df4085f92e7139f6a4cb5be49e463492b4f633298140c00ad1a83b82b9c28a',
}


def digest(path, kind='sha256'):
    with Path(path).open('rb') as f:
        return hashlib.file_digest(f, kind).hexdigest()


def boot_config(original):
    count = 0
    lines = []
    for line in original.splitlines(keepends=True):
        if 'archisobasedir=' in line and re.match(r'^\s*(linux(?:efi)?|append)\s', line, re.I):
            if re.search(r'(?<!\S)init=', line):
                params = list(re.finditer(r'(?<!\S)init=(\S*)', line))
                if len(params) == 1 and params[0][1] in (PREVIOUS_INIT, R2_INIT):
                    value_start, value_end = params[0].span(1)
                    lines.append(line[:value_start] + INIT + line[value_end:])
                    count += 1
                    continue
                raise ValueError('Неожиданный параметр init в меню загрузки')
            line = re.sub(r'\barchisobasedir=', f'init={INIT} archisobasedir=', line, count=1)
            count += 1
        lines.append(line)
    if not count:
        raise ValueError('В меню не найдена загрузочная запись WinterOS')
    return ''.join(lines)


def check_source(path):
    if digest(path) not in {STOCK, *R2_IMAGES}:
        raise ValueError('Нужен проверенный WinterOS 0.1.3 или опубликованный ISO GNOME r2.')
    print('SHA-256 ISO совпал с опубликованным выпуском.', flush=True)


def make_iso(source, output, asset, bundle):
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

        previous = digest(source) != STOCK
        if previous:
            old_setup = w / 'previous.pyz'
            try:
                extract(source, [('/winter/WinterOS-Setup.pyz', old_setup)])
            except subprocess.CalledProcessError:
                raise ValueError('Нужен оригинальный ISO WinterOS 0.1.3 или его редакция GNOME 1.0/r2.') from None
            previous_init = {PREVIOUS_SETUP: PREVIOUS_INIT, R2_SETUP: R2_INIT}.get(digest(old_setup))
            if not previous_init:
                raise ValueError('Не удалось опознать предыдущую GNOME-редакцию WinterOS 0.1.3.')
        else:
            print('SHA-256 ISO совпал с опубликованным выпуском.', flush=True)
        configs = [(name, w / Path(name).name) for name in [*CONFIGS, *boot_brand.EXTRA_CONFIGS]]
        sfs = w / 'airootfs.sfs'
        checksum = w / 'airootfs.sha512'
        extract(source, [(SFS, sfs), (SFS[:-3] + 'sha512', checksum), *configs])
        line = checksum.read_text()
        if not re.fullmatch(r'[0-9a-f]{128}\s+\*?(?:\./)?airootfs\.sfs\s*', line):
            raise ValueError('Неизвестный формат контрольной суммы SquashFS')
        if previous:
            if digest(sfs, 'sha512') != line[:128]:
                raise ValueError('Повреждена файловая система прежнего GNOME ISO.')
            old_init = subprocess.check_output(['unsquashfs', '-cat', str(sfs), previous_init.lstrip('/')])
            with zipfile.ZipFile(old_setup) as old:
                if old_init != old.read('boot/init'):
                    raise ValueError('Загрузчик предыдущего GNOME ISO не совпал с опубликованным выпуском.')
            print('Распознана локальная GNOME-редакция. Проверены SquashFS и её загрузочный скрипт.', flush=True)
        sfs.chmod(0o644)
        boot = w / Path(INIT).parent.name
        boot.mkdir()
        boot.chmod(0o755)
        (boot / 'init').write_bytes(asset('boot/init'))
        (boot / 'init').chmod(0o755)
        run('mksquashfs', boot, sfs, '-keep-as-directory', '-all-root', '-root-mode', '0755', '-no-progress',
            '-no-recovery', '-processors', '2')
        result = subprocess.check_output(['unsquashfs', '-cat', str(sfs), INIT.lstrip('/')])
        if result != (boot / 'init').read_bytes():
            raise ValueError('В записанной Live-системе не совпал загрузочный скрипт.')
        checksum.chmod(0o644)
        checksum.write_text(digest(sfs, 'sha512') + line[128:])
        mappings = [(sfs, SFS), (checksum, SFS[:-3] + 'sha512')]
        for name, cfg in configs:
            cfg.chmod(0o644)
            text = boot_brand.brand_menu(name, cfg.read_text())
            cfg.write_text(boot_config(text) if name in CONFIGS else text)
            mappings.append((cfg, name))
        splash = w / 'splash.png'
        splash.write_bytes(asset('boot/splash.png'))
        splash.chmod(0o644)
        mappings.extend((splash, name) for name in boot_brand.SPLASH_PATHS)
        for scope in ('root', 'live'):
            directory = w / scope
            deploy(asset, directory, scope)
            for path in [directory, *directory.rglob('*')]:
                if path.is_dir():
                    path.chmod(0o755)
            mappings.append((directory, '/winter/' + scope))
        launcher = w / 'WinterOS-Setup.pyz'
        shutil.copyfile(bundle, launcher)
        launcher.chmod(0o644)
        mappings.append((launcher, '/winter/WinterOS-Setup.pyz'))
        args = []
        for local, internal in mappings:
            args.extend(['-map', str(local), internal])
        tmp = w / 'gnome.iso'
        run('xorriso', '-indev', 'stdio:'+str(source), '-outdev', 'stdio:'+str(tmp), '-uid', '0', '-gid', '0',
            *args, '-volid', 'WINTEROS_013', '-publisher', 'WinterOS', '-application_id', 'WinterOS Live', '-boot_image', 'any', 'replay', '-volume_date', 'uuid',
            '2026112210413100', '-commit', '-end')
        check = w / 'check'
        check.mkdir()
        extract(tmp, [('/winter/WinterOS-Setup.pyz', check/'setup'), (CONFIGS[1], check/'loopback')])
        if digest(check/'setup') != digest(bundle) or 'init=' + INIT not in (check/'loopback').read_text():
            raise ValueError('Проверка выходного ISO не пройдена')
        out_digest = digest(tmp)
        # Exclusive publication, including if two builders race.
        os.link(tmp, output)
        print(f'Готово: {output}\nSHA-256: {out_digest}')
