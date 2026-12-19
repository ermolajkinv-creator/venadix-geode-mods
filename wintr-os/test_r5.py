"""Reversible launcher and checksum upgrades in a disposable Wintr account."""
import json
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import desktop_update as base
import r3_update as r3
import r4_update as r4
import r5_update as r5
import wintr_files


class Installer(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        root = self.root
        self.enterContext(patch.multiple(base,DATA=root/'data',LIB=root/'data/Wintr OS',
                                         MENU=root/'data/applications',BACKUP=root/'desktop-before.json',
                                         CONFIG=root/'config',UNITS=root/'config/systemd/user'))
        self.enterContext(patch.object(r3,'BACKUP',root/'r3.json'))
        self.enterContext(patch.multiple(r4,HERE=root/'source',BACKUP=root/'r4.json',WRAPPER=root/'bin/lsa'))
        self.old = {name: ('# r4 '+name).encode() for name in r5.R4}
        self.files = base.LIB/'wintr_files.py'
        self.old_files = b'# Original r2 file checker\n'
        self.enterContext(patch.multiple(r5,HERE=root/'source',BACKUP=root/'r5.json',
                                         R2_FILES=base.sha(self.old_files),
                                         R4={name:base.sha(data) for name,data in self.old.items()}))
        for name in (*r5.SCRIPTS,*r4.SCRIPTS,'wintr_apps.py','wintr_files.py'):
            base.write(r5.HERE/name,('# r5 '+name).encode())
        self.entry = base.MENU/r4.IMAGES_DESKTOP
        self.vm = base.LIB/'lsa_vm.py'
        self.apps = base.LIB/'wintr_apps.py'
        self.arm = base.LIB/'lsa_arm.py'
        for name,data in self.old.items():
            base.write(base.LIB/name,data,0o640)
        base.write(self.entry,r4.images_entry(base.LIB).encode(),0o644)
        self.seed(r4.BACKUP,[self.entry,*(base.LIB/n for n in self.old)])
        base.write(self.files,self.old_files,0o640)
        self.seed(base.BACKUP,[self.files])

    def seed(self,path,files):
        record = dict(files=[dict(path=str(p),sha=base.sha(p.read_bytes())) for p in files])
        base.write(path,json.dumps(record).encode())

    def test_roundtrip(self):
        prior = r4.BACKUP.read_bytes()
        r5.install()
        self.assertEqual(self.files.read_bytes(),(r5.HERE/self.files.name).read_bytes())
        for name in (*r5.SCRIPTS,*r5.R4):
            self.assertEqual((base.LIB/name).read_bytes(),(r5.HERE/name).read_bytes())
        self.assertEqual(self.entry.read_text(),r5.images_entry(base.LIB))
        self.assertIn('ARM64;AArch64;',self.entry.read_text())
        self.assertNotIn('MimeType=',self.entry.read_text())
        self.assertEqual(stat.S_IMODE(r5.BACKUP.stat().st_mode),0o600)
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate',str(self.entry)],check=True)
        with self.assertRaises(ValueError):
            r5.install()
        r5.remove()
        self.assertFalse(r5.BACKUP.exists())
        self.assertEqual(self.files.read_bytes(),self.old_files)
        self.assertEqual(stat.S_IMODE(self.files.stat().st_mode),0o640)
        self.assertEqual(r4.BACKUP.read_bytes(),prior)
        self.assertEqual(self.entry.read_text(),r4.images_entry(base.LIB))
        for name,data in self.old.items():
            self.assertEqual((base.LIB/name).read_bytes(),data)
            self.assertEqual(stat.S_IMODE((base.LIB/name).stat().st_mode),0o640)
        for name in r5.SCRIPTS:
            self.assertFalse((base.LIB/name).exists())

    def test_launcher_owned_by_base(self):
        self.seed(r4.BACKUP,[self.entry,*(base.LIB/n for n in self.old if n!=self.apps.name)])
        self.seed(base.BACKUP,[self.apps,self.files])
        r5.install()
        r5.remove()
        self.assertEqual(self.apps.read_bytes(),self.old[self.apps.name])

    def test_clean_account_installs_and_removes_new_layers(self):
        for p in (self.entry,r4.BACKUP,base.BACKUP,self.files,*(base.LIB/n for n in self.old)):
            p.unlink()
        def seed_base():
            base.write(self.apps,(r5.HERE/self.apps.name).read_bytes())
            base.write(self.files,(r5.HERE/self.files.name).read_bytes())
            text = ('[Desktop Entry]\nType=Application\nName=Android\nExec='+r4.command(base.LIB)+
                    ' --gui -- %f\nKeywords=Waydroid;Android;APK;LSA;\nActions=Home;Stop;\n')
            main = base.MENU/'lsa.desktop'
            base.write(main,text.encode())
            self.seed(base.BACKUP,[main,self.apps,self.files])
        with patch.object(r3,'install',side_effect=seed_base) as seed, \
             patch.object(r3,'remove') as undo_r3,patch.object(base,'remove') as undo_base:
            r5.install()
            seed.assert_called_once()
            self.assertTrue(self.arm.exists())
            self.assertTrue(r4.BACKUP.exists())
            self.assertTrue(self.vm.exists())
            r5.remove()
            undo_r3.assert_called_once()
            undo_base.assert_called_once()
            self.assertFalse(self.arm.exists())
            self.assertFalse(self.vm.exists())
            self.assertFalse(r4.BACKUP.exists())

    def test_collision_and_symlink(self):
        self.arm.symlink_to(self.arm.parent/'missing')
        with self.assertRaises(FileExistsError):
            r5.install()
        self.assertTrue(self.arm.is_symlink())
        self.arm.unlink()
        self.vm.write_bytes(b'local edits')
        with self.assertRaises(ValueError):
            r5.install()
        self.assertEqual(self.vm.read_bytes(),b'local edits')
        self.seed(r4.BACKUP,[self.entry,*(base.LIB/n for n in self.old)])
        with self.assertRaises(ValueError):
            r5.install()
        self.assertFalse(r5.BACKUP.exists())

    def test_file_checker_must_match_base_and_known_r2(self):
        self.files.write_bytes(b'local edits')
        with self.assertRaises(ValueError):
            r5.install()
        self.seed(base.BACKUP,[self.files])
        with self.assertRaises(ValueError):
            r5.install()
        self.assertEqual(self.files.read_bytes(),b'local edits')
        self.assertFalse((base.LIB/'wintr_verify.py').exists())

    def test_preserve_edit_and_allow_retry(self):
        r5.install()
        self.vm.write_bytes(b'new edits')
        with self.assertRaises(ValueError):
            r5.remove()
        self.assertEqual(self.vm.read_bytes(),b'new edits')
        self.assertTrue(r5.BACKUP.exists())
        self.assertTrue(self.arm.exists())
        self.vm.write_bytes((r5.HERE/self.vm.name).read_bytes())
        r5.remove()
        self.assertEqual(self.vm.read_bytes(),self.old[self.vm.name])

    def test_failure_after_writes(self):
        with patch.object(r4,'refresh',side_effect=RuntimeError('test')):
            with self.assertRaises(RuntimeError):
                r5.install()
        self.assertEqual(self.vm.read_bytes(),self.old[self.vm.name])
        self.assertEqual(self.entry.read_text(),r4.images_entry(base.LIB))
        self.assertFalse(self.arm.exists())
        self.assertFalse(r5.BACKUP.exists())

    def test_backup_cannot_restore_an_unrelated_path(self):
        r5.install()
        saved = json.loads(r5.BACKUP.read_text())
        unrelated = self.root/'untouched'
        unrelated.write_bytes(self.arm.read_bytes())
        saved['files'][0]['path'] = str(unrelated)
        r5.BACKUP.write_text(json.dumps(saved))
        with self.assertRaises(ValueError):
            r5.remove()
        self.assertTrue(unrelated.exists())
        self.assertTrue(self.arm.exists())


class FileDispatch(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.launcher = self.root/'bin/wintr_files.py'
        self.launcher.parent.mkdir()
        shutil.copyfile(wintr_files.__file__,self.launcher)
        self.verifier = self.launcher.with_name('wintr_verify.py')
        self.unsafe = self.root/'wintr_verify.py'
        self.unsafe.write_text("raise AssertionError('Do not import from the selected directory')\n")

    def test_isolated_single_file(self):
        self.verifier.write_text("from pathlib import Path\ndef main(path):\n"
                                 "    assert isinstance(path,Path)\n    print(path)\n")
        selected = self.root/'my file.iso'
        selected.write_text('Test')
        out = subprocess.check_output(['/usr/bin/python3','-IB',self.launcher,selected],
                                      text=True,cwd=self.root,timeout=10)
        self.assertEqual(out.strip(),str(selected))

    def test_legacy_dispatch_without_module_and_for_multiple_files(self):
        with patch.object(wintr_files,'__file__',str(self.launcher)),patch.object(wintr_files,'main') as legacy:
            with patch.object(sys,'argv',[str(self.launcher),'item.iso']):
                wintr_files.dispatch()
                self.verifier.symlink_to(self.unsafe)
                wintr_files.dispatch()
            self.verifier.unlink()
            shutil.copyfile(self.unsafe,self.verifier)
            with patch.object(sys,'argv',[str(self.launcher),'a','b']):
                wintr_files.dispatch()
            self.assertEqual(legacy.call_count,3)


if __name__ == '__main__':
    unittest.main()
