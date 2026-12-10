"""WinterOS Setup: prepare a GNOME live USB or install from a Linux terminal."""
import argparse
import fcntl
import os
from pathlib import Path
import subprocess
import sys
import zipfile

from branding import repair
from image import make_iso, check_source
from setup import install, recover


def main():
    parser = argparse.ArgumentParser(description='WinterOS Setup · GNOME')
    sub = parser.add_subparsers(dest='command', required=True)
    usb = sub.add_parser('usb', help='создать ISO с автозапуском GNOME')
    usb.add_argument('iso', type=Path)
    usb.add_argument('--output', type=Path, default=Path('WinterOS-0.1.3-GNOME-r2-x86_64.iso'))
    brand = sub.add_parser('branding', help='применить оформление в текущей WinterOS')
    brand.add_argument('--installed', action='store_true', help=argparse.SUPPRESS)
    check = sub.add_parser('check', help='сверить оригинальный ISO с выпуском 0.1.3')
    check.add_argument('iso', type=Path)
    target = sub.add_parser('install', help='установить WinterOS в UEFI на отдельный ext4')
    target.add_argument('iso', nargs='?', type=Path, help='исходный ISO; в Live можно опустить')
    sub.add_parser('recover', help='вернуть файлы Nyarch после прерванного переключения')
    args = parser.parse_args()
    bundle = Path(sys.argv[0]).resolve(strict=True)
    with zipfile.ZipFile(bundle) as archive:
        if args.command == 'check':
            check_source(args.iso)
        elif args.command == 'branding':
            repair(archive.read, bundle, args.installed)
        elif args.command == 'usb':
            make_iso(args.iso.resolve(strict=True), args.output.absolute(), archive.read, bundle)
        else:
            if os.geteuid() != 0:
                parser.exit(2, 'Для установки или восстановления запусти через sudo.\n')
            if not sys.stdin.isatty():
                parser.exit(2, 'Для выбора раздела и подтверждения нужен интерактивный терминал.\n')
            parent = os.environ.get('WINTER_SETUP_PARENT_MNT')
            if parent is None:
                os.environ['WINTER_SETUP_PARENT_MNT'] = os.readlink('/proc/self/ns/mnt')
                os.execvp('unshare', ['unshare','--mount','--propagation','private','--',sys.executable,'-I',str(bundle),*sys.argv[1:]])
            if os.readlink('/proc/self/ns/mnt') in (parent, os.readlink('/proc/1/ns/mnt')):
                raise ValueError('Не удалось изолировать монтирования.')
            with open('/run/winteros-setup.lock','a') as lock:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                if args.command == 'recover':
                    recover()
                else:
                    install(args.iso.resolve(strict=True) if args.iso else None,
                            archive.read)


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        sys.exit('Остановлено.')
    except (OSError, EOFError, ValueError, RuntimeError, subprocess.CalledProcessError) as err:
        sys.exit(str(err))
