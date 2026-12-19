#!/usr/bin/python3 -I
"""Versioned, user-only WintrCtrl install. Switch the launcher last."""
import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
FILES = ('wintrctrl.py', 'wintr_dashboard.py', 'wintr_info.py')
BASE = Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
ROOT = BASE/'wintrctrl'
ENTRY = BASE/'applications/winter-center.desktop'
OLD = BASE/'wintr-overview/overview.py'
BACKUP = ROOT/'previous.desktop'
MARKER = 'X-WintrCtrl-Managed=true'


def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        name = Path(temp.name)
        try:
            temp.write(data)
            temp.flush()
            os.fsync(temp.fileno())
            temp.close()
            os.replace(name, path)
        finally:
            name.unlink(missing_ok=True)


def change(remove=False):
    if ENTRY.is_symlink():
        raise ValueError('Ярлык является ссылкой. Сохранён без изменений.')
    old = ENTRY.read_bytes() if ENTRY.exists() else b''
    managed = MARKER.encode() in old.splitlines()
    if remove:
        if not managed:
            raise ValueError('Пользовательская версия WintrCtrl не активна.')
        if BACKUP.exists() and BACKUP.stat().st_size:
            atomic(ENTRY, BACKUP.read_bytes())
        else:
            ENTRY.unlink()
        return
    if old and not managed and f'Exec={OLD}'.encode() not in old.splitlines():
        raise ValueError('Найден другой пользовательский ярлык. Он оставлен без изменений.')
    if platform.freedesktop_os_release().get('ID') != 'wintr':
        raise ValueError('Требуется Wintr OS.')
    for file in ('/usr/local/lib/winteros/center.py','/usr/local/bin/wintr-disks'):
        if not Path(file).is_file():
            raise ValueError(f'В этой установке отсутствует {file}')
    ROOT.mkdir(mode=0o700, parents=True, exist_ok=True)
    version = Path(tempfile.mkdtemp(prefix='build-', dir=ROOT))
    try:
        for name in FILES:
            shutil.copyfile(HERE/name, version/name)
        subprocess.run(['/usr/bin/python3', '-I', str(version/'wintrctrl.py'), '--help'],
                       check=True, stdout=subprocess.DEVNULL)
        path = str(version/'wintrctrl.py')
        if any(c in path for c in '\n\r"\\`$%'):
            raise ValueError('Недопустимый путь к приложению')
        command = f'Exec=/usr/bin/python3 -I "{path}"'
        desktop = (HERE/'wintrctrl.desktop').read_text().replace('Exec=wintrctrl', command)
        desktop = desktop.replace('[Desktop Entry]', '[Desktop Entry]\n' + MARKER)
        (version/'wintrctrl.desktop').write_text(desktop)
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate', str(version/'wintrctrl.desktop')], check=True)
        if not managed:
            atomic(BACKUP, old)
        atomic(ENTRY, desktop.encode())
    except Exception:
        shutil.rmtree(version)
        raise


def main():
    parser = argparse.ArgumentParser(description='Установка WintrCtrl в текущем профиле')
    parser.add_argument('--remove', action='store_true', help='Вернуть исходный ярлык')
    args = parser.parse_args()
    if os.geteuid() == 0:
        parser.error('Запусти от обычного пользователя без sudo.')
    change(args.remove)
    if shutil.which('update-desktop-database'):
        subprocess.run(['update-desktop-database', str(ENTRY.parent)], check=False)
    print('Возвращён прежний ярлык.' if args.remove else 'WintrCtrl установлен. Открой его из меню приложений.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        sys.exit(str(exc))
