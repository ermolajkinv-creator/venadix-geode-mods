#!/usr/bin/python3 -I
"""Install or undo Wintr OS ARM64 support and single-file verification."""
import argparse
import base64
import fcntl
import json
import os
from pathlib import Path
import platform
import stat
import subprocess
import sys
from contextlib import contextmanager

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import desktop_update as base
import r4_update as r4

BACKUP = base.STATE/'r5-before.json'
SCRIPTS = ('lsa_arm.py','r5_update.py','wintr_verify.py')
R2_FILES = 'cc15321e2099d1fae6e6d95bce96716df86e6c278f24580da3a996606b6798d8'
R4 = {
    'lsa_vm.py':'89df27fde808393ba7e21bfef5d03e024e5c146ba9aa08cc4c0b8fcf0e24f059',
    'lsa_formats.py':'17ed4604b7716f6f1586f844bdef983cc6ca3a095624d91a47d17c56ced9348c',
    'lsa_gsi.py':'966ded593bbac23fdc6ec0d4843a84e2c7cbb3a11ebb77ac51ec6ecd747265c0',
    'lsa_images.py':'a108b45d59d50de42f8eb298cfa81b8edcda56cd4c20bac4e6bc7d9ffb68e5bd',
    'wintr_apps.py':'ea41b2b576de1f477f16853ee4eb56b39ff28a30d00a334ae29357fd346b7dc0',
}


def images_entry(lib):
    return r4.images_entry(lib).replace(';QEMU;', ';QEMU;ARM64;AArch64;')


@contextmanager
def locked():
    BACKUP.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    fd = os.open(BACKUP.parent,os.O_DIRECTORY|os.O_NOFOLLOW)
    try:
        fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
        yield
    finally:
        os.close(fd)


def read(path):
    if path.is_symlink() or not path.is_file() or path.stat().st_size > 2**21:
        raise ValueError(f'Отсутствует или изменён файл Wintr. {path}')
    return path.read_bytes()


def manifest(path):
    return {f['path']:f['sha'] for f in json.loads(read(path))['files']}


def originals():
    files = {base.LIB/name:sha for name,sha in R4.items()}
    files[base.LIB/'wintr_files.py'] = R2_FILES
    files[base.MENU/r4.IMAGES_DESKTOP] = base.sha(r4.images_entry(base.LIB).encode())
    return files


def plan():
    recorded = manifest(r4.BACKUP)
    desktop = manifest(base.BACKUP)
    tool = str(base.LIB/'wintr_files.py')
    recorded[tool] = desktop.get(tool)
    apps = base.LIB/'wintr_apps.py'
    # On a fresh r4 install desktop_update owns the launcher itself.
    if str(apps) not in recorded:
        recorded[str(apps)] = desktop.get(str(apps))
    files = {}
    for name in SCRIPTS:
        path = base.LIB/name
        if path.is_symlink() or path.exists():
            raise FileExistsError('Этот файл уже существует. Оставляю его без изменений. '+str(path))
        files[path] = read(HERE/name),0o600,None
    for path,sha in originals().items():
        old = read(path)
        if base.sha(old) != recorded.get(str(path)):
            raise ValueError('Файл Wintr был изменён. Пользовательская версия сохранена. '+str(path))
        if path.name == r4.IMAGES_DESKTOP:
            new = images_entry(base.LIB).encode()
        else:
            new = read(HERE/path.name)
        if new == old:
            continue
        if base.sha(old) != sha:
            raise ValueError('Неизвестная версия файла Wintr. Файлы сохранены. '+str(path))
        files[path] = new,stat.S_IMODE(path.stat().st_mode)&0o777,old
    return files


def restore(items):
    allowed = originals()
    new = {base.LIB/name for name in SCRIPTS}
    # Validate the whole backup before changing a single file.
    pending = {}
    for item in items:
        path = Path(item['path'])
        old = None if item['old'] is None else base64.b64decode(item['old'],validate=True)
        if (path in pending or (old is None and path not in new)
                or (old is not None and base.sha(old) != allowed.get(path))):
            raise ValueError('Неверный файл отката Wintr.')
        if (path.is_symlink() or not path.is_file() or base.sha(read(path)) != item['sha']):
            raise ValueError('Файл изменён после установки. Сохранены изменения и резервная копия. '+str(path))
        pending[path] = old,item['mode'] & 0o777
    for path,(old,mode) in reversed(pending.items()):
        if old is None:
            path.unlink()
        else:
            base.write(path,old,mode)


def undo_new_layers(record):
    # A bundled fresh r4 install contains r5 modules which depend on lsa_arm.
    if record['created_r4']:
        r4.remove()
        if record['created_base']:
            import r3_update
            r3_update.remove()
            base.remove()


def remove():
    with locked():
        record = json.loads(read(BACKUP))
        restore(record['files'])
        undo_new_layers(record)
        BACKUP.replace(BACKUP.with_suffix('.restored'))
        r4.refresh()
        print('Desktop r5 удалён. Образы и данные Android сохранены.')


def install():
    with locked():
        if BACKUP.exists() or BACKUP.is_symlink():
            raise ValueError('Desktop r5 уже установлен.')
        if r4.BACKUP.is_symlink() or base.BACKUP.is_symlink():
            raise ValueError('Проверь файлы резервных копий рабочего стола.')
        record = dict(files=[],created_r4=not r4.BACKUP.exists(),created_base=not base.BACKUP.exists())
        if record['created_r4']:
            r4.install()
        written = []
        try:
            files = plan()
            for path,(data,mode,old) in files.items():
                previous = None if old is None else base64.b64encode(old).decode()
                record['files'].append(dict(path=str(path),old=previous,mode=mode,sha=base.sha(data)))
            base.write(BACKUP,json.dumps(record,ensure_ascii=False,indent=2).encode())
            for item in record['files']:
                path = Path(item['path'])
                data,mode,old = files[path]
                if path.is_symlink() or (path.exists() if old is None else read(path) != old):
                    raise ValueError('Файл изменился в ходе установки. '+str(path))
                base.write(path,data,mode)
                written.append(item)
            r4.refresh()
        except Exception:
            restore(written)
            undo_new_layers(record)
            if BACKUP.is_file():
                BACKUP.replace(BACKUP.with_suffix('.restored'))
            raise
        print('LSA · Desktop r5 установлен. Резервная копия',BACKUP)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Обновление Wintr OS · Desktop r5')
    parser.add_argument('--remove',action='store_true')
    args = parser.parse_args()
    if (os.geteuid()==0 or platform.freedesktop_os_release().get('ID')!='wintr'
            or Path('/run/archiso/bootmnt/winter/WINTR').exists()):
        parser.error('Запускай из обычной учётной записи в установленной Wintr OS.')
    try:
        remove() if args.remove else install()
    except (OSError,ValueError,RuntimeError,KeyError,TypeError,subprocess.SubprocessError) as error:
        sys.exit(str(error))
