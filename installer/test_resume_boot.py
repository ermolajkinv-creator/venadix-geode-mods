"""Build the real EFI image while reproducing arch-chroot's private /tmp."""
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import unittest


PROVISION = Path(__file__).with_name('provision.sh').resolve()
TOOLS = ('bash', 'bwrap', 'grub-mkstandalone', 'grub-file')


@unittest.skipUnless(all(shutil.which(tool) for tool in TOOLS), 'requires bubblewrap and EFI GRUB tools')
class InstalledLoader(unittest.TestCase):
    def test_installed_config_survives_private_tmp(self):
        probe = subprocess.run(['bwrap', '--ro-bind', '/', '/', '--tmpfs', '/tmp', '--', 'true'],
                               capture_output=True, text=True)
        if probe.returncode:
            if os.geteuid() == 0:
                self.fail(probe.stderr)
            self.skipTest('bubblewrap namespace unavailable in this session')

        with tempfile.TemporaryDirectory() as work:
            scratch = Path(work)
            target = scratch / 'target'
            stage = scratch / 'stage'
            for folder in (target / 'boot', target / 'tmp', target / 'var/tmp', stage):
                folder.mkdir(parents=True)
            (target / 'boot/intel-ucode.img').write_bytes(b'microcode fixture')
            rootuuid = 'd9275b64-fb47-4310-aae7-b27d0b851dd9'
            subprocess.run(['bash', '-c', '''
                source "$1"
                target=$2
                stage=$3
                rootuuid=$4
                arch-chroot() {
                    local tree=$1
                    shift
                    bwrap --ro-bind / / --dev /dev --bind "$tree/var/tmp" /var/tmp \
                        --tmpfs /tmp -- "$@"
                }
                build_loader
            ''', 'test-boot', PROVISION, target, stage, rootuuid], check=True)

            image = stage / 'loader.efi'
            subprocess.run(['grub-file', '--is-x86_64-efi', image], check=True)
            data = image.read_bytes()
            # A standalone GRUB image carries boot/grub/grub.cfg as a tar member.
            config = (f'search --no-floppy --fs-uuid --set=root {rootuuid}\n'
                      f'linux /boot/vmlinuz-linux-cachyos root=UUID={rootuuid} rw\n'
                      'initrd /boot/intel-ucode.img /boot/initramfs-linux-cachyos.img\n'
                      'boot\n').encode()
            start = data.index(config)
            member = tarfile.TarInfo.frombuf(data[start - 512:start], 'utf-8', 'strict')
            self.assertEqual(member.name, 'boot/grub/grub.cfg')
            self.assertEqual(member.size, len(config))
            self.assertEqual(list((target / 'var/tmp').iterdir()), [])


if __name__ == '__main__':
    unittest.main()
