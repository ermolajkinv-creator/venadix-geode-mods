import json
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import r3_update as r
import desktop_update as b
import wintr_boot as boot


class Measures(unittest.TestCase):
    def test_isolate_loader_delay(self):
        row = dict(loader=8_000_000,kernel=600_000,initrd=1_000_000,userspace=3_000_000)
        self.assertEqual(boot.wintr_time(row),4_600_000)
        self.assertIn('0,60 с быстрее',boot.os_comparison([row,dict(row,loader=50,userspace=3_600_000)]))
        self.assertIsNone(boot.wintr_time({}))


class Installer(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.multiple(b,DATA=root/'data',CONFIG=root/'config',BACKUP=root/'desktop-before.json',
            LIB=root/'data/lib',MENU=root/'data/applications',UNITS=root/'config/systemd/user'))
        self.enterContext(patch.object(r,'BACKUP',root/'r3.json'))
        self.enterContext(patch.object(b,'desired',return_value=[]))
        self.ctl = self.enterContext(patch.object(b,'userctl'))
        self.enterContext(patch.object(r,'can_delay',return_value=True))
        self.quick = b.LIB/'wintr_quick.py'
        self.focus = b.MENU/'org.wintr.Focus.desktop'
        self.zeit = b.CONFIG/'autostart/zeitgeist-datahub.desktop'

    def seed(self):
        b.install()
        record = json.loads(b.BACKUP.read_text())
        self.original = b'# earlier version'
        b.write(self.quick,self.original,0o640)
        self.enterContext(patch.object(r,'R2_QUICK',b.sha(self.original)))
        for item in record['files']:
            if item['path']==str(self.quick):
                item['sha'] = r.R2_QUICK
        b.save_record(record)

    def test_upgrade_roundtrip(self):
        self.seed()
        r.install()
        self.assertEqual(self.quick.read_bytes(),(r.HERE/self.quick.name).read_bytes())
        self.assertIn('Hidden=true',self.zeit.read_text())
        self.assertIn('Unit=zeitgeist.service',(b.UNITS/r.ACTIVITY).read_text())
        self.assertTrue(self.focus.exists())
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate',str(self.focus),str(b.MENU/'wintr-boot.desktop')],check=True)
        with self.assertRaises(ValueError):
            r.install()
        r.remove()
        self.assertFalse(self.zeit.exists())
        self.assertEqual(self.quick.read_bytes(),self.original)
        self.assertEqual(stat.S_IMODE(self.quick.stat().st_mode),0o640)
        self.assertFalse(self.focus.exists())
        self.assertTrue(b.BACKUP.exists())

    def test_new_account_preserve_custom_file(self):
        with patch.object(r,'can_delay',return_value=False):
            r.install()
        self.assertTrue(b.BACKUP.exists())
        self.assertFalse(self.zeit.exists())
        self.focus.write_bytes(b'local edit')
        r.remove()
        self.assertEqual(self.focus.read_bytes(),b'local edit')
        b.remove()
        self.assertFalse(self.quick.exists())

    def test_restore_after_failed_timer(self):
        self.seed()
        def fail(*args,**kwargs):
            if args[0]=='enable':
                raise RuntimeError('failed')
        self.ctl.side_effect = fail
        with self.assertRaises(RuntimeError):
            r.install()
        self.assertFalse(self.focus.exists())
        self.assertFalse(r.BACKUP.exists())
        self.assertEqual(self.quick.read_bytes(),self.original)

    def test_no_overwrites(self):
        self.seed()
        self.quick.write_text('user edit')
        with self.assertRaises(ValueError):
            r.install()
        self.assertEqual(self.quick.read_text(),'user edit')
        self.quick.write_bytes(self.original)
        b.write(self.focus,b'custom')
        with self.assertRaises(FileExistsError):
            r.install()
        self.assertEqual(self.focus.read_bytes(),b'custom')
