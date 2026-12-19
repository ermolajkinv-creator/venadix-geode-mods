#!/usr/bin/python3 -I
"""Add Desktop r3 to a Wintr 1.0 account. Supports existing Desktop r2 installs."""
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

BACKUP = base.STATE/'r3-before.json'
R2_QUICK = 'c2f2c6aa8c553ace38c1bb8eee02c3559dc402a8ad53e4a6026ab40cd7f77405'
SCRIPTS = ('wintr_boot.py', 'wintr_focus.py', 'wintr_media.py', 'r3_update.py', 'boot_profile.sh')
COMMANDS = {'webp':'Создать WebP', 'pdf':'Собрать фото в PDF', 'mp3':'Извлечь MP3'}
BOOT = 'wintr-boot.timer'
ACTIVITY = 'wintr-activity.timer'
LOGGER = Path('/etc/xdg/autostart/zeitgeist-datahub.desktop')
DAEMON = Path('/usr/lib/systemd/user/zeitgeist.service')


def entries(lib):
    for name, script, title, ru, icon, keywords in (
        ('wintr-boot', 'boot', 'Boot History', 'История загрузок', 'utilities-system-monitor',
         'загрузка;скорость;запуск;статистика;сбои;система;boot;startup;performance;'),
        ('org.wintr.Focus', 'focus', 'Focus', 'Фокус', 'preferences-system-time',
         'фокус;таймер;работа;отдых;перерыв;помодоро;focus;timer;pomodoro;')):
        yield name+'.desktop', f"""[Desktop Entry]
Type=Application
Name=Wintr · {title}
Name[ru]=Wintr · {ru}
Exec=/usr/bin/python3 -I "{lib}/wintr_{script}.py"
Icon={icon}
Terminal=false
Categories=Utility;
Keywords=Wintr;{keywords}
"""


def timer(description, target, delay):
    return f"""[Unit]
Description={description}
PartOf=graphical-session.target

[Timer]
OnActiveSec={delay}s
AccuracySec=3s
Unit={target}
RemainAfterElapse=yes

[Install]
WantedBy=graphical-session.target
"""


def can_delay():
    # The unmodified daemon starts its own Datahub. Keep any local customisation.
    if (os.getenv('XDG_CURRENT_DESKTOP') != 'GNOME' or not LOGGER.is_file()
            or not DAEMON.is_file() or (base.CONFIG/'autostart'/LOGGER.name).exists()):
        return False
    if 'Exec=zeitgeist-datahub' not in LOGGER.read_text().splitlines():
        return False
    check = subprocess.run(['/usr/bin/systemctl','--user','show','zeitgeist.service',
                            '-p','FragmentPath','-p','DropInPaths'],
                           capture_output=True,text=True,timeout=5)
    return (check.returncode == 0 and 'FragmentPath='+str(DAEMON) in check.stdout.splitlines()
            and 'DropInPaths=' in check.stdout.splitlines()
            and 'ExecStart=/usr/bin/zeitgeist-daemon' in DAEMON.read_text().splitlines()
            and '--no-datahub' in subprocess.run(['/usr/bin/zeitgeist-daemon','--help'],
                capture_output=True,text=True,timeout=5).stdout)


