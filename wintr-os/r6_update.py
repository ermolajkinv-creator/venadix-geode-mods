#!/usr/bin/python3 -I
"""Install or undo Wintr Mouse independently of the older desktop layers."""
import argparse
import base64
import fcntl
import hashlib
import json
import os
from pathlib import Path
import platform
import stat
import subprocess
import sys
import tempfile
from contextlib import contextmanager

HERE = Path(__file__).resolve().parent
DATA = Path(os.getenv('XDG_DATA_HOME') or Path.home()/'.local/share')
LIB = DATA/'wintr-desktop'
MENU = DATA/'applications'
WRAPPER = Path.home()/'.local/bin/wintr-mouse'
BACKUP = Path(os.getenv('XDG_STATE_HOME') or Path.home()/'.local/state')/'wintr/r6-before.json'
SCRIPTS = ('wintr_mouse.py','wintr_mouse_detect.py','wintr_mouse_hw.py',
           'wintr_mouse_profiles.py','wintr_mouse_access.py','wintr_mouse.lua','r6_update.py')
QUICK = 'wintr_quick.py'
KNOWN = {'c2f2c6aa8c553ace38c1bb8eee02c3559dc402a8ad53e4a6026ab40cd7f77405',
         'e9cdd90ebe2ab578a6ef56a0b268e6fd29f9ebfde10f323b498eebb47c5fd328'}


def command(lib):
    if not Path(lib).is_absolute() or any(c in str(lib) for c in '\n\r\t"\\`$%'):
        raise ValueError('Недопустимый путь к приложению.')
    return f'/usr/bin/python3 -I "{lib}/wintr_mouse.py"'


def entry(lib):
    cmd = command(lib)
    return f"""[Desktop Entry]
Type=Application
Name=Wintr · Logitech Mouse
Name[ru]=Wintr · Мышь Logitech
Comment=Mouse settings and profiles
Comment[ru]=Настройки мыши и профили
Exec={cmd}
Icon=input-mouse
Categories=Settings;HardwareSettings;
Keywords=Wintr;Logitech;Mouse;M750;M750L;Bolt;Signature;DPI;Мышь;Мышка;Профили;
Terminal=false
Actions=Work;Game;

[Desktop Action Work]
Name=Work profile
Name[ru]=Профиль «Работа»
Exec={cmd} --profile work

[Desktop Action Game]
Name=Gaming profile
Name[ru]=Профиль «Игра»
Exec={cmd} --profile game
"""


def wrapper(lib):
    return f'#!/bin/sh\nexec {command(lib)} "$@"\n'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size > 2**21:
        raise ValueError('Проверь файл Wintr. '+str(path))
    return path.read_bytes()


@contextmanager
def locked():
    for parent in (BACKUP.parent,LIB,MENU,WRAPPER.parent):
        if not parent.is_absolute() or parent.is_symlink():
            raise ValueError('Недопустимый каталог. '+str(parent))
    BACKUP.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    fd = os.open(BACKUP.parent,os.O_DIRECTORY|os.O_NOFOLLOW)
    try:
        fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
        yield
    finally:
        os.close(fd)


def write(path,data,mode,old=None):
    path.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as f:
        tmp = Path(f.name)
        try:
            f.write(data)
            f.flush()
            os.fchmod(f.fileno(),mode)
            os.fsync(f.fileno())
            if old is None:
                os.link(tmp,path)  # Atomic, never replace an existing file or link.
            elif read(path)==old:
                os.replace(tmp,path)
            else:
                raise ValueError('Файл изменился в ходе обновления. '+str(path))
        finally:
            tmp.unlink(missing_ok=True)


def targets():
    return {*(LIB/name for name in SCRIPTS),WRAPPER,MENU/'wintr-mouse.desktop'}


