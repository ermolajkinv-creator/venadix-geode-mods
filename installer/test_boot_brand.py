"""Checks for boot loader presentation and boot options on the supported image."""
import pathlib
import shutil
import struct
import subprocess
import unittest

from boot_brand import brand_menu


class BootBrandTests(unittest.TestCase):
    def test_native_and_loopback(self):
        for config, options in [
            ('grub.cfg', 'archisosearchuuid=2026-11-22-10-41-31-00'),
            ('loopback.cfg', 'img_dev=UUID=${archiso_img_dev_uuid} img_loop="${iso_path}"'),
        ]:
            with self.subTest(config=config):
                path = '/boot/grub/' + config
                entry = '''menuentry "CachyOS Legacy Hardware" --id 'cachyos-fallback' {'''
                command = f'    linux /arch/boot/x86_64/vmlinuz-linux-cachyos-lts archisobasedir=arch {options} nomodeset'
                initrd = '    initrd /arch/boot/x86_64/initramfs-linux-cachyos-lts.img'
                header = 'menuentry "WinterOS 0.1.3 / CachyOS $CACHYOS_VERSION Live ISO $bios_or_uefi" {'
                text = f'default=cachyos\n{header}\ninsmod ext2\n}}\n{entry}\n{command}\n{initrd}\n}}\n'
                result = brand_menu(path, text)
                self.assertIn('menuentry "WinterOS 0.1.3 Live ISO $bios_or_uefi"', result)
                self.assertIn('menuentry "WinterOS Legacy Hardware" --id \'cachyos-fallback\'', result)
                self.assertIn(f'\n{command}\n{initrd}\n', result)
                self.assertIn('default=cachyos\n', result)
                self.assertIn('background_image --mode stretch /boot/grub/splash.png', result)
                self.assertNotIn('&&', result)
                if shutil.which('grub-script-check'):
                    subprocess.run(['grub-script-check'], input=result, text=True, check=True)
                self.assertEqual(brand_menu(path, result), result)

    def test_syslinux_labels_and_multiline_help_only(self):
        text = '''MENU TITLE CachyOS
MENU BACKGROUND splash.png
LABEL cachyos
TEXT HELP
Boot the CachyOS live medium using HTTP.
It allows you to install CachyOS or perform system maintenance.
ENDTEXT
MENU LABEL CachyOS install medium (x86_64, HTTP)
LINUX ::/arch/boot/x86_64/vmlinuz-linux-cachyos-lts
INITRD ::/arch/boot/x86_64/initramfs-linux-cachyos-lts.img
APPEND archisobasedir=arch archiso_http_srv=http://${pxeserver}/ cms_verify=y
'''
        result = brand_menu('/boot/syslinux/archiso_pxe-linux.cfg', text)
        self.assertEqual(result, text.replace('CachyOS', 'WinterOS'))
        self.assertEqual(brand_menu('/boot/syslinux/archiso_pxe-linux.cfg', result), result)

    def test_local_syslinux_default_selects_existing_entry_only_on_local_boot(self):
        menu = 'INCLUDE archiso_head.cfg\nDEFAULT arch64\nTIMEOUT 150\nINCLUDE archiso_sys-linux.cfg\n'
        local = brand_menu('/boot/syslinux/archiso_sys.cfg', menu)
        self.assertEqual(local, menu.replace('DEFAULT arch64', 'DEFAULT cos64'))
        self.assertEqual(brand_menu('/boot/syslinux/archiso_sys.cfg', local), local)
        self.assertEqual(brand_menu('/boot/syslinux/archiso_pxe.cfg', menu), menu)

    def test_splash_is_native_vesamenu_size_and_simple_rgb(self):
        png = (pathlib.Path(__file__).parent / 'boot' / 'splash.png').read_bytes()
        self.assertEqual(png[:8], b'\x89PNG\r\n\x1a\n')
        self.assertEqual(struct.unpack_from('>2I5B', png, 16), (640, 480, 8, 2, 0, 0, 0))


if __name__ == '__main__':
    unittest.main()