def plan():
    lib = base.LIB
    if any(c in str(lib) for c in '\n\r"\\`$%'):
        raise ValueError('Недопустимый путь к приложению')
    quick = lib/'wintr_quick.py'
    old_files = json.loads(base.BACKUP.read_text())['files']
    known = next((f['sha'] for f in old_files if f['path']==str(quick)), None)
    if quick.is_symlink() or not quick.is_file() or base.sha(quick.read_bytes()) != known:
        raise ValueError('Быстрый запуск изменён. Пользовательская версия сохранена.')
    new = (HERE/quick.name).read_bytes()
    files = {lib/name: ((HERE/name).read_bytes(),0o600) for name in SCRIPTS}
    if known != base.sha(new):
        if known != R2_QUICK:
            raise ValueError('Неизвестная версия быстрого запуска.')
        files[quick] = new,0o600

    def add(path, text, mode=0o644):
        files[path] = text.encode(),mode
    for name, text in entries(lib):
        add(base.MENU/name, text)
    if shutil.which('nautilus'):
        for arg,title in COMMANDS.items():
            add(base.DATA/'nautilus/scripts'/('Wintr — '+title),
                f'#!/bin/sh\nexec /usr/bin/python3 -I "{lib}/wintr_media.py" --{arg} -- "$@"\n',0o700)
    timers = [BOOT]
    add(base.UNITS/'wintr-boot.service', f"""[Unit]
Description=Record local Wintr boot timings

[Service]
Type=oneshot
ExecStart=/usr/bin/python3 -I "{lib}/wintr_boot.py" --record
TimeoutStartSec=30
Nice=19
CPUSchedulingPolicy=idle
IOSchedulingClass=idle
Slice=background.slice
NoNewPrivileges=yes
""")
    add(base.UNITS/BOOT, timer('Record Wintr boot timings once per session','wintr-boot.service',20))
    if can_delay():
        add(base.CONFIG/'autostart'/LOGGER.name,
            '[Desktop Entry]\nType=Application\nName=Zeitgeist Datahub\nExec=zeitgeist-datahub\nHidden=true\n')
        add(base.UNITS/ACTIVITY, timer('Start Zeitgeist once, after login','zeitgeist.service',30))
        timers.append(ACTIVITY)
    for path in [*files, *(base.UNITS/'graphical-session.target.wants'/t for t in timers)]:
        if path.is_symlink() or (path.exists() and path != quick):
            raise FileExistsError('Этот файл уже существует. Оставляю его без изменений. '+str(path))
    return files,timers


def save(record):
    base.write(BACKUP, json.dumps(record,ensure_ascii=False,indent=2).encode())


def remove():
    record = json.loads(BACKUP.read_text())
    if record['timers']:
        base.userctl('disable','--now',*record['timers'])
        base.userctl('stop','wintr-boot.service',check=False)
    for f in reversed(record['files']):
        path = Path(f['path'])
        if path.is_symlink() or not path.is_file() or base.sha(path.read_bytes()) != f['sha']:
            print('Пропускаю изменённый или отсутствующий файл',path)
        elif f['old'] is None:
            path.unlink()
        else:
            base.write(path,base64.b64decode(f['old']),f['mode'])
    base.refresh()
    BACKUP.replace(BACKUP.with_suffix('.restored'))
    print('Desktop r3 удалён. История и избранное сохранены.')


def install():
    if BACKUP.exists() or BACKUP.is_symlink():
        raise ValueError('Desktop r3 уже установлен.')
    first = not base.BACKUP.exists()
    if first:
        base.install()
    try:
        files,timers = plan()
        record = dict(files=[],timers=[])
        for path,(data,mode) in files.items():
            old = base64.b64encode(path.read_bytes()).decode() if path.exists() else None
            previous = stat.S_IMODE(path.stat().st_mode) if old is not None else mode
            record['files'].append(dict(path=str(path),old=old,mode=previous,sha=base.sha(data)))
        save(record)
        for path,(data,mode) in files.items():
            base.write(path,data,mode)
        base.refresh()
        record['timers'] = timers
        save(record)
        base.userctl('enable','--now',*timers)
        for unit in timers:
            base.userctl('is-active','--quiet',unit)
        base.userctl('start','wintr-boot.service')
    except Exception:
        if BACKUP.is_file():
            remove()
        if first:
            base.remove()
        raise
    print('Desktop r3 установлен. Файл отката', BACKUP)
    print('Таймеры', *timers)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Обновление Wintr OS · Desktop r3')
    parser.add_argument('--remove', action='store_true')
    args = parser.parse_args()
    if (os.geteuid()==0 or platform.freedesktop_os_release().get('ID')!='wintr'
            or Path('/run/archiso/bootmnt/winter/WINTR').exists()):
        parser.error('Запускай из обычной учётной записи в установленной Wintr OS.')
    try:
        remove() if args.remove else install()
    except (OSError,ValueError,RuntimeError,subprocess.SubprocessError) as error:
        sys.exit(str(error))
