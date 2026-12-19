"""Small, read-only data sources for the WintrCtrl dashboard."""
import json
import platform
import shlex
from pathlib import Path
import shutil
import subprocess
import time

GIB = 1024**3


def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ""


def processor(stat):
    # guest and guest_nice are already included in user and nice.
    fields = [int(x) for x in stat.splitlines()[0].split()[1:9]]
    return sum(fields), sum(fields[3:5])


def utilization(old, new):
    elapsed = new[0] - old[0]
    if elapsed <= 0:
        return None
    return max(0, min(1, 1 - (new[1] - old[1]) / elapsed))


def memory(info):
    kb = {line.split(':')[0]: int(line.split()[1]) for line in info.splitlines()
          if line.startswith(('MemTotal:', 'MemAvailable:', 'SwapTotal:', 'SwapFree:'))}
    return tuple(((kb[total] - kb[free]) * 1024, kb[total] * 1024) for total, free in
                 [('MemTotal', 'MemAvailable'), ('SwapTotal', 'SwapFree')])


def network(raw):
    result = {}
    for line in raw.splitlines():
        name, _, data = line.rpartition(':')
        fields = data.split()
        if name.strip() not in ('', 'lo') and len(fields) >= 9:
            result[name.strip()] = int(fields[0]), int(fields[8])
    return result


def rates(old, new, seconds):
    if seconds <= 0:
        return {}
    return {dev: tuple(max(0, a-b) / seconds for a, b in zip(new[dev], old[dev]))
            for dev in new if dev in old}


def sensors(base=Path('/sys/class')):
    temps = {}
    for chip in sorted((base/'hwmon').glob('hwmon*')):
        name = read(chip/'name')
        if name not in ('coretemp', 'k10temp', 'zenpower', 'nvme', 'amdgpu', 'nouveau'):
            continue
        value = read(chip/'temp1_input')
        if value.lstrip('-').isdigit():
            group = {'nvme': 'SSD', 'amdgpu': 'GPU', 'nouveau': 'GPU'}.get(name, 'ЦП')
            temps[group] = max(int(value)/1000, temps.get(group, -273))
    batteries = []
    for dev in sorted((base/'power_supply').glob('*')):
        if read(dev/'type') != 'Battery':
            continue
        cap = read(dev/'capacity')
        if not cap.isdigit():
            continue
        state = {'Charging': 'зарядка', 'Discharging': 'от батареи',
                 'Full': 'заряжена', 'Not charging': 'без зарядки'}.get(read(dev/'status'), '')
        text = f'{dev.name}   {cap}%  {state}'
        for prefix in ('energy', 'charge'):
            full, design = (read(dev/f'{prefix}_{key}') for key in ('full', 'full_design'))
            if full.isdigit() and design.isdigit() and int(design):
                text += f'   ·   ёмкость {100*int(full)/int(design):.0f}% от заводской'
                break
        batteries.append(text)
    return temps, batteries


def sample():
    proc = Path('/proc')
    ram, swap = memory(read(proc/'meminfo'))
    return dict(timestamp=time.monotonic(), cpu=processor(read(proc/'stat')),
                net=network(read(proc/'net/dev')), ram=ram, swap=swap,
                uptime=int(float(read(proc/'uptime').split()[0])),
                disk=shutil.disk_usage('/'), sensors=sensors())


def run(argv, timeout=30, empty_code=None):
    cmd = subprocess.run(argv, capture_output=True, stdin=subprocess.DEVNULL,
                         encoding='utf-8', errors='replace', timeout=timeout)
    if cmd.returncode == empty_code:
        return ''
    if cmd.returncode:
        raise RuntimeError(cmd.stderr.strip()[:360] or f'{argv[0]} завершился с кодом {cmd.returncode}')
    return cmd.stdout


def disks():
    return json.loads(run(['/usr/local/bin/wintr-disks', '--json']))


def inventory(data):
    firmware = data['firmware']
    current = next((f"Boot{e['id']}  {e['name']}" for e in firmware if e['current']), 'нет данных')
    rows = []
    for d in data['devices']:
        if d['type'] != 'part' and not d['root'] and not d['efi'] and d['type'] not in ('lvm', 'crypt'):
            continue
        uid = d['partuuid'].lower()
        matched = [f"Boot{e['id']}  {e['name']}" for e in firmware
                   if uid and e['partuuid'].lower() == uid]
        if d['root']:
            role = 'Текущая система'
        elif d['efi']:
            role = f'EFI · записей {len(matched)}' if matched else 'EFI'
        elif d['fstype'] == 'swap':
            role = 'Подкачка'
        else:
            role = ', '.join(d['mountpoints']) or 'Не подключён'
        rows.append((d['name'], d['label'] or d['partlabel'] or '—', d['fstype'] or '—',
                     f"{d['size_bytes']/GIB:.1f}", role, uid, matched))
    return current, rows


def updates():
    raw = run(['/usr/bin/checkupdates'], timeout=120, empty_code=2)
    result = []
    for line in raw.splitlines():
        fields = line.split()
        if len(fields) != 4 or fields[2] != '->':
            raise ValueError(f'Не удалось прочитать строку обновления {line[:100]}')
        result.append((fields[0], fields[1], fields[3], 'Доступно'))
    return result


def packages():
    result = dict(line.split(maxsplit=1) for line in run(['/usr/bin/pacman', '-Q']).splitlines())
    if not result:
        raise ValueError('База pacman пуста')
    return result


def changes(previous, now):
    return [(name, previous.get(name, '—'), now.get(name, '—'),
             'Добавлен' if name not in previous else 'Удалён' if name not in now else 'Изменён')
            for name in sorted(previous.keys() | now.keys()) if previous.get(name) != now.get(name)]


def mapping(path):
    if not path.exists():
        return {}
    if path.stat().st_size > 8 * 1024 * 1024:
        raise ValueError('Слишком большой файл ' + path.name)
    data = json.loads(path.read_text(encoding='utf-8'))
    if not isinstance(data, dict) or not all(isinstance(v, str) and '\0' not in v for v in data.values()):
        raise ValueError('Повреждены данные ' + path.name)
    return data


def hardware():
    cpu = next((line.partition(':')[2].strip() for line in read(Path('/proc/cpuinfo')).splitlines()
                if line.startswith('model name')), platform.machine())
    devices = [cpu]
    try:
        pci = subprocess.run(['/usr/bin/lspci', '-mm'], env={'LC_ALL':'C', 'PATH':'/usr/bin'},
                             capture_output=True, text=True, timeout=8, check=True)
        for line in pci.stdout.splitlines():
            parts = shlex.split(line)
            if len(parts) >= 4 and parts[1] in ('VGA compatible controller','3D controller','Display controller'):
                name = parts[3]
                if '[' in name and name.endswith(']'):
                    name = name.rsplit('[',1)[1][:-1]
                devices.append(name)
    except (OSError, ValueError, subprocess.SubprocessError):
        pass
    return '    ·    '.join(devices)


def subsystem(mode):
    """Use Wintr OS's public, non-interactive LSA and LSW inventory commands."""
    import re
    patterns = {'lsa': r'[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)*',
                'lsw': r'[0-9a-f]{64}'}
    pattern = patterns[mode]
    exe = '/usr/local/bin/' + mode
    apps = []
    for line in run([exe, '--list'], 12).splitlines():
        key, sep, title = line.partition('\t')
        if sep and re.fullmatch(pattern, key):
            apps.append((key, title or key))
    try:
        status = run([exe, '--status'], 12).strip()
    except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
        status = str(exc)
    return status, apps
