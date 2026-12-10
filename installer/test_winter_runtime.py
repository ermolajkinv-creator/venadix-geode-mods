from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch, mock_open
import subprocess

ROOT = Path(__file__).resolve().parents[1]
loader = SourceFileLoader('runtime', str(ROOT / 'root/usr/local/bin/winter-runtime'))
runtime = module_from_spec(spec_from_loader('runtime', loader))
loader.exec_module(runtime)


class RuntimeInstall(unittest.TestCase):
    def test_check_without_installation(self):
        with patch.object(runtime, 'missing', return_value=['wine']), patch.object(runtime, 'install') as install:
            self.assertEqual(runtime.main(['--check', 'wine']), 1)
            install.assert_not_called()
        with patch.object(runtime, 'missing', return_value=[]), patch.object(runtime, 'install') as install:
            self.assertEqual(runtime.main(['wine']), 0)
            install.assert_not_called()

    def test_installed_rolling_transaction_remains_interactive(self):
        with (patch.object(runtime, 'winter_system', return_value=True),
              patch('builtins.open', mock_open()), patch.object(runtime.fcntl, 'flock'),
              patch.object(runtime, 'missing', return_value=['wine']),
              patch.object(runtime, 'from_live', return_value=False),
              patch.object(runtime.subprocess, 'call', return_value=0) as call):
            self.assertEqual(runtime.install('wine'), 0)
            call.assert_called_once_with(['/usr/bin/pacman', '-Syu', 'wine'])

    def test_live_uses_only_signed_packages_from_medium(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            pool = folder / 'winter/pkgs'
            pool.mkdir(parents=True)
            stamp = folder / 'winter/root/etc/winteros-release'
            stamp.parent.mkdir(parents=True)
            stamp.write_text('NAME=WinterOS\n')
            db = folder / 'winter-live.db'
            db.touch()
            response = subprocess.CompletedProcess([], 0, 'iso9660 ro,relatime\n')
            seen = []

            def pacman(args):
                config = Path(args[2]).read_text()
                self.assertIn('Server = file://' + str(pool), config)
                self.assertIn('SigLevel = Required DatabaseOptional', config)
                self.assertEqual(args[3:], ['-S', 'waydroid'])
                seen.append(config)
                return 0

            make_temp = tempfile.TemporaryDirectory
            with (patch.object(runtime, 'MEDIA', folder), patch.object(runtime, 'SYNC_DB', db),
                  patch.object(runtime.tempfile, 'TemporaryDirectory', side_effect=lambda **_: make_temp(dir=folder)),
                  patch.object(runtime.subprocess, 'run', return_value=response),
                  patch.object(runtime.subprocess, 'call', side_effect=pacman)):
                self.assertEqual(runtime.install_offline(['waydroid']), 0)
                self.assertEqual(len(seen), 1)
                stamp.unlink()
                with self.assertRaises(ValueError):
                    runtime.install_offline(['waydroid'])
                self.assertEqual(len(seen), 1)


if __name__ == '__main__':
    unittest.main()
