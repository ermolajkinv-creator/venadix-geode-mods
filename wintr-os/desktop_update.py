#!/usr/bin/python3 -I
"""Install or undo the Wintr OS desktop update for one account."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import stat
import subprocess
import sys
import tempfile
from gi.repository import Gio, GLib

HERE = Path(__file__).resolve().parent
DATA = Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
CONFIG = Path(os.environ.get('XDG_CONFIG_HOME') or Path.home()/'.config')
STATE = Path(os.environ.get('XDG_STATE_HOME') or Path.home()/'.local/state')/'wintr'
BACKUP = STATE/'desktop-before.json'
LIB = DATA/'wintr-desktop'
MENU = DATA/'applications'
UNITS = CONFIG/'systemd/user'
MEDIA = 'org.gnome.settings-daemon.plugins.media-keys'
CUSTOM = MEDIA+'.custom-keybinding'
HOTKEY = '/org/gnome/settings-daemon/plugins/media-keys/custom-keybindings/wintr-quick/'
RUNTIME = ('wintr_watch.py','wintr_quick.py','wintr_apps.py','wintr_files.py')
EXCLUDE = ('node_modules','__pycache__','.venv','.gradle')
GUEST = ('vmware-user.desktop','vboxclient.desktop','spice-vdagent.desktop')
TIMER = 'wintr-watch.timer'


def write(path, data, mode=0o600):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        tmp = Path(file.name)
        try:
            file.write(data)
            file.flush()
            os.fchmod(file.fileno(), mode)
            os.fsync(file.fileno())
            file.close()
            os.replace(tmp, path)
        finally:
            tmp.unlink(missing_ok=True)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def userctl(*args, check=True):
    return subprocess.run(['/usr/bin/systemctl','--user',*args], check=check, timeout=30)


def quick_entry(lib):
    return f"""[Desktop Entry]
Type=Application
Name=Wintr Quick Launch
Name[ru]=Wintr · Быстрый запуск
Comment=Find apps and folders using English or Russian keyboard layouts
Comment[ru]=Поиск по программам, командам и папкам с учётом раскладки
Exec=/usr/bin/python3 -I "{lib}/wintr_quick.py"
Icon=winteros
Terminal=false
Categories=Utility;
Keywords=Wintr;Search;Поиск;Запуск;
"""


def apps_entry(data, lib, tool):
    original = 'Exec=/usr/local/bin/'+tool+' '
    if '/usr/local/lib/wintr-desktop/wintr_apps.py' in data:
        data = data.replace(f'Exec=/usr/bin/python3 -I "/usr/local/lib/wintr-desktop/wintr_apps.py" {tool} ', original)
    if not any(s.startswith(original) for s in data.splitlines()):
        raise RuntimeError('Неизвестный ярлык ' + tool)
    return ''.join(line.replace(original, f'Exec=/usr/bin/python3 -I "{lib}/wintr_apps.py" {tool} ', 1)
                   if line.startswith(original) else line for line in data.splitlines(keepends=True))


def service(lib):
    return f"""[Unit]
Description=Wintr OS update and free space check
ConditionACPower=true
ConditionPathExists=!/run/archiso/bootmnt/winter/WINTR

[Service]
Type=oneshot
ExecStart=/usr/bin/python3 -I "{lib}/wintr_watch.py"
TimeoutStartSec=210
Nice=19
CPUSchedulingPolicy=idle
IOSchedulingClass=idle
Slice=background.slice
NoNewPrivileges=yes
"""


TIMER_TEXT = """[Unit]
Description=Wintr OS background checks

[Timer]
OnActiveSec=20min
OnUnitActiveSec=4h
RandomizedDelaySec=8min
AccuracySec=5min