def plan():
    for path in targets():
        if path.exists() or path.is_symlink():
            raise FileExistsError('Этот файл уже существует. Оставляю его без изменений. '+str(path))
    files = {LIB/name:(read(HERE/name),0o600,None) for name in SCRIPTS}
    files[WRAPPER] = wrapper(LIB).encode(),0o700,None
    files[MENU/'wintr-mouse.desktop'] = entry(LIB).encode(),0o644,None

    # An r3 upgrade owns Quick Launch. Fresh r3–r5 installs leave it in the base manifest.
    quick = LIB/QUICK
    expected = None
    for name in ('desktop-before.json','r3-before.json'):
        manifest = BACKUP.with_name(name)
        if manifest.exists() or manifest.is_symlink():
            for item in json.loads(read(manifest))['files']:
                if item['path']==str(quick):
                    expected = item['sha']
    if expected or quick.exists() or quick.is_symlink():
        old, new = read(quick),read(HERE/QUICK)
        if sha(old)!=expected or (old!=new and expected not in KNOWN):
            raise ValueError('Быстрый запуск изменён. Пользовательская версия сохранена.')
        if old!=new:
            files[quick] = new,stat.S_IMODE(quick.stat().st_mode)&0o777,old
    return files


def refresh():
    tool = Path('/usr/bin/update-desktop-database')
    if tool.is_file():
        subprocess.run([tool,MENU],check=True,timeout=20)


def restore(items,partial=False,cleanup=None):
    pending = {}
    new = targets()
    for item in items:
        path = Path(item['path'])
        old = None if item['old'] is None else base64.b64decode(item['old'],validate=True)
        if (path in pending or (old is None and path not in new) or
                (old is not None and (path!=LIB/QUICK or sha(old) not in KNOWN))):
            raise ValueError('Неверный файл отката Wintr.')
        data = read(path)
        if sha(data)!=item['sha']:
            raise ValueError('Файл изменён после установки. Сохранены изменения и копия. '+str(path))
        pending[path] = old,item['mode'] & 0o777,data
    if not partial and not new.issubset(pending):
        raise ValueError('Неполный файл отката Wintr.')
    if cleanup:
        cleanup()
    for path,(old,mode,data) in reversed(pending.items()):
        if old is None:
            path.unlink()
        else:
            write(path,old,mode,data)


def install():
    with locked():
        if BACKUP.exists() or BACKUP.is_symlink():
            raise ValueError('Desktop r6 уже установлен.')
        files = plan()
        items = [dict(path=str(path),sha=sha(data),mode=mode,
                      old=None if old is None else base64.b64encode(old).decode())
                 for path,(data,mode,old) in files.items()]
        write(BACKUP,json.dumps(dict(files=items),ensure_ascii=False,indent=2).encode(),0o600)
        written = []
        try:
            for item in items:
                path = Path(item['path'])
                write(path,*files[path])
                written.append(item)
            refresh()
        except (Exception,KeyboardInterrupt):
            restore(written,partial=True)
            BACKUP.unlink()
            raise
        print('Wintr · Мышь Logitech установлена. Файл отката',BACKUP)


def remove(cleanup=None):
    with locked():
        restore(json.loads(read(BACKUP))['files'],cleanup=cleanup)
        BACKUP.unlink()
        refresh()
        print('Desktop r6 удалён. Профили мыши сохранены.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Обновление Wintr OS · Desktop r6')
    parser.add_argument('--remove',action='store_true')
    args = parser.parse_args()
    if (os.geteuid()==0 or platform.freedesktop_os_release().get('ID')!='wintr'
            or Path('/run/archiso/bootmnt/winter/WINTR').exists()):
        parser.error('Запускай из обычной учётной записи в установленной Wintr OS.')
    try:
        if args.remove:
            sys.path.insert(0,str(HERE))
            import wintr_mouse_profiles
            remove(wintr_mouse_profiles.detach)
        else:
            install()
    except (OSError,ValueError,RuntimeError,KeyError,TypeError,subprocess.SubprocessError) as error:
        sys.exit(str(error))
