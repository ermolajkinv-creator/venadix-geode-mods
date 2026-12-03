import base64
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class LinuxSetupTests(unittest.TestCase):
    def test_install_pair_and_restart(self):
        resources = Path(__file__).resolve().parents[1] / "resources"
        key = "a3" * 16
        probe = b"from pathlib import Path\nprint((Path(__file__).parent / 'pair').read_text().strip())\n"
        with tempfile.TemporaryDirectory() as temp:
            home = Path(temp) / "quoted ' test"
            tools = home / "tools"
            tools.mkdir(parents=True)
            for name in ("ffmpeg", "ffprobe", "yt-dlp", "node"):
                (tools / name).symlink_to("/bin/true")
            env = dict(os.environ, HOME=str(home), XDG_DATA_HOME=str(home / "user data"),
                       PATH=str(tools) + os.pathsep + os.environ["PATH"])
            args = ["bash", str(resources / "setup-linux.sh"), key, base64.b64encode(probe).decode()]
            self.assertEqual(subprocess.check_output(args, env=env, text=True).splitlines()[-1], key)
            data = home / "user data" / "winter-jukebox"
            self.assertEqual((data / "nong.py").read_bytes(), probe)
            self.assertEqual((data / "pair").stat().st_mode & 0o777, 0o600)
            launcher = home / ".local/bin/winter-jukebox"
            self.assertEqual(subprocess.check_output([launcher], env=env, text=True).strip(), key)
            (data / "audio").mkdir()
            cached = data / "audio" / "test.mp3"
            cached.write_bytes(b"keep")
            bad = subprocess.run([*args[:-1], "???invalid"], env=env, capture_output=True)
            self.assertNotEqual(bad.returncode, 0)
            self.assertEqual((data / "nong.py").read_bytes(), probe)
            self.assertEqual(cached.read_bytes(), b"keep")


if __name__ == "__main__":
    unittest.main()