[Install]
WantedBy=timers.target
"""


def plan():
    if any(c in str(LIB) for c in '\n\r"\\`$%'):
        raise ValueError('Недопустимый путь к приложению')
    files = {LIB/name: ((HERE/name).read_bytes(),0o600) for name in RUNTIME}
    files[LIB/'desktop_update.py'] = (Path(__file__).read_bytes(),0o600)
    def add(path, text, mode=0o644):
        files[path] = text.encode(), mode

    add(MENU/'wintr-quick.desktop', quick_entry(LIB))
    for mode in ('lsa','lsw'):
        path = Path('/usr/local/share/applications')/(mode+'.desktop')
        if path.is_file():
            add(MENU/path.name, apps_entry(path.read_text(), LIB, mode))
    welcome = CONFIG/'autostart/cachyos-hello.desktop'
    if welcome.is_file() and not welcome.is_symlink():
        original = welcome.read_text()
        if 'Exec=/usr/local/bin/winter-welcome' in original.splitlines() and 'Hidden=' not in original:
            add(welcome, original.rstrip()+'\nHidden=true\n', stat.S_IMODE(welcome.stat().st_mode))
    add(MENU/'wintr-welcome.desktop', '''[Desktop Entry]
Type=Application
Name=Welcome to Wintr OS
Name[ru]=Добро пожаловать в Wintr OS
Exec=/usr/local/bin/winter-welcome
Icon=winteros
Categories=System;
Terminal=false
''')
    vm = subprocess.run(['/usr/bin/systemd-detect-virt','--vm'],capture_output=True,text=True)
    if vm.returncode == 1 and vm.stdout.strip() == 'none':
        for name in GUEST:
            if (Path('/etc/xdg/autostart')/name).is_file() and not (CONFIG/'autostart'/name).exists():
                add(CONFIG/'autostart'/name, '[Desktop Entry]\nType=Application\nName=Wintr guest tools\nExec=/usr/bin/true\nHidden=true\n')
    add(UNITS/'wintr-watch.service',service(LIB))
    add(UNITS/TIMER,TIMER_TEXT)
    if shutil.which('nautilus'):
        add(DATA/'nautilus/scripts/Wintr — SHA-256',
            f'#!/bin/sh\nexec /usr/bin/python3 -I "{LIB}/wintr_files.py" "$@"\n',0o700)
    for path in files:
        if path.is_symlink() or (path.exists() and path != welcome):
            raise FileExistsError(f'Чужой файл сохранён без изменений: {path}')
    return files


def prefs(schema, path):
    return Gio.Settings.new_with_path(schema, path) if path else Gio.Settings.new(schema)


def desired():
    schemas = Gio.SettingsSchemaSource.get_default()
    def exists(s):
        return schemas.lookup(s, True) is not None
    if exists('org.gnome.desktop.interface') and any(
            p.name.startswith('BAT') for p in Path('/sys/class/power_supply').glob('*')):
        yield 'org.gnome.desktop.interface', None, 'show-battery-percentage', GLib.Variant('b', True)
    idx = 'org.freedesktop.Tracker3.Miner.Files'
    if exists(idx):
        ignored = prefs(idx,None).get_strv('ignored-directories')
        yield idx, None, 'ignored-directories', GLib.Variant('as',ignored+[s for s in EXCLUDE if s not in ignored])
    if not (exists(MEDIA) and exists(CUSTOM)):
        return
    paths = prefs(MEDIA,None).get_strv('custom-keybindings')
    key = '<Super><Alt>w'
    if HOTKEY in paths or any(prefs(CUSTOM,p).get_string('binding').lower() in
                              (key.lower(),'<alt><super>w') for p in paths):
        print('Сочетание занято, оставляю запуск через меню.')
        return
    for name,value in [('name','Wintr · Быстрый запуск'),('binding',key),
                       ('command', f'/usr/bin/python3 -I "{LIB}/wintr_quick.py"')]:
        yield CUSTOM,HOTKEY,name,GLib.Variant('s',value)
    yield MEDIA,None,'custom-keybindings',GLib.Variant('as',paths+[HOTKEY])


def save_record(record):
    write(BACKUP, json.dumps(record,ensure_ascii=False,indent=2).encode())


def refresh():
    if shutil.which('update-desktop-database'):
        subprocess.run(['update-desktop-database', str(MENU)], check=False)
    userctl('daemon-reload')


def install():
    if BACKUP.exists():
        raise ValueError('Обновление уже установлено. Для возврата используй --remove.')
    files = plan()
    if (UNITS/'timers.target.wants'/TIMER).is_symlink():
        raise ValueError('Уже есть пользовательский таймер Wintr.')
    record = dict(files=[], settings=[], timer=False)
    for path,(data,mode) in files.items():
        old = base64.b64encode(path.read_bytes()).decode() if path.exists() else None
        record['files'].append(dict(path=str(path),old=old,mode=mode,sha=sha(data)))
    for schema,path,key,new in desired():
        s = prefs(schema,path)
        if not s.is_writable(key) or s.get_value(key).equal(new):
            continue
        old = s.get_user_value(key)
        record['settings'].append(dict(schema=schema,path=path,key=key,old=old.print_(True)
                                       if old is not None else None,new=new.print_(True)))
    save_record(record)
    try:
        for path,(data,mode) in files.items():
            write(path,data,mode)
        for obj in record['settings']:
            s = prefs(obj['schema'],obj['path'])
            if not s.set_value(obj['key'], GLib.Variant.parse(None,obj['new'],None,None)):
                raise RuntimeError('Не удалось изменить настройку '+obj['key'])
        Gio.Settings.sync()
        refresh()
        record['timer'] = True
        save_record(record)
        userctl('enable','--now',TIMER)
        userctl('is-active','--quiet',TIMER)
    except Exception:
        remove()
        raise
    print('Wintr OS · Обновление рабочего стола установлено. Откат сохранён в', BACKUP)


def remove():
    record = json.loads(BACKUP.read_text())
    if record['timer']:
        userctl('disable','--now',TIMER,check=False)
        userctl('stop','wintr-watch.service',check=False)
    for obj in reversed(record['settings']):
        s = prefs(obj['schema'],obj['path'])
        key = obj['key']
        current = s.get_value(key)
        if current.print_(True) != obj['new']:
            if key == 'custom-keybindings':
                s.set_strv(key,[p for p in s.get_strv(key) if p != HOTKEY])
            else:
                print('Оставлено изменённое значение',key)
            continue
        if obj['old'] is not None:
            s.set_value(key,GLib.Variant.parse(None,obj['old'],None,None))
        else:
            s.reset(key)
    Gio.Settings.sync()
    for obj in reversed(record['files']):
        path = Path(obj['path'])
        if path.is_symlink() or not path.is_file() or sha(path.read_bytes()) != obj['sha']:
            print('Пропускаю изменённый или отсутствующий файл',path)
        elif obj['old'] is None:
            path.unlink()
        else:
            write(path,base64.b64decode(obj['old']),obj['mode'])
    refresh()
    BACKUP.rename(BACKUP.with_suffix('.restored'))
    print('Настройки рабочего стола восстановлены.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Обновление рабочего стола Wintr OS')
    parser.add_argument('--remove', action='store_true')
    args = parser.parse_args()
    if os.geteuid()==0 or platform.freedesktop_os_release().get('ID')!='wintr':
        parser.error('Запускай из обычной учётной записи Wintr OS, без sudo.')
    if Path('/run/archiso/bootmnt/winter/WINTR').exists():
        parser.error('Установка предназначена для системы на диске.')
    try:
        remove() if args.remove else install()
    except (OSError,ValueError,RuntimeError,subprocess.SubprocessError) as error:
        sys.exit(str(error))
