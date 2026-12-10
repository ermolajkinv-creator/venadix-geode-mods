"""Actions offered by WinterL for local Windows and Android packages."""
import os
from pathlib import Path
import shutil
import subprocess


def select_file(value):
    path = Path(value).absolute()
    if not path.is_file() or not os.access(path, os.R_OK):
        raise ValueError(f'Не удалось прочитать файл «{path.name}».')
    if path.suffix.casefold() not in ('.apk', '.exe'):
        raise ValueError('Выбери файл Windows (.exe) или пакет Android (.apk).')
    return path


# Each entry pairs a visible action with the existing WinterOS handler and
# the runtime needed to perform it. The selected filename is appended verbatim.
ACTIONS = {
    '.exe': (
        ('Запустить в Wine', ('winter-exe',), 'wine'),
        ('Запустить с WinterC', ('winterc',), 'wine'),
        ('Добавить ярлык в меню', ('winter-pin-exe',), None),
    ),
    '.apk': (
        ('Установить и открыть в Waydroid', ('winter-android', 'open'), 'waydroid'),
        ('Установить на телефон по USB', ('winter-android', 'phone'), 'adb'),
    ),
}


class MissingEngine(RuntimeError):
    def __init__(self, engine):
        self.engine = engine
        self.title = 'Wine' if engine == 'wine' else 'Waydroid'
        super().__init__(f'Для этого файла нужно подготовить {self.title}.')


def require_runtime(runtime):
    if runtime in ('wine', 'waydroid'):
        engine = 'wine' if runtime == 'wine' else 'android'
        if subprocess.run(['winter-runtime', '--check', engine]).returncode != 0:
            raise MissingEngine(engine)
    elif runtime == 'adb' and not shutil.which('adb'):
        raise RuntimeError('Для установки APK по USB нужен пакет android-tools.')


def file_command(path, action=0):
    path = select_file(path)
    _, command, runtime = ACTIONS[path.suffix.casefold()][action]
    require_runtime(runtime)
    return [*command, str(path)]
