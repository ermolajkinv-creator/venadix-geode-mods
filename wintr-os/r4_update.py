#!/usr/bin/python3 -I
"""Install or undo the LSA image launcher in a Wintr OS 1.0 account."""
import argparse
import base64
import json
import os
from pathlib import Path
import platform
import shutil
import stat
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import desktop_update as base

BACKUP = base.STATE/'r4-before.json'
WRAPPER = Path.home()/'.local/bin/lsa'
R2_APPS = '2907e6b7c34b478ea435e4f0a4423dbf3bdb2e0353880009b1ea943ef563007f'
SCRIPTS = ('lsa_images.py','lsa_formats.py','lsa_vm.py','lsa_gsi.py','r4_update.py')
IMAGES_DESKTOP = 'wintr-lsa-images.desktop'
NAUTILUS = 'Wintr — Открыть в LSA'


def command(lib):
    if not Path(lib).is_absolute() or any(c in str(lib) for c in '\n\r"\\`$%'):
        raise ValueError('Недопустимый путь к приложению')
    return f'/usr/bin/python3 -I "{lib}/wintr_apps.py" lsa'


def lsa_entry(data, lib):
    """Update an already relocated apps_entry(..., lib, 'lsa')."""
    cmd = command(lib)
    lines = data.splitlines()
    if 'Exec='+cmd+' --gui -- %f' not in lines:
        raise ValueError('Неизвестный ярлык LSA.')
    if '[Desktop Action Images]' in lines:
        if ('Actions=Home;Stop;Images;' in lines and
                'Exec='+cmd+' --images' in lines):
            return data
        raise ValueError('Неизвестная команда образов LSA.')
    try:
        lines[lines.index('Actions=Home;Stop;')] = 'Actions=Home;Stop;Images;'
        lines[lines.index('Keywords=Waydroid;Android;APK;LSA;')] = (
            'Keywords=Waydroid;Android;APK;LSA;GSI;IMG;ISO;Образы;Андроид;')
    except ValueError as exc:
        raise ValueError('Неизвестный формат ярлыка LSA.') from exc
    return '\n'.join(lines).rstrip() + f"""

[Desktop Action Images]
Name=Android images
Name[ru]=Образы Android
Exec={cmd} --images
"""


def images_entry(lib):
    return f"""[Desktop Entry]
Type=Application
Name=LSA · Android images
Name[ru]=LSA · Образы Android
Comment=Inspect local images and launch compatible systems
Comment[ru]=Проверка образов и запуск совместимых систем
Exec={command(lib)} --images %f
Icon=lsa
Terminal=false
Categories=Utility;
Keywords=Wintr;LSA;Android;GSI;IMG;ISO;QEMU;Образы;Андроид;Виртуальная машина;
"""


def wrapper(lib):
    return f'#!/bin/sh\nexec {command(lib)} "$@"\n'


def plan():
    lib = base.LIB
    apps, main = lib/'wintr_apps.py', base.MENU/'lsa.desktop'
    expected = {item['path']:item['sha'] for item in json.loads(base.BACKUP.read_text())['files']}
    for path in (apps, main):
        if (path.is_symlink() or not path.is_file() or
                base.sha(path.read_bytes()) != expected.get(str(path))):
            raise ValueError(f'Отсутствует или изменён файл LSA. Сохранены пользовательские настройки. {path}')
    files = {lib/name: ((HERE/name).read_bytes(),0o600) for name in SCRIPTS}
    new = (HERE/apps.name).read_bytes()
    if expected[str(apps)] != base.sha(new):
        if expected[str(apps)] != R2_APPS:
            raise ValueError('Неизвестная версия LSA. Файлы сохранены.')
        files[apps] = new,0o600
    original = main.read_text()
    updated = lsa_entry(original,lib)
    if updated != original:
        files[main] = updated.encode(),0o644
    files[base.MENU/IMAGES_DESKTOP] = images_entry(lib).encode(),0o644
    if shutil.which('nautilus'):
        script = f'#!/bin/sh\nexec {command(lib)} --images "$@"\n'
        files[base.DATA/'nautilus/scripts'/NAUTILUS] = script.encode(),0o700
    if (not WRAPPER.exists() and not WRAPPER.is_symlink() and not WRAPPER.parent.is_symlink()
            and (not WRAPPER.parent.exists() or WRAPPER.parent.is_dir())):
        files[WRAPPER] = wrapper(lib).encode(),0o700
    for path in files:
        if path.is_symlink() or (path.exists() and path not in (apps,main)):
            raise FileExistsError('Этот файл уже существует. Оставляю его без изменений. '+str(path))
    return files


def refresh():
    tool = shutil.which('update-desktop-database')
    if tool:
        subprocess.run([tool,str(base.MENU)],check=True,timeout=20)


def restore(record):
    for item in reversed(record['files']):
        path = Path(item['path'])
        if path.is_symlink() or not path.is_file() or base.sha(path.read_bytes()) != item['sha']:
            print('Пропускаю изменённый или отсутствующий файл',path)
        elif item['old'] is None:
            path.unlink()
        else:
            base.write(path,base64.b64decode(item['old'],validate=True),item['mode'])
    BACKUP.replace(BACKUP.with_suffix('.restored'))


def remove():
    if BACKUP.is_symlink() or not BACKUP.is_file():
        raise ValueError('Нет сохранённого состояния Desktop r4.')
    restore(json.loads(BACKUP.read_text()))
    refresh()
    print('Desktop r4 удалён. Образы и данные Android сохранены.')


def install():
    if BACKUP.is_symlink() or BACKUP.exists():
        raise ValueError('Desktop r4 уже установлен.')
    first = not base.BACKUP.exists()
    if first:
        import r3_update
        r3_update.install()
    try:
        files = plan()
        record = dict(files=[])
        for path,(data,mode) in files.items():
            previous = base64.b64encode(path.read_bytes()).decode() if path.exists() else None
            oldmode = stat.S_IMODE(path.stat().st_mode) if previous is not None else mode
            record['files'].append(dict(path=str(path),old=previous,mode=oldmode,sha=base.sha(data)))
        base.write(BACKUP,json.dumps(record,ensure_ascii=False,indent=2).encode())
        written = []
        try:
            for item in record['files']:
                path = Path(item['path'])
                old = item['old']
                if old is None:
                    conflict = path.exists()
                else:
                    conflict = path.is_symlink() or not path.is_file() or path.read_bytes() != base64.b64decode(old)
                if path.is_symlink() or conflict:
                    raise ValueError('Файл изменился в ходе установки. '+str(path))
                base.write(path,*files[path])
                written.append(item)
            refresh()
        except Exception:
            restore(dict(files=written))
            raise
    except Exception:
        if first:
            r3_update.remove()
            base.remove()
        raise
    print('LSA · Образы Android установлены. Файл отката', BACKUP)
    if WRAPPER in files:
        print('Команда для терминала', WRAPPER, '--images')
    else:
        print('Ранее установленная локальная команда lsa сохранена.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Обновление Wintr OS · Desktop r4')
    parser.add_argument('--remove', action='store_true')
    args = parser.parse_args()
    if (os.geteuid()==0 or platform.freedesktop_os_release().get('ID')!='wintr'
            or Path('/run/archiso/bootmnt/winter/WINTR').exists()):
        parser.error('Запускай из обычной учётной записи в установленной Wintr OS.')
    try:
        remove() if args.remove else install()
    except (OSError,ValueError,RuntimeError,subprocess.SubprocessError) as error:
        sys.exit(str(error))
