"""Install and roll back Wintr Mouse in an isolated account."""
import json
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import r6_update as r


class MouseInstaller(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.root = root
        self.original = b'# Original launcher\n'
        self.enterContext(patch.multiple(r,HERE=root/'source',LIB=root/'data/Wintr OS',
            MENU=root/'data/applications',WRAPPER=root/'bin/wintr-mouse',
            BACKUP=root/'state/r6-before.json',KNOWN={r.sha(self.original)}))
        r.HERE.mkdir()
        for name in (*r.SCRIPTS,r.QUICK):
            (r.HERE/name).write_text('# Desktop r6\n')
        (r.HERE/'wintr_mouse.py').write_text('import sys\nprint(sys.flags.isolated,*sys.argv[1:])\n')
        self.quick = r.LIB/r.QUICK
        self.menu = r.MENU/'wintr-mouse.desktop'

    def seed(self,data,manifest='desktop-before.json'):
        self.quick.parent.mkdir(parents=True,exist_ok=True)
        self.quick.write_bytes(data)
        self.quick.chmod(0o640)
        r.BACKUP.parent.mkdir(exist_ok=True)
        record = dict(files=[dict(path=str(self.quick),sha=r.sha(data))])
        r.BACKUP.with_name(manifest).write_text(json.dumps(record))

    def test_clean_account(self):
        r.install()
        self.assertFalse(self.quick.exists())
        self.assertEqual(self.menu.read_text(),r.entry(r.LIB))
        self.assertIn('Actions=Work;Game;',self.menu.read_text())
        for preset in ('work','game'):
            self.assertIn(' --profile '+preset,self.menu.read_text())
            output = subprocess.check_output([r.WRAPPER,'--profile',preset],text=True,timeout=5)
            self.assertEqual(output.strip(),'1 --profile '+preset)
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate',self.menu],check=True)
        self.assertEqual(stat.S_IMODE(r.BACKUP.stat().st_mode),0o600)
        with self.assertRaises(ValueError):
            r.install()
        r.remove()
        self.assertFalse(any(path.exists() for path in r.targets()))
        self.assertFalse(r.BACKUP.exists())

    def test_upgrade_roundtrip(self):
        self.seed(b'# r2\n')
        self.seed(self.original,'r3-before.json')
        prior = {p:p.read_bytes() for p in r.BACKUP.parent.iterdir()}
        r.install()
        self.assertEqual(self.quick.read_bytes(),(r.HERE/r.QUICK).read_bytes())
        r.remove()
        self.assertEqual(self.quick.read_bytes(),self.original)
        self.assertEqual(stat.S_IMODE(self.quick.stat().st_mode),0o640)
        self.assertEqual({p:p.read_bytes() for p in r.BACKUP.parent.iterdir()},prior)

    def test_already_current(self):
        current = (r.HERE/r.QUICK).read_bytes()
        self.seed(current)
        r.install()
        r.remove()
        self.assertEqual(self.quick.read_bytes(),current)

    def test_no_unknown_launcher(self):
        self.seed(self.original)
        self.quick.write_bytes(b'local edits')
        with self.assertRaises(ValueError):
            r.install()
        self.seed(b'local edits')
        with self.assertRaises(ValueError):
            r.install()
        self.assertFalse(r.BACKUP.exists())
        self.assertEqual(self.quick.read_bytes(),b'local edits')

    def test_collision_and_links(self):
        r.WRAPPER.parent.mkdir()
        r.WRAPPER.symlink_to(self.root/'not-created')
        with self.assertRaises(FileExistsError):
            r.install()
        self.assertTrue(r.WRAPPER.is_symlink())
        r.WRAPPER.unlink()
        self.menu.parent.mkdir(parents=True)
        self.menu.write_bytes(b'private')
        with self.assertRaises(FileExistsError):
            r.install()
        self.assertEqual(self.menu.read_bytes(),b'private')
        self.assertFalse(r.BACKUP.exists())

    def test_failure_after_writes(self):
        self.seed(self.original)
        with patch.object(r,'refresh',side_effect=RuntimeError('test')):
            with self.assertRaises(RuntimeError):
                r.install()
        self.assertFalse(any(path.exists() for path in r.targets()))
        self.assertEqual(self.quick.read_bytes(),self.original)
        self.assertFalse(r.BACKUP.exists())

    def test_edited_after_install(self):
        self.seed(self.original)
        r.install()
        self.menu.write_text('local')
        with self.assertRaises(ValueError):
            r.remove()
        self.assertEqual(self.menu.read_text(),'local')
        self.assertTrue(r.BACKUP.exists())
        self.assertTrue(all(path.exists() for path in r.targets()))
        self.menu.write_text(r.entry(r.LIB))
        r.remove()
        self.assertEqual(self.quick.read_bytes(),self.original)

    def test_reject_foreign_restore_path(self):
        r.install()
        other = self.root/'private'
        record = json.loads(r.BACKUP.read_bytes())
        item = record['files'][0]
        other.write_bytes(Path(item['path']).read_bytes())
        item['path'] = str(other)
        r.BACKUP.write_text(json.dumps(record))
        with self.assertRaises(ValueError):
            r.remove()
        self.assertTrue(other.is_file())
        self.assertTrue(all(path.exists() for path in r.targets()))


if __name__ == '__main__':
    unittest.main()
