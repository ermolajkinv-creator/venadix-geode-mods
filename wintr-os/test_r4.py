"""Install tests exercise a disposable account tree, never the active desktop."""
import json
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import desktop_update as base
import r4_update as r


ENTRY = """[Desktop Entry]
Type=Application
Name=LSA · Android apps
Exec=/usr/local/bin/lsa --gui -- %f
Keywords=Waydroid;Android;APK;LSA;
MimeType=application/vnd.android.package-archive;
Actions=Home;Stop;

[Desktop Action Home]
Name=Android home
Exec=/usr/local/bin/lsa --gui --home

[Desktop Action Stop]
Name=Stop Android session
Exec=/usr/local/bin/lsa --gui --stop
"""


class Install(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.multiple(base,DATA=root/'data',LIB=root/'data/Wintr OS',
                                         MENU=root/'data/applications',BACKUP=root/'desktop-before.json'))
        self.old = b'# Original launcher\n'
        self.new = b'import json,sys\nprint(json.dumps(sys.argv[1:]))\n'
        self.enterContext(patch.multiple(r,HERE=root/'source',BACKUP=root/'r4.json',
                                         WRAPPER=root/'bin/lsa',R2_APPS=base.sha(self.old)))
        which = shutil.which
        self.enterContext(patch.object(shutil,'which',
            side_effect=lambda name: '/usr/bin/nautilus' if name=='nautilus' else which(name)))
        for f in r.SCRIPTS:
            base.write(r.HERE/f,b'# Test module\n')
        base.write(r.HERE/'wintr_apps.py',self.new)
        self.apps = base.LIB/'wintr_apps.py'
        self.launcher = base.MENU/'lsa.desktop'
        self.images = base.MENU/r.IMAGES_DESKTOP
        self.script = base.DATA/'nautilus/scripts'/r.NAUTILUS
        self.menu = base.apps_entry(ENTRY,base.LIB,'lsa')
        self.seed(self.old,self.menu)

    def seed(self,apps,entry):
        base.write(self.apps,apps,0o640)
        base.write(self.launcher,entry.encode(),0o644)
        base.save_record(dict(files=[dict(path=str(p),sha=base.sha(p.read_bytes()))
                                    for p in (self.apps,self.launcher)]))

    def test_roundtrip(self):
        r.install()
        self.assertIn('Actions=Home;Stop;Images;',self.launcher.read_text())
        self.assertEqual(self.launcher.read_text().count('[Desktop Action Images]'),1)
        self.assertIn('MimeType=application/vnd.android.package-archive;',self.launcher.read_text())
        self.assertNotIn('MimeType',self.images.read_text())
        self.assertIn('lsa --images %f',self.images.read_text())
        self.assertIn('GSI;IMG;',self.images.read_text())
        self.assertEqual(self.apps.read_bytes(),self.new)
        self.assertTrue(all((base.LIB/name).is_file() for name in r.SCRIPTS))
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate',str(self.launcher),str(self.images)],check=True)
        args = ['a b.img','$(false).gsi','-image.img']
        for target,flags in ((self.script,['--images']),(r.WRAPPER,[])):
            res = subprocess.check_output([target,*args],text=True)
            self.assertEqual(json.loads(res),['lsa',*flags,*args])
        with self.assertRaises(ValueError):
            r.install()
        r.remove()
        self.assertEqual(self.apps.read_bytes(),self.old)
        self.assertEqual(stat.S_IMODE(self.apps.stat().st_mode),0o640)
        self.assertEqual(self.launcher.read_text(),self.menu)
        for path in (self.images,self.script,r.WRAPPER,r.BACKUP,base.LIB/'lsa_gsi.py'):
            self.assertFalse(path.exists())

    def test_new_install_from_archive_and_iso(self):
        for entry in (ENTRY, r.lsa_entry(base.apps_entry(ENTRY,'/usr/local/lib/wintr-desktop','lsa'),
                                          '/usr/local/lib/wintr-desktop')):
            self.seed(self.new,base.apps_entry(entry,base.LIB,'lsa'))
            base.BACKUP.unlink()
            with patch('r3_update.install',side_effect=lambda:self.seed(self.new,base.apps_entry(entry,base.LIB,'lsa'))) as init:
                r.install()
                init.assert_called_once()
            self.assertIn(' --images',self.launcher.read_text())
            self.assertNotIn('/usr/local/lib/',self.launcher.read_text())
            self.assertEqual(self.launcher.read_text().count('[Desktop Action Images]'),1)
            r.remove()
            self.assertEqual(self.apps.read_bytes(),self.new)

    def test_collision_and_modified_files(self):
        base.write(self.images,b'custom')
        with self.assertRaises(FileExistsError):
            r.install()
        self.assertEqual(self.images.read_bytes(),b'custom')
        self.images.unlink()
        self.apps.write_bytes(b'local changes')
        with self.assertRaises(ValueError):
            r.install()
        self.assertEqual(self.apps.read_bytes(),b'local changes')
        self.seed(b'unrecognized apps',self.menu)
        with self.assertRaises(ValueError):
            r.install()
        self.assertFalse(r.BACKUP.exists())

    def test_keep_wrapper_and_manual_edits(self):
        base.write(r.WRAPPER,b'original')
        r.install()
        self.assertEqual(r.WRAPPER.read_bytes(),b'original')
        manual = self.images.read_bytes()+b'# manual edit\n'
        self.images.write_bytes(manual)
        r.remove()
        self.assertEqual(r.WRAPPER.read_bytes(),b'original')
        self.assertEqual(self.images.read_bytes(),manual)

    def test_symlink_and_invalid_path(self):
        self.images.symlink_to(self.images.parent/'missing')
        with self.assertRaises(FileExistsError):
            r.install()
        self.assertTrue(self.images.is_symlink())
        for lib in ('~/relative/path','/unsafe/"path','/unsafe/%f','/unsafe/$PATH'):
            with self.assertRaises(ValueError):
                r.images_entry(lib)

    def test_refresh_failure(self):
        with patch.object(r,'refresh',side_effect=RuntimeError('test')):
            with self.assertRaises(RuntimeError):
                r.install()
        self.assertEqual(self.apps.read_bytes(),self.old)
        self.assertEqual(self.launcher.read_text(),self.menu)
        self.assertFalse(self.images.exists())
        self.assertFalse(r.BACKUP.exists())
        self.assertFalse(r.WRAPPER.exists())


if __name__ == '__main__':
    unittest.main()
