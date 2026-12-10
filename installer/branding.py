"""Install release-owned assets and apply them to the currently running WinterOS."""
import json
import os
from pathlib import Path
import stat
import subprocess
import tempfile

MEDIA = Path('/run/archiso/bootmnt')
RUNTIME_BUNDLE = Path('/run/winteros/WinterOS-Setup.pyz')


def entries(read):
    return json.loads(read('payload.json'))


def ensure_directory(directory):
    missing = []
    while not directory.exists():
        missing.append(directory)
        directory = directory.parent
    for directory in reversed(missing):
        directory.mkdir(mode=0o755, exist_ok=True)
        directory.chmod(0o755)


def write_file(path, data, mode):
    ensure_directory(path.parent)
    if path.is_file() and not path.is_symlink() and path.read_bytes() == data and stat.S_IMODE(path.stat().st_mode) == mode:
        return
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        tmp = Path(out.name)
        try:
            out.write(data)
            out.flush()
            os.fchmod(out.fileno(), mode)
            os.replace(tmp, path)
        finally:
            tmp.unlink(missing_ok=True)


def deploy(read, directory, scope, *, branding_only=False):
    for entry in entries(read):
        if entry['scope'] == scope and (not branding_only or entry['brand']):
            name = entry['name']
            write_file(directory / name, read(scope + '/' + name), entry['mode'])


def winter_tree(root):
    path = root / 'etc/winteros-release'
    return path.is_file() and 'NAME=WinterOS' in path.read_text().splitlines()


def is_live():
    if not winter_tree(MEDIA / 'winter/root'):
        return False
    result = subprocess.run(['findmnt','-rn','--mountpoint',str(MEDIA),'-o','FSTYPE,OPTIONS'],
                            capture_output=True, text=True)
    fields = result.stdout.split()
    return result.returncode == 0 and len(fields) == 2 and fields[0] == 'iso9660' and 'ro' in fields[1].split(',')


def repair(read, bundle, installed=False):
    if os.geteuid() != 0:
        raise ValueError('Запусти обновление через sudo в WinterOS.')
    root = Path('/')
    live = not installed and is_live()
    present = winter_tree(root)
    if not present and not live:
        raise ValueError('В этой системе не обнаружена WinterOS. Загрузись в WinterOS с диска или флешки.')
    # An early 0.1.3 boot can omit the entire WinterOS payload. Restore the small
    # root overlay in this case; models and offline packages stay on the medium.
    incomplete_live = live and not (root / 'usr/local/bin/winter-ai').is_file()
    deploy(read, root, 'root', branding_only=present and not incomplete_live)
    if live:
        deploy(read, root, 'live')
        media_link = Path('/usr/local/share/winteros/media')
        if not os.path.lexists(media_link):
            media_link.symlink_to(MEDIA / 'winter/media', target_is_directory=True)
        if bundle != RUNTIME_BUNDLE:
            write_file(RUNTIME_BUNDLE, bundle.read_bytes(), 0o644)
    subprocess.run(['/usr/local/lib/winteros/apply-branding', *(['--live'] if live else [])], check=True)
    if live:
        subprocess.run(['systemctl', 'daemon-reload'], check=True)
    print('Оформление WinterOS применено. Открой новый терминал и запусти fastfetch или neofetch.')
    if live:
        print('Это Live-сеанс. Для следующих загрузок создай обновлённый ISO командой usb.')
