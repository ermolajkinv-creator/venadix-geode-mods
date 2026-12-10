"""Installation regressions for upgrading an in-use WinterOS desktop."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import apps
import image


class AppUpdates(unittest.TestCase):
    def test_interrupt_rolls_back_replaced_and_new_files(self):
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            existing, new, last = (folder / name for name in ('old', 'new', 'last'))
            existing.write_bytes(b'old')
            existing.chmod(0o750)
            real_replace = apps.os.replace

            def disk_full(src, dst):
                if dst == last:
                    raise OSError('disk full')
                real_replace(src, dst)

            files = [(f, b'new', 0o755) for f in (existing, new, last)]
            with patch.object(apps.os, 'replace', disk_full), self.assertRaises(OSError):
                apps.apply_files(files)
            self.assertEqual(list(folder.iterdir()), [existing])
            self.assertEqual(existing.read_bytes(), b'old')
            self.assertEqual(existing.stat().st_mode & 0o777, 0o750)
            apps.apply_files(files)
            old_mtime = existing.stat().st_mtime_ns
            apps.apply_files(files)
            self.assertEqual(existing.stat().st_mtime_ns, old_mtime)
            self.assertTrue(all(path.read_bytes() == b'new' for path, _, _ in files))

    def test_config_uses_new_init_for_r2_media_only_once(self):
        line = f' linux /vmlinuz rd.testinit={image.R2_INIT} init={image.R2_INIT} archisobasedir=arch\n'
        self.assertEqual(image.boot_config(line), line.replace(' init=' + image.R2_INIT, ' init=' + image.INIT))
        with self.assertRaises(ValueError):
            image.boot_config(line.replace(' archisobasedir', ' init=/second archisobasedir'))
