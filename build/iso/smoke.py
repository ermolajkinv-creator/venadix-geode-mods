"""Boot an unmodified optical image and check the running system via its guest agent."""
import argparse
import base64
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time


class Agent:
    def __init__(self, path):
        self.path = str(path)

    def call(self, operation, **arguments):
        identifier = time.monotonic_ns()
        request = {'execute': operation, 'arguments': arguments, 'id': identifier}
        with socket.socket(socket.AF_UNIX) as channel:
            channel.settimeout(4)
            channel.connect(self.path)
            channel.sendall(json.dumps(request).encode() + b'\n')
            with channel.makefile('rb') as stream:
                for line in stream:
                    response = json.loads(line.lstrip(b'\xff'))
                    if response.get('id') == identifier:
                        if 'error' in response:
                            raise RuntimeError(f'{operation}: {response["error"]}')
                        return response['return']
        raise OSError('Guest agent socket closed')

    def shell(self, script):
        start = self.call('guest-exec', path='/usr/bin/bash', arg=['-c', script],
                          **{'capture-output': True})
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline:
            status = self.call('guest-exec-status', pid=start['pid'])
            if status.get('exited'):
                output = b''.join(base64.b64decode(status.get(key, ''))
                                  for key in ('out-data', 'err-data'))
                return status.get('exitcode', 1), output.decode(errors='replace')
            time.sleep(1)
        raise TimeoutError('Guest command timed out')


def boot(iso, mode, work):
    accelerated = os.access('/dev/kvm', os.R_OK | os.W_OK)
    agent = Agent(work / 'agent.sock')
    serial = work / 'serial.log'
    cmd = ['qemu-system-x86_64', '-machine', 'q35',
           '-accel', 'kvm' if accelerated else 'tcg,thread=multi',
           '-cpu', 'host' if accelerated else 'max', '-smp', '2', '-m', '4096',
           '-boot', 'order=d', '-cdrom', str(iso), '-display', 'none',
           '-vga', 'virtio', '-nic', 'none', '-no-reboot',
           '-serial', 'file:' + str(serial),
           '-device', 'virtio-serial', '-chardev',
           'socket,path=' + agent.path + ',server=on,wait=off,id=ga',
           '-device', 'virtserialport,chardev=ga,name=org.qemu.guest_agent.0']
    if mode == 'uefi':
        ovmf = Path('/usr/share/OVMF')
        variables = work / 'VARS.fd'
        shutil.copyfile(ovmf / 'OVMF_VARS_4M.fd', variables)
        cmd += ['-drive', f'if=pflash,format=raw,readonly=on,file={ovmf}/OVMF_CODE_4M.fd',
                '-drive', f'if=pflash,format=raw,file={variables}']
    print(f'Booting {mode.upper()} ({"KVM" if accelerated else "TCG"})', flush=True)
    guest = subprocess.Popen(cmd)
    started = time.monotonic()
    try:
        # Guest-agent readiness proves the real ISO bootloader, kernel, initramfs,
        # live root mount, PID 1 and device-activated systemd service have run.
        while time.monotonic() - started < (300 if accelerated else 1200):
            if guest.poll() is not None:
                raise RuntimeError(f'VM exited with {guest.returncode}')
            try:
                agent.call('guest-ping')
                break
            except (OSError, ValueError):
                time.sleep(4)
        else:
            raise TimeoutError('No guest-agent response after ISO boot')
        firmware_test = 'test -d /sys/firmware/efi' if mode == 'uefi' else 'test ! -d /sys/firmware/efi'
        status, output = agent.shell('set -eu\n' + firmware_test + '''
source /etc/os-release
printf 'Started %s on %s\\n' "$PRETTY_NAME" "$(uname -r)"
test "$ID" = winteros
test -x /usr/local/bin/winter-ai
test -f /run/archiso/bootmnt/winter/WinterOS-Setup.pyz
test "$(basename "$(readlink -f /etc/systemd/system/display-manager.service)")" = winter-greeter.service
runuser -u liveuser -- env HOME=/home/liveuser TERM=xterm fastfetch --pipe true --structure OS | grep -i WinterOS
''')
        print(output, flush=True)
        if status:
            raise RuntimeError('Running guest identity checks failed')
        if mode == 'uefi':
            deadline = time.monotonic() + (720 if accelerated else 1500)
            while time.monotonic() < deadline:
                status, output = agent.shell('''
if pgrep -u liveuser -x gnome-shell > /dev/null; then
    loginctl list-sessions --no-legend
    exit 0
fi
if systemctl is-failed --quiet winter-prepare-live.service; then
    journalctl -b --no-pager -u winter-prepare-live.service -n 40
    exit 2
fi
exit 1
''')
                if status == 0:
                    print('Autologin started GNOME Shell as liveuser\n' + output, flush=True)
                    break
                if status == 2:
                    raise RuntimeError(output)
                time.sleep(10)
            else:
                _, details = agent.shell('journalctl -b --no-pager -n 70 -u winter-prepare-live -u winter-greeter')
                raise TimeoutError('GNOME Shell did not start as liveuser\n' + details)
        print(f'{mode.upper()} passed after {time.monotonic() - started:.0f}s', flush=True)
    except Exception:
        if serial.exists():
            print(serial.read_bytes()[-9000:].decode(errors='replace'), flush=True)
        raise
    finally:
        guest.terminate()
        try:
            guest.wait(timeout=10)
        except subprocess.TimeoutExpired:
            guest.kill()
            guest.wait()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('iso', type=Path)
    parser.add_argument('mode', choices=('bios', 'uefi'))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='winter-boot-') as tmp:
        boot(args.iso.resolve(strict=True), args.mode, Path(tmp))
