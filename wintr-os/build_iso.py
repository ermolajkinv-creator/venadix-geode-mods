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
CTRL_SHA = '78486ebdeb37b3988a23954be76759acd5333ae78320395f46b30514056ec5ff'
R2_SHA = '848e0d9b0ff555e5b4a9006a1b09068b4f5a1ff655685bd621328064b75a9c37'
R3_SHA = '7c0e9d4b05fef906cd1b9de3f87520c3e0d9a59e65fcd5c2fb3888c0366beb51'
R4_SHA = '0a6f339e853d097017475a0bcd4f0dde238e207a1e290ca7a814016a9c42f90e'
R5_SHA = '14d36f0205932ea6ea2f937d014a65728581e533910bb08bc13e51a7474af80c'
STAMP = '2026121619290000'  # Matches archisosearchuuid in GRUB and Syslinux.
ROOT = 'winter/root/usr/'
MOUSE_PACKAGES = {
    'python-evdev-2.0.0-1-x86_64.pkg.tar.zst':'ac7bd3928ca3485254457a09f2b3297c9f5e82d1b62775f12e62c310588e7f1c',
    'python-pyudev-0.24.4-1-any.pkg.tar.zst':'068bb5f9beefde78878f2401d56e5b0eb6072830b61320dce653567768a710a1',
    'python-xlib-0.33-7-any.pkg.tar.zst':'139e805324a4a29fa60090399490d5286804c63c04aedfbf51cf216cacae32fd',
    'solaar-1.1.20-2-any.pkg.tar.zst':'7c3cc398c1253ca8f309f27369ebf78be7f763e0e3e0f569e4e300583d2eae22',
}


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


def desktop_payload(source):
    import sys
    sys.path.insert(0,str(HERE))
    from desktop_update import RUNTIME, apps_entry, quick_entry
    from r3_update import SCRIPTS, entries
    import r4_update as lsa
    import r5_update as arm
    import r6_update as mouse

    lib = '/usr/local/lib/wintr-desktop'
    files = {ROOT+'local/lib/wintr-desktop/'+name: (HERE/name).read_bytes()
             for name in (*RUNTIME,'desktop_update.py',*SCRIPTS,*lsa.SCRIPTS,*arm.SCRIPTS,*mouse.SCRIPTS)}
    for tool in ('quick','boot','focus','media'):
        files[ROOT+'local/bin/wintr-'+tool] = (
            f'#!/bin/sh\nexec /usr/bin/python3 -I {lib}/wintr_{tool}.py "$@"\n').encode()
    desktop = ROOT+'local/share/applications/'
    files[desktop+'wintr-quick.desktop'] = quick_entry(lib).encode()
    files[desktop+lsa.IMAGES_DESKTOP] = arm.images_entry(lib).encode()
    files[desktop+'wintr-mouse.desktop'] = mouse.entry(lib).encode()
    files[ROOT+'local/bin/wintr-mouse'] = mouse.wrapper(lib).encode()
    files[ROOT+'local/bin/lsa'] = lsa.wrapper(lib).encode()
    files[ROOT+'local/lib/winteros/wintr_dashboard.py'] = (HERE/'wintr_dashboard.py').read_bytes()
    for name, text in entries(lib):
        files[desktop+name] = text.encode()
    for tool in ('lsa','lsw'):
        name = desktop+tool+'.desktop'
        data = apps_entry(content(source,name).decode(), lib, tool)
        files[name] = (lsa.lsa_entry(data,lib) if tool=='lsa' else data).encode()
    return files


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
    files.update(desktop_payload(source))
    return files


def mouse_libraries(folder, dest):
    """Keep these Arch packages private to the Wintr mouse worker."""
    import shutil
    dest.mkdir()
    for filename,checksum in MOUSE_PACKAGES.items():
        # Verify the exact bytes that are extracted.
        data = (folder/filename).read_bytes()
        if hashlib.sha256(data).hexdigest()!=checksum:
            raise ValueError('Не совпадает SHA-256 пакета '+filename)
        subprocess.run(['bsdtar','-xf','-','-C',dest,'usr'],input=data,check=True)
    for directory in (dest/'usr/lib').rglob('__pycache__'):
        shutil.rmtree(directory)
    for directory in (dest/'usr').iterdir():
        if directory.name not in ('lib','share'):
            shutil.rmtree(directory)
    for directory in (dest/'usr/share').iterdir():
        if directory.name!='licenses':
            shutil.rmtree(directory)
    # Do not install Solaar's general uinput and keyboard rules.
    shutil.rmtree(dest/'usr/lib/udev')
    (dest/'SHA256SUMS').write_text(''.join(f'{v}  {k}\n' for k,v in MOUSE_PACKAGES.items()))


def build(source, output, packages=None):
    if output.exists() or output.is_symlink() or output.suffix.lower() != '.iso':
        raise ValueError('Выбери новое имя файла .iso')
    known = {7502168064: SOURCE_SHA, 7502233600: CTRL_SHA, 7502299136: R2_SHA,
             7502364672: R3_SHA, 7502430208: R4_SHA, 7502495744: R5_SHA}
    size = source.stat().st_size
    if size not in known or digest(source) != known[size]:
        raise ValueError('Нужен образ Wintr OS 1.0, указанный в README')
    files = payload(source) if known[size] == SOURCE_SHA else desktop_payload(source)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        stage = Path(temp)
        result = stage/'new.iso'
        command = ['xorriso', '-abort_on', 'FAILURE', '-indev', str(source), '-outdev', str(result),
                   '-boot_image', 'any', 'replay', '-volume_date', 'uuid', STAMP,
                   '-publisher', 'WINTR OS', '-application_id', 'WINTR OS 1.0 LIVE + DESKTOP R6']
        for name, data in files.items():
            src = stage/Path(name).name
            src.write_bytes(data)
            src.chmod(0o755 if '/bin/' in name else 0o644)
            command += ['-map', str(src), '/'+name, '-chown', '0', '/'+name, '--',
                        '-chgrp', '0', '/'+name, '--']
        if packages:
            local = stage/'logitech'
            mouse_libraries(packages, local)
            path = '/'+ROOT+'local/lib/wintr-logitech'
            command += ['-map',str(local),path,'-chown_r','0',path,'--','-chgrp_r','0',path,'--']
        command += ['-chown','0','/winter/root/usr/local/lib/wintr-desktop','--',
                    '-chgrp','0','/winter/root/usr/local/lib/wintr-desktop','--',
                    '-chmod','0755','/winter/root/usr/local/lib/wintr-desktop','--']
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
    parser.add_argument('--mouse-packages', type=Path, help='Каталог с проверенными пакетами Solaar для автономной сборки')
    args = parser.parse_args()
    build(args.source.absolute(), args.output.absolute(), args.mouse_packages)
