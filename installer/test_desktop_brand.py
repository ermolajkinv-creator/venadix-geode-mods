"""Regression cases for migrating CachyOS desktop defaults in existing home directories."""
from pathlib import Path
import runpy
import tempfile
import unittest


BRANDING = runpy.run_path(str(Path(__file__).resolve().parents[1] / "root/usr/local/lib/winteros/brand-desktop"))


class DesktopBrandTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)

    def test_existing_profile_and_disabled_autostart(self):
        config = self.root / ".config"
        autostart = config / "autostart/cachyos-hello.desktop"
        autostart.parent.mkdir(parents=True)
        autostart.write_text("[Desktop Entry]\nExec=/usr/bin/cachyos-hello\nName=CachyOS Hello\nHidden=true\n")
        panel = config / "plasma-org.kde.plasma.desktop-appletsrc"
        panel.write_text("icon=org.cachyos.hello\nImage=/usr/share/wallpapers/cachyos-wallpapers/north.png\n"
                         "PreviewImage=file:///home/me/custom.jpg\n")
        BRANDING["migrate_profile"](config)
        self.assertIn("Hidden=true\n", autostart.read_text())
        self.assertIn("Exec=/usr/local/bin/winter-welcome\n", autostart.read_text())
        self.assertEqual(panel.read_text(), "icon=winteros\nImage=/usr/local/share/winteros/ridge.jpg\n"
                                          "PreviewImage=file:///home/me/custom.jpg\n")

        inode = panel.stat().st_ino
        BRANDING["migrate_profile"](config)
        self.assertEqual(inode, panel.stat().st_ino)

    def test_preserve_administrator_login_theme(self):
        theme = self.root / "usr/share/sddm/themes/breeze"
        theme.mkdir(parents=True)
        (theme / "Main.qml").touch()
        config = theme / "theme.conf.user"
        original = "[General]\nlogo=/usr/local/share/my-team.svg\nbackground=/home/team/splash.png\n"
        config.write_text(original)
        BRANDING["set_sddm_logo"](self.root)
        self.assertEqual(original, config.read_text())
        config.unlink()
        BRANDING["set_sddm_logo"](self.root)
        self.assertIn("logo=/usr/share/icons/hicolor/scalable/apps/winteros.svg\n", config.read_text())
        self.assertIn("showlogo=shown\n", config.read_text())
