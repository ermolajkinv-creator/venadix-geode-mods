"""Regression cases for branding real-world os-release layouts and updates."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


BRAND = Path(__file__).resolve().parents[1] / "root/usr/local/lib/winteros/brand-system"


class IdentityTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name) / "root"
        self.etc = self.root / "etc"
        self.usr = self.root / "usr/lib"
        self.etc.mkdir(parents=True)
        self.usr.mkdir(parents=True)
        (self.etc / "winteros-release").write_text("NAME=WinterOS\nVERSION=0.1.3\nBASE=CachyOS\n")
        self.vendor = self.usr / "os-release"
        self.release = self.etc / "os-release"
        self.vendor.write_text('NAME="Arch Linux"\nID=arch\n')
        self.release.write_text('NAME=CachyOS\nID=cachyos\nBUILD_ID=rolling\n')
        (self.etc / "lsb-release").write_text("LSB_VERSION=2.0\nDISTRIB_ID=cachyos\n")
        (self.etc / "hostname").write_text("CachyOS\n")

    def brand(self, *args):
        return subprocess.run([sys.executable, "-I", str(BRAND), "--root", str(self.root), *args],
                              capture_output=True, check=True, text=True)

    def test_release_lsb_and_package_replacement(self):
        self.brand()
        content = self.release.read_text()
        self.assertIn('PRETTY_NAME="WinterOS 0.1.3"', content)
        self.assertIn("BUILD_ID=rolling\n", content)
        self.assertIn("ID=winteros\n", content)
        self.assertIn("LOGO=winteros\n", content)
        self.assertIn("ID_LIKE=\"cachyos arch\"\n", content)
        self.assertEqual(self.vendor.read_text(), content)
        self.assertIn("DISTRIB_ID=WinterOS\n", (self.etc / "lsb-release").read_text())
        self.assertEqual((self.etc / "hostname").read_text(), "CachyOS\n")
        inodes = [p.stat().st_ino for p in (self.release, self.vendor)]
        self.brand()
        self.assertEqual([p.stat().st_ino for p in (self.release, self.vendor)], inodes)
        self.vendor.write_text("ID=arch\n")
        (self.etc / "lsb-release").write_text("DISTRIB_ID=cachyos\n")
        self.brand()
        self.assertEqual(self.vendor.read_text(), content)
        self.assertIn("DISTRIB_ID=WinterOS\n", (self.etc / "lsb-release").read_text())

    def test_etc_symlinks(self):
        for target in ("../usr/lib/os-release", "/usr/lib/os-release"):
            self.release.unlink()
            self.release.symlink_to(target)
            self.brand()
            self.assertEqual(str(self.release.readlink()), target)
            self.assertIn("ID=winteros\n", self.vendor.read_text())

    def test_reverse_symlink(self):
        self.vendor.unlink()
        self.vendor.symlink_to("/etc/os-release")
        self.brand()
        self.assertTrue(self.vendor.is_symlink())
        self.assertIn("ID=winteros\n", self.release.read_text())

    def test_broken_external_link(self):
        external = self.root.parent / "other-release"
        external.write_text("ID=other\n")
        self.release.unlink()
        self.release.symlink_to(external)
        self.brand()
        self.assertEqual(external.read_text(), "ID=other\n")
        self.assertEqual(self.release.read_text(), self.vendor.read_text())

    def test_live_respects_customizations(self):
        hosts = self.etc / "hosts"
        hosts.write_text("127.0.1.1 CachyOS # CachyOS\n203.0.113.1 cachyos\n")
        motd = self.etc / "motd"
        motd.write_text("This ISO is based on ArchLinux ISO modified to provide Installation Environment for CachyOS\n")
        self.brand("--live")
        self.assertEqual((self.etc / "hostname").read_text(), "winteros\n")
        self.assertIn("WinterOS", motd.read_text())
        self.assertEqual(hosts.read_text(), "127.0.1.1 winteros # CachyOS\n203.0.113.1 cachyos\n")
        (self.etc / "hostname").write_text("my-workstation\n")
        motd.write_text("Hi Vlad!\n")
        self.brand("--live")
        self.assertEqual((self.etc / "hostname").read_text(), "my-workstation\n")
        self.assertEqual(motd.read_text(), "Hi Vlad!\n")

    def test_grub_preserves_commands_permissions_and_other_systems(self):
        defaults = self.etc / "default/grub"
        defaults.parent.mkdir()
        defaults.write_text('GRUB_DISTRIBUTOR="Arch"  # upstream\nGRUB_CMDLINE_LINUX="cachyos"\n')
        grub = self.root / "boot/grub/grub.cfg"
        grub.parent.mkdir(parents=True)
        local = (
            "### BEGIN /etc/grub.d/10_linux ###\n"
            "menuentry 'CachyOS Linux' --class cachyos {\n"
            " linux /boot/vmlinuz-linux-cachyos root=UUID=a1 rw\n}\n"
            "submenu 'Advanced options for Arch Linux' {\n"
            " menuentry 'CachyOS, with Linux linux-cachyos' --class cachyos {\n }\n}\n"
            "### END /etc/grub.d/10_linux ###\n"
        )
        other = "### BEGIN /etc/grub.d/30_os-prober ###\nmenuentry 'CachyOS (other)' {\n}\n### END /etc/grub.d/30_os-prober ###\n"
        grub.write_text(local + other)
        grub.chmod(0o600)
        self.brand()
        self.assertEqual(grub.read_text(), local.replace("'CachyOS Linux'", "'WinterOS'")
                         .replace("for Arch Linux", "for WinterOS").replace("'CachyOS,", "'WinterOS,") + other)
        self.assertEqual(grub.stat().st_mode & 0o777, 0o600)
        self.assertEqual(defaults.read_text(), 'GRUB_DISTRIBUTOR="WinterOS"  # upstream\nGRUB_CMDLINE_LINUX="cachyos"\n')
        defaults.write_text('GRUB_DISTRIBUTOR="Vlad"\n')
        grub.write_text(local + other)
        (self.etc / "fstab").write_text("UUID=abcd /boot ext4 defaults 0 2\n")
        self.brand()
        self.assertEqual(defaults.read_text(), 'GRUB_DISTRIBUTOR="Vlad"\n')
        self.assertEqual(grub.read_text(), local + other)

    def test_bls_requires_both_installation_markers(self):
        machine = "1" * 32
        (self.etc / "machine-id").write_text(machine + "\n")
        (self.etc / "fstab").write_text("UUID=abcd / ext4 defaults 0 1\n")
        entries = self.root / "boot/efi/loader/entries"
        entries.mkdir(parents=True)
        original = "title CachyOS Linux\nlinux /vmlinuz-linux-cachyos\noptions root=UUID=abcd rw\n"
        own = entries / (machine + "-linux.conf")
        own.write_text(original)
        foreign = entries / "other.conf"
        foreign.write_text(original)
        foreign_root = entries / (machine + "-other.conf")
        foreign_root.write_text(original.replace("abcd", "dcba"))
        self.brand()
        self.assertEqual(own.read_text(), original.replace("CachyOS Linux", "WinterOS"))
        self.assertEqual(foreign.read_text(), original)
        self.assertEqual(foreign_root.read_text(), original.replace("abcd", "dcba"))

    def test_our_hook_follows_upstream_branding_hooks(self):
        hooks = BRAND.parents[4] / "etc/pacman.d/hooks"
        hook = hooks / "zz-winteros-brand.hook"
        for upstream in ("cachyos-branding.hook", "os-release.hook", "lsb-release.hook"):
            self.assertGreater(hook.name, upstream)
        self.assertIn("Target = usr/share/libalpm/scripts/cachyos-branding\n", hook.read_text())

    def test_requires_winteros_marker(self):
        (self.etc / "winteros-release").unlink()
        with self.assertRaises(subprocess.CalledProcessError):
            self.brand("--live")
        self.assertIn("ID=cachyos\n", self.release.read_text())


if __name__ == "__main__":
    unittest.main()
