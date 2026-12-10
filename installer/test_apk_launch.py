"""Install/launch regressions with synthetic APKs and Waydroid's async binder API."""
import importlib.util
import io
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch
import zipfile


lib = Path(__file__).resolve().parents[1] / 'root/usr/local/lib/winteros'
spec = importlib.util.spec_from_file_location('install_apk', lib / 'install-apk.py')
apk = importlib.util.module_from_spec(spec)
with patch.object(sys, 'path', [str(lib), *sys.path]):
    spec.loader.exec_module(apk)


def make_apk(manifest):
    archive = io.BytesIO()
    with zipfile.ZipFile(archive, 'w') as stream:
        stream.writestr('AndroidManifest.xml', manifest)
    return archive


def compiled(utf8):
    strings = bytearray()
    offsets = []
    for value in ('manifest', 'package', 'org.example.winter'):
        offsets.append(len(strings))
        if utf8:
            strings.extend(bytes([len(value), len(value)]) + value.encode() + b'\x00')
        else:
            strings.extend(struct.pack('<H', len(value)) + value.encode('utf-16le') + b'\x00\x00')
    strings.extend(bytes(-len(strings) % 4))
    pool = (struct.pack('<HH6I', 1, 28, 40 + len(strings), 3, 0, 0x100 if utf8 else 0, 40, 0)
            + struct.pack('<3I', *offsets) + strings)
    nil = 0xffffffff
    node = (struct.pack('<HHIII', 0x0102, 16, 56, 1, nil)
            + struct.pack('<II6H', nil, 0, 20, 20, 1, 0, 0, 0)
            + struct.pack('<IIIHBBI', nil, 1, nil, 8, 0, 3, 2))
    return struct.pack('<HHI', 3, 8, 8 + len(pool) + len(node)) + pool + node


class ManifestTests(unittest.TestCase):
    def test_android_manifests(self):
        for manifest in (compiled(True), compiled(False), b'<manifest package="org.example.winter"/>'):
            with self.subTest(manifest=manifest[:8]):
                self.assertEqual(apk.package_id(make_apk(manifest)), 'org.example.winter')

    def test_broken_manifests(self):
        for manifest in (compiled(True)[:-1], b'<manifest package="../app"/>', b'<not-a-manifest/>'):
            with self.subTest(manifest=manifest[:8]), self.assertRaises(ValueError):
                apk.package_id(make_apk(manifest))


class AndroidLaunchTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.icon = Path(directory.name) / 'org.example.png'
        self.desktop = Path(directory.name) / 'waydroid.org.example.desktop'
        self.service = Mock()
        self.service.installApp.return_value = 0
        self.service.getAppName.return_value = 'Example'
        self.service.getAppInfo.return_value = {'componentClassName': '.MainActivity'}
        run_patch = patch.object(apk.subprocess, 'run')
        self.run = run_patch.start()
        self.addCleanup(run_patch.stop)

    def launch(self):
        return apk.install_and_open(self.service, 'org.example', '/data/waydroid_tmp/sample.apk',
                                    self.icon, self.desktop, timeout=0)

    def test_clean_install(self):
        self.service.getAppName.side_effect = ['', 'Example']
        self.service.getAppInfo.side_effect = [None, {'componentClassName': '.MainActivity'}]
        self.assertTrue(self.launch()[0])
        self.service.installApp.assert_called_once_with('/data/waydroid_tmp/sample.apk')
        self.run.assert_called_once_with(['waydroid', 'app', 'launch', 'org.example'], check=True)

    def test_replacement_without_confirmation_never_launches_previous_version(self):
        self.icon.write_bytes(b'old')
        with self.assertRaisesRegex(RuntimeError, 'не подтвердил'):
            self.launch()
        self.run.assert_not_called()

    def test_replacement_after_refresh(self):
        self.icon.write_bytes(b'old')
        def install(guest_path):
            self.icon.write_bytes(b'replacement')
            return 0
        self.service.installApp.side_effect = install
        self.assertTrue(self.launch()[0])
        self.run.assert_called_once()

    def test_no_android_activity(self):
        self.service.getAppName.side_effect = ['', 'Background service']
        self.service.getAppInfo.return_value = None
        opened, message = self.launch()
        self.assertFalse(opened)
        self.assertIn('установлен', message)
        self.run.assert_not_called()

    def test_android_rejects_apk(self):
        self.service.installApp.return_value = -1
        with self.assertRaisesRegex(RuntimeError, 'отклонил'):
            self.launch()
        self.run.assert_not_called()

    def test_launch_command_fails_after_install(self):
        self.service.getAppName.side_effect = ['', 'Example']
        self.service.getAppInfo.side_effect = [None, {'componentClassName': '.MainActivity'}]
        self.run.side_effect = subprocess.CalledProcessError(1, 'waydroid')
        with self.assertRaisesRegex(RuntimeError, 'APK установлен'):
            self.launch()


if __name__ == '__main__':
    unittest.main()
