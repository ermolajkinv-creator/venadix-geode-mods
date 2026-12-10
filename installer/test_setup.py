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
import branding
import boot_brand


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
            for f in boot_brand.EXTRA_CONFIGS:
                (tree/f.lstrip('/')).write_text('MENU TITLE CachyOS\n')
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
            extra = [(image.CONFIGS[1], 'loop.cfg'), (boot_brand.EXTRA_CONFIGS[0], 'head.cfg'),
                     (boot_brand.SPLASH_PATHS[1], 'logo.png'),
                     ('/winter/root/usr/local/bin/fastfetch', 'fastfetch'),
                     ('/winter/root/usr/local/bin/neofetch', 'neofetch'),
                     ('/winter/root/usr/local/lib/winteros/apply-branding', 'apply'),
                     ('/winter/root/usr/local/bin/winterl', 'launcher'),
                     ('/winter/root/usr/local/bin/winterctrl', 'control'),
                     ('/winter/root/etc/pacman.d/hooks/zz-winteros-brand.hook', 'brand.hook')]
            flags = [value for remote, local in extra for value in ('-extract', remote, w/local)]
            run('xorriso', '-osirrox', 'on', '-indev', 'stdio:'+str(out), *flags)
            self.assertIn('WINTEROS_013', subprocess.check_output(
                ['xorriso','-indev','stdio:'+str(out),'-pvd_info'],stderr=subprocess.DEVNULL,text=True))
            self.assertIn('init=' + image.INIT, (w/'loop.cfg').read_text())
            self.assertIn('WinterOS', (w/'head.cfg').read_text())
            self.assertEqual((w/'logo.png').read_bytes()[:8], b'\x89PNG\r\n\x1a\n')
            self.assertTrue(all((w/f).stat().st_mode & 0o111 for f in ('apply','fastfetch','neofetch','launcher','control')))
            self.assertIn(b'BIOS',report)
            self.assertIn(b'UEFI',report)

    def test_upgrades_previous_init_preserving_kernel_and_arguments(self):
        for prefix in ('  linux /arch/boot/x86_64/vmlinuz-linux-cachyos', 'APPEND'):
            old = prefix + ' quiet init=/winter-boot/init archisobasedir=arch\n'
            self.assertEqual(image.boot_config(old), old.replace(image.PREVIOUS_INIT, image.INIT))
            with self.assertRaises(ValueError):
                image.boot_config(old.replace(image.PREVIOUS_INIT, '/custom/init'))

    def test_existing_install_receives_branding_without_overwriting_other_settings(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            bundle = base / 'release.pyz'
            subprocess.run([sys.executable, Path(__file__).with_name('package.py'), bundle], check=True)
            with zipfile.ZipFile(bundle) as z:
                target = base / 'install'
                branding.deploy(z.read, target, 'root', branding_only=True)
                self.assertTrue((target/'usr/local/bin/fastfetch').stat().st_mode & 0o111)
                self.assertTrue((target/'usr/local/lib/winteros/brand-system').is_file())
                self.assertFalse((target/'etc/winteros-release').exists())
                self.assertFalse((target/'usr/local/bin/apt').exists())
                self.assertFalse((target/'etc/sddm.conf.d/95-winter-live.conf').exists())
                helper = target/'usr/local/bin/fastfetch'
                before = helper.stat().st_mtime_ns
                branding.deploy(z.read, target, 'root', branding_only=True)
                self.assertEqual(helper.stat().st_mtime_ns, before)


if __name__ == '__main__':
    unittest.main()
