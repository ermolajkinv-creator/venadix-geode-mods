#!/usr/bin/python3 -I
"""Create a separate Wintr OS 1.0 ISO with WintrCtrl. Requires xorriso and bsdtar."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SOURCE_SHA = '86ba938de8755ccf02a7fd3061b847ab66009dc020a4327b7693a52f7ca50458'
STAMP = '2026121619290000'  # Matches archisosearchuuid in GRUB and Syslinux.
ROOT = 'winter/root/usr/'


def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def content(iso, path):
    return subprocess.check_output(['bsdtar', '-xOf', str(iso), path])


def live_profile(live, core):
    # The base Live profile lacks Pillow. Take its signed dependency set from core.
    names = ('libyuv-', 'libavif-', 'libraqm-', 'python-packaging-', 'python-pillow-')
    lines = live.decode().splitlines()
    for prefix in names:
        package, = [line for line in core.decode().splitlines() if line.startswith(prefix)]
        if package not in lines:
            lines.append(package)
    return ('\n'.join(lines)+'\n').encode()


def payload(source):
    launcher = content(source, ROOT+'local/bin/winterctrl')
    if launcher.count(b'lib/winteros/center.py') != 1:
        raise ValueError('Неизвестный формат программы запуска')
    launcher = launcher.replace(b'lib/winteros/center.py', b'lib/winteros/wintrctrl.py')
    files = {ROOT+'local/bin/'+name: launcher for name in ('wintrctrl','winterctrl')}
    for name in ('wintrctrl.py','wintr_dashboard.py','wintr_info.py'):
        files[ROOT+'local/lib/winteros/'+name] = (HERE/name).read_bytes()
    files[ROOT+'share/applications/winter-center.desktop'] = (HERE/'wintrctrl.desktop').read_bytes()
    welcome = ROOT+'local/bin/winterl'
    files[welcome] = content(source, welcome).replace(b"'WinterCtrl'", b"'WintrCtrl'")
    live = 'winter/profiles/live.list'
    files[live] = live_profile(content(source, live), content(source, 'winter/profiles/core.list'))
    # Opening the monitor should still work if a minimal Live session lacks Pillow.
    converter = ROOT+'local/lib/winteros/convert.py'
    old = content(source, converter).decode()
    old = old.replace('from PIL import Image, ImageOps\n', '')
    old = old.replace('def pixels(source, max_side=None):', """def pixels(source, max_side=None):
    try:
        from PIL import Image, ImageOps
    except ImportError as exc:
        raise ValueError('Для конвертации изображений требуется python-pillow.') from exc""")
    compile(old, converter, 'exec')
    files[converter] = old.encode()
    return files


def build(source, output):
    if output.exists() or output.is_symlink() or output.suffix.lower() != '.iso':
        raise ValueError('Выбери новое имя файла .iso')
    if source.stat().st_size != 7502168064 or digest(source) != SOURCE_SHA:
        raise ValueError('Нужен исходный образ Wintr OS 1.0, указанный в README')
    files = payload(source)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        stage = Path(temp)
        result = stage/'new.iso'
        command = ['xorriso', '-abort_on', 'FAILURE', '-indev', str(source), '-outdev', str(result),
                   '-boot_image', 'any', 'replay', '-volume_date', 'uuid', STAMP,
                   '-publisher', 'WINTR OS', '-application_id', 'WINTR OS 1.0 LIVE + WINTRCTRL']
        for name, data in files.items():
            src = stage/Path(name).name
            src.write_bytes(data)
            src.chmod(0o755 if '/bin/' in name else 0o644)
            command += ['-map', str(src), '/'+name, '-chown', '0', '/'+name, '--',
                        '-chgrp', '0', '/'+name, '--']
        subprocess.run([*command, '-commit', '-end'], check=True)
        for name, data in files.items():
            if content(result, name) != data:
                raise ValueError('Ошибка проверки ' + name)
        for name in ('boot/grub/grub.cfg','boot/syslinux/archiso_sys-linux.cfg',
                     'arch/x86_64/airootfs.sha512','winter/profiles/SHA256SUMS'):
            if content(source, name) != content(result, name):
                raise ValueError('Изменился исходный файл ' + name)
        report = subprocess.check_output(['xorriso','-indev',str(result),'-pvd_info',
                                          '-report_el_torito','plain'], text=True)
        if not all(token in report for token in ('WINTR_100', 'BIOS', 'UEFI', STAMP)):
            raise ValueError('Проверка загрузочной конфигурации не пройдена')
        sha = digest(result)
        os.link(result, output)  # Atomic, never replace an existing ISO.
        print(sha, '  ', output.name, sep='')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.source.absolute(), args.output.absolute())
