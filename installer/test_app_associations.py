import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1] / 'root'
APK = 'application/vnd.android.package-archive'
EXE = 'application/vnd.microsoft.portable-executable'


@unittest.skipUnless(shutil.which('xdg-mime') and shutil.which('update-desktop-database'), 'requires XDG utilities')
class Associations(unittest.TestCase):
    def setUp(self):
        fixture = tempfile.TemporaryDirectory()
        self.addCleanup(fixture.cleanup)
        home = Path(fixture.name)
        apps = home / 'data/applications'
        apps.mkdir(parents=True)
        for app in ('winterl', 'winter-exe', 'winter-apk'):
            shutil.copyfile(ROOT / 'usr/share/applications' / (app+'.desktop'), apps / (app+'.desktop'))
        (apps / 'personal.desktop').write_text('[Desktop Entry]\nType=Application\nName=Personal\n'
                                               'Exec=/bin/true %f\nMimeType='+APK+';\n')
        (home / 'config').mkdir()
        (home / 'bin').mkdir()
        for app in ('winterl', 'winter-exe', 'winter-android'):
            (home / 'bin' / app).symlink_to('/bin/true')
        self.prefs = home / 'config/mimeapps.list'
        self.state = home / 'state/winteros'
        self.env = dict(os.environ, HOME=str(home), PATH=str(home/'bin')+':'+os.environ['PATH'],
                        XDG_DATA_HOME=str(home/'data'), XDG_STATE_HOME=str(home/'state'),
                        XDG_CONFIG_HOME=str(home/'config'), XDG_CONFIG_DIRS=str(home/'sys-config'),
                        XDG_DATA_DIRS='/usr/share', XDG_CURRENT_DESKTOP='', DISPLAY='')
        self.command('update-desktop-database', apps)

    def command(self, *args):
        return subprocess.check_output(args, env=self.env, text=True).strip()

    def apply(self):
        self.command('bash', ROOT/'usr/local/bin/winter-apps-setup', '--launcher-only')

    def test_existing_user(self):
        self.prefs.write_text('[Default Applications]\n'+APK+'=personal.desktop;\n'+EXE+'=winter-exe.desktop;\n')
        self.state.mkdir(parents=True)
        (self.state/'associations-v2').touch()
        self.apply()
        self.apply()
        self.assertEqual(self.command('xdg-mime','query','default',APK), 'personal.desktop')
        self.assertEqual(self.command('xdg-mime','query','default',EXE), 'winterl.desktop')

    def test_fresh_user(self):
        self.apply()
        for mime in (EXE, APK):
            self.assertEqual(self.command('xdg-mime','query','default',mime), 'winterl.desktop')
