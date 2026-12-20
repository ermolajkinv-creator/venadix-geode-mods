"""One-time, opt-in polkit action for an active user's HID++ control interface."""
import subprocess
from pathlib import Path

RULE = Path('/etc/udev/rules.d/69-wintr-logitech.rules')
TEXT = '''# Wintr Desktop r6. Active local seat, Bolt control interface and M750 Bluetooth.
ACTION=="remove", GOTO="wintr_m750_end"
SUBSYSTEM!="hidraw", GOTO="wintr_m750_end"
KERNELS=="0005:046D:B02C.*", TAG+="uaccess"
KERNELS=="0003:046D:C548.*", ENV{ID_USB_INTERFACE_NUM}=="02", TAG+="uaccess"
LABEL="wintr_m750_end"
'''


def command(remove=False):
    # No user-supplied paths, parameters or imports from the user's directory.
    action = "revoke" if remove else "grant"
    code = f'path={str(RULE)!r}\ncontent={TEXT.encode()!r}\naction={action!r}\n'+'''\
import os,subprocess
from pathlib import Path
p=Path(path)
if p.is_symlink() or (p.exists() and (not p.is_file() or p.read_bytes()!=content)):
    raise SystemExit("Unexpected rule; leaving it unmodified")
if action=="revoke":
    if p.exists(): p.unlink()
elif not p.exists():
    with p.open("xb") as f:
        f.write(content)
        os.fchmod(f.fileno(),0o644)
subprocess.run(["/usr/bin/udevadm","control","--reload-rules"],check=True,timeout=10)
for h in Path("/sys/class/hidraw").glob("hidraw*"):
    d=(h/"device").resolve()
    if d.name.startswith("0005:046D:B02C.") or (
        d.name.startswith("0003:046D:C548.") and
        (d.parent/"bInterfaceNumber").read_text().strip()=="02"):
        subprocess.run(["/usr/bin/udevadm","trigger","--action=change","--settle",str(h)],check=True,timeout=10)
'''
    return ['/usr/bin/systemd-run','--wait','--quiet','--collect','--unit=wintr-m750-'+action,
            '--description=Wintr · '+('Отозвать' if remove else 'Разрешить')+' доступ к Logitech M750 и Logi Bolt',
            '--property=ProtectHome=yes','--property=NoNewPrivileges=yes',
            '--property=RuntimeMaxSec=45','/usr/bin/python3','-I','-c',code]


def request(remove=False):
    return subprocess.run(command(remove), stdin=subprocess.DEVNULL, capture_output=True,
                          text=True, timeout=150)
