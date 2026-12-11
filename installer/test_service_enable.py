"""Offline systemd setup is confined to the staged root, including the 139 fallback."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest


PROVISION = str(Path(__file__).with_name('provision.sh').resolve())
SHELL = '''
source "$1"
target=/fixture
profile=$2
arch-chroot() {
    [[ $1 == /fixture ]] || return 65
    shift
    if [[ $1 == /usr/bin/env ]]; then
        printf '%s\\n' "$@"
        return "$NATIVE_RC"
    fi
    printf 'fallback\\n'
    if [[ -v UNIT_CONFIG ]]; then
        bwrap --ro-bind / / --bind "$UNIT_CONFIG" /etc/systemd/system \\
            --ro-bind "$UNIT_VENDOR" /usr/lib/systemd/system -- "$@"
    fi
}
enable_services
'''


class ServiceEnableTests(unittest.TestCase):
    def invoke(self, rc, profile='full', **env):
        return subprocess.run(['bash', '-c', SHELL, 'service-test', PROVISION, profile],
                              env=dict(os.environ, NATIVE_RC=str(rc), **env),
                              text=True, capture_output=True)

    def test_native_offline_enable(self):
        full = self.invoke(0)
        self.assertEqual(full.returncode, 0, full.stderr)
        self.assertEqual(full.stdout.splitlines(), [
            '/usr/bin/env', 'SYSTEMD_OFFLINE=1', 'systemctl', '--no-reload', '--force', 'enable',
            'sddm.service', 'NetworkManager.service', 'nix-daemon.socket',
            'opt-winter-core.automount', 'opt-winter-miracle.automount',
        ])
        self.assertNotIn('automount', self.invoke(0, 'gnome').stdout)

    def test_recover_only_from_signal(self):
        normal_error = self.invoke(1)
        self.assertEqual(normal_error.returncode, 1)
        self.assertNotIn('fallback', normal_error.stdout)
        crash = self.invoke(139)
        self.assertEqual(crash.returncode, 0)
        self.assertIn('fallback', crash.stdout)

    def test_partial_transaction_repaired_without_running_systemd(self):
        tool = shutil.which('bwrap')
        if not tool or subprocess.run([tool, '--ro-bind', '/', '/', '--', 'true'],
                                      capture_output=True).returncode:
            self.skipTest('requires unprivileged mount namespaces')
        expected = {
            'display-manager.service': 'sddm.service',
            'multi-user.target.wants/NetworkManager.service': 'NetworkManager.service',
            'dbus-org.freedesktop.nm-dispatcher.service': 'NetworkManager-dispatcher.service',
            'network-online.target.wants/NetworkManager-wait-online.service': 'NetworkManager-wait-online.service',
            'sockets.target.wants/nix-daemon.socket': 'nix-daemon.socket',
        }
        auto = ('opt-winter-core.automount', 'opt-winter-miracle.automount')
        with tempfile.TemporaryDirectory() as work:
            vendor = Path(work) / 'vendor'
            vendor.mkdir()
            for unit in expected.values():
                (vendor / unit).write_text('[Unit]\nDescription=Test\n')
            for profile in ('gnome', 'full'):
                config = Path(work) / profile
                config.mkdir()
                (config / 'display-manager.service').symlink_to('/usr/lib/systemd/system/sddm.service')
                for unit in auto:
                    (config / unit).write_text('[Install]\nWantedBy=local-fs.target\n')
                for _ in range(2):
                    result = self.invoke(139, profile, UNIT_CONFIG=str(config), UNIT_VENDOR=str(vendor))
                    self.assertEqual(result.returncode, 0, result.stderr)
                    for link, unit in expected.items():
                        self.assertEqual((config / link).readlink(), Path('/usr/lib/systemd/system') / unit)
                    for unit in auto:
                        link = config / 'local-fs.target.wants' / unit
                        if profile == 'full':
                            self.assertEqual(link.readlink(), Path('/etc/systemd/system') / unit)
                        else:
                            self.assertFalse(link.is_symlink())
