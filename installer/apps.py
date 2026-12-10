"""Install the WinterL desktop update on an existing WinterOS system."""
import contextlib
import fcntl
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile

from branding import RUNTIME_BUNDLE, entries, ensure_directory, is_live, winter_tree, write_file


def apply_files(files):
    """Prepare every replacement on its destination filesystem before switching."""
    pending = []
    replaced = []
    with contextlib.ExitStack() as cleanup:
        for path, data, mode in files:
            if path.is_symlink() or (path.exists() and not path.is_file()):
                raise ValueError(f'Путь для установки занят: {path}')
            exists = path.is_file()
            if exists and stat.S_IMODE(path.stat().st_mode) == mode and path.read_bytes() == data:
                continue
            ensure_directory(path.parent)
            stage = Path(cleanup.enter_context(tempfile.TemporaryDirectory(dir=path.parent)))
            if exists:
                os.link(path, stage / 'old')
            write_file(stage / 'new', data, mode)
            pending.append((stage, path))
        try:
            for stage, path in pending:
                os.replace(stage / 'new', path)
                replaced.append((stage, path))
        except BaseException:
            for stage, path in reversed(replaced):
                if (stage / 'old').exists():
                    os.replace(stage / 'old', path)
                else:
                    path.unlink()
            raise


def install(read, bundle, *, installed=False):
    root = Path('/')
    if not winter_tree(root):
        raise ValueError('Открой обновление в установленной WinterOS или в Live-сеансе WinterOS GNOME r2.')
    if os.geteuid() != 0:
        raise ValueError('Для установки приложений в WinterOS запусти файл через sudo python3.')
    live = not installed and is_live()
    paths = read('winterl-files.txt').decode().splitlines()
    payload = {item['scope'] + '/' + item['name']: item for item in entries(read)}
    keys = ['root/' + name for name in paths]
    if live:
        keys.append('live/usr/local/lib/winteros/to-target')
    files = [(root / payload[key]['name'], read(key), payload[key]['mode']) for key in keys]
    if live:
        # Both GUI installers read this path in preference to the read-only medium.
        files.append((RUNTIME_BUNDLE, bundle.read_bytes(), 0o644))
    with open('/run/winter-apps-update.lock', 'a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        apply_files(files)
        database_tool = shutil.which('update-desktop-database')
        if database_tool:
            subprocess.run([database_tool, '/usr/share/applications'], check=True)
    print('WinterL и WinterCtrl установлены. Открой их из меню приложений.')
    if live:
        print('В Live-сеансе обновление действует до перезагрузки. Установщик WinterOS также перенесёт эти приложения на диск.')
