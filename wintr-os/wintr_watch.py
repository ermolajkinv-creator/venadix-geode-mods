#!/usr/bin/python3 -I
"""Lightweight timer job. No root, no upgrades and no cache deletion."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

from gi.repository import Gio

STATE = Path(os.environ.get('XDG_STATE_HOME') or Path.home()/'.local/state')/'wintr/watch.json'
DAY = 86400


def online():
    net = Gio.NetworkMonitor.get_default()
    return (net.get_network_available() and not net.get_network_metered() and
            net.get_connectivity() == Gio.NetworkConnectivity.FULL)


def updates():
    p = subprocess.run(['/usr/bin/checkupdates'], stdin=subprocess.DEVNULL, capture_output=True,
                       text=True, timeout=160, errors='replace')
    if p.returncode == 2:
        return 0
    if p.returncode:
        raise RuntimeError('Проверка репозиториев не удалась')
    return sum(' -> ' in line for line in p.stdout.splitlines())


def inspect(previous, now, disk, fetch):
    result = previous.copy()
    messages = []
    limit = min(8*1024**3, disk.total//10)
    if disk.free < limit:
        if not previous.get('low') or now-previous.get('warned', 0) >= DAY:
            messages.append(f'На системном разделе осталось {disk.free/1024**3:.1f} ГиБ.')
            result['warned'] = now
        result['low'] = True
    else:
        result['low'] = False
    if not 0 <= now-previous.get('checked', 0) < DAY:
        count = fetch()
        if count is not None:
            result.update(checked=now, updates=count)
            if count:
                messages.append(f'Обновлений пакетов: {count}. Открой WintrCtrl → Обновления.')
    return result, messages


def safe_fetch():
    if Path('/var/lib/pacman/db.lck').exists() or not online():
        return None
    try:
        return updates()
    except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
        print(exc)
        return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--test', action='store_true', help='Проверить без уведомлений и сохранения')
    args = parser.parse_args()
    try:
        last = json.loads(STATE.read_text())
        if not isinstance(last, dict) or not all(isinstance(v,(bool,int)) for v in last.values()):
            last = {}
    except (ValueError, OSError):
        last = {}
    result, messages = inspect({} if args.test else last, int(time.time()), shutil.disk_usage('/'), safe_fetch)
    if args.test:
        print(result, messages)
        return
    if messages:
        subprocess.run(['/usr/bin/notify-send','--app-name=Wintr OS','--icon=winteros',
                        'Wintr OS', '\n'.join(messages)], timeout=15, check=True)
    if result != last:
        STATE.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=STATE.parent, delete=False) as f:
            tmp = Path(f.name)
            try:
                f.write(json.dumps(result).encode())
                f.close()
                os.replace(tmp, STATE)
            finally:
                tmp.unlink(missing_ok=True)


if __name__ == '__main__':
    main()
