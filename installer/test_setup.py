import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import subprocess
import sys
import zipfile
import transaction
import image


class InstallSwitch(unittest.TestCase):
    def make_tree(self, root):
        area = root / transaction.AREA
        (area/'previous').mkdir(parents=True)
        (area/'new').mkdir()
        (root/'home').mkdir()
        (root/'home/old notes').write_text('vlad')
        (root/'bin').symlink_to('usr/bin')
        (root/'oldonly').touch()
        (area/'new/home').mkdir()
        (area/'new/home/new user').touch()
        (area/'new/boot').mkdir()
        (area/'new/bin').symlink_to('usr/bin')

    def test_complete(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            self.make_tree(root)
            transaction.activate(root)
            self.assertTrue((root/'home/new user').exists())
            self.assertEqual((root/transaction.AREA/'previous/home/old notes').read_text(),'vlad')
            self.assertTrue((root/'bin').is_symlink())

    def test_power_loss_after_each_rename(self):
        class PowerLost(BaseException):
            pass
        for stop in range(1,7):
            with self.subTest(stop=stop), tempfile.TemporaryDirectory() as d:
                root=Path(d)
                self.make_tree(root)
                move=transaction.move
                count=0
                def interrupt(a,b):
                    nonlocal count
                    move(a,b)
                    count+=1
                    if count==stop:
                        raise PowerLost
                with patch.object(transaction,'move',interrupt), self.assertRaises(PowerLost):
                    transaction.activate(root)
                transaction.rollback(root)
                self.assertEqual((root/'home/old notes').read_text(),'vlad')
                self.assertTrue((root/'bin').is_symlink())
                self.assertFalse((root/'boot').exists())
                self.assertTrue((root/transaction.AREA/'new/boot').is_dir())


class USBEdition(unittest.TestCase):
    def test_real_tools_on_hybrid_fixture(self):
        def run(*cmd):
            subprocess.run([str(x) for x in cmd],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
        with tempfile.TemporaryDirectory() as d:
            w=Path(d);tree=w/'iso';base=w/'base';base.mkdir();(base/'marker').write_text('original')
            for n in ('arch/x86_64','boot/grub','boot/syslinux','winter'):
                (tree/n).mkdir(parents=True)
            sf=tree/image.SFS.lstrip('/')
            run('mksquashfs',base,sf,'-noappend','-processors','1','-no-progress')
            sf.with_suffix('.sha512').write_text(image.digest(sf,'sha512')+'  airootfs.sfs\n')
            for f in image.CONFIGS:
                (tree/f.lstrip('/')).write_text(('APPEND ' if 'syslinux' in f else ' linux /vmlinuz ')+'archisobasedir=arch copytoram=n\n')
            for fn in ('bios.bin','uefi.img'):
                (tree/'boot'/fn).write_bytes(bytes(4096))
            orig=w/'source.iso';out=w/'result.iso'
            run('xorriso','-as','mkisofs','-R','-V','WINTERTEST','-b','boot/bios.bin',
                '-no-emul-boot','-boot-load-size','4','-eltorito-alt-boot','-e','boot/uefi.img',
                '-no-emul-boot','-o',orig,tree)
            bundle=w/'WinterOS-Setup.pyz'
            run(sys.executable, Path(__file__).with_name('package.py'), bundle)
            with zipfile.ZipFile(bundle) as z, patch.object(image,'STOCK',image.digest(orig)), \
                 patch.object(image.shutil,'disk_usage',return_value=type('Space',(),dict(free=20*10**9))()):
                image.make_iso(orig,out,z.read,bundle)
            out_sfs=w/'built.sfs';out_sum=w/'built.sha512';conf=w/'session'
            run('xorriso','-osirrox','on','-indev','stdio:'+str(out),'-extract',image.SFS,out_sfs,
                '-extract',image.SFS[:-3]+'sha512',out_sum,'-extract',
                '/winter/live/etc/sddm.conf.d/95-winter-live.conf',conf)
            self.assertEqual(out_sum.read_text().split()[0],image.digest(out_sfs,'sha512'))
            self.assertIn('Session=gnome.desktop',conf.read_text())
            self.assertEqual(subprocess.check_output(['unsquashfs','-cat',out_sfs,'marker']),b'original')
            report=subprocess.check_output(['xorriso','-indev','stdio:'+str(out),'-report_el_torito','plain'],stderr=subprocess.DEVNULL)
            self.assertIn(b'BIOS',report)
            self.assertIn(b'UEFI',report)


if __name__ == '__main__':
    unittest.main()
