"""Regression cases for paths routed through WinterL by desktop file managers."""
import importlib.util
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import MagicMock, patch


ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('winterl_launcher', ROOT/'root/usr/local/lib/winteros/launcher.py')
launcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(launcher)


class WinterLTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        available = patch.object(launcher.shutil, 'which', side_effect=lambda name: '/usr/bin/' + name)
        available.start()
        self.addCleanup(available.stop)
        runtime = patch.object(launcher.subprocess, 'run', return_value=MagicMock(returncode=0))
        self.runtime = runtime.start()
        self.addCleanup(runtime.stop)

    def test_file_manager_and_special_characters(self):
        for suffix, prefix in [('ExE', ['winter-exe']), ('ApK', ['winter-android', 'open'])]:
            path = self.directory / f'-Тест $HOME; & "100%".{suffix}'
            path.touch()
            self.assertEqual(launcher.file_command(path), [*prefix, str(path)])

    def test_explicit_alternatives(self):
        app = self.directory / 'tool.exe'
        app.touch()
        self.assertEqual(launcher.file_command(app, 1), ['winterc', str(app)])
        self.assertEqual(launcher.file_command(app, 2), ['winter-pin-exe', str(app)])
        apk = self.directory / 'Tool.apk'
        apk.touch()
        self.assertEqual(launcher.file_command(apk, 1), ['winter-android', 'phone', str(apk)])

    def test_symlink_and_relative_files(self):
        target = self.directory / 'data'
        target.touch()
        alias = self.directory / 'application.exe'
        alias.symlink_to(target)
        command, filename = launcher.file_command(os.path.relpath(alias))
        self.assertEqual(command, 'winter-exe')
        self.assertEqual(Path(filename).name, alias.name)
        self.assertTrue(Path(filename).samefile(target))

    def test_recheck_file_if_removed_after_selecting(self):
        apk = self.directory / 'old.apk'
        apk.touch()
        launcher.select_file(apk)
        apk.unlink()
        with self.assertRaises(ValueError):
            launcher.file_command(apk)

    def test_bad_types_and_required_runtime(self):
        text = self.directory/'notes.txt'
        text.touch()
        for path in (text, self.directory):
            with self.assertRaises(ValueError):
                launcher.file_command(path)
        app = self.directory / 'a.exe'
        app.touch()
        self.runtime.return_value.returncode = 1
        with self.assertRaises(launcher.MissingEngine) as result:
            launcher.file_command(app)
        self.assertEqual(result.exception.engine, 'wine')
        self.runtime.assert_called_with(['winter-runtime', '--check', 'wine'])
        self.assertEqual(launcher.file_command(app, 2), ['winter-pin-exe', str(app)])


if __name__ == '__main__':
    unittest.main()
