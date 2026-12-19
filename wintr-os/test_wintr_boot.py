"""Run /usr/bin/python3 -m unittest -v test_wintr_boot from this directory."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import uuid

import wintr_boot as b


class Timing(unittest.TestCase):
    def test_microseconds(self):
        phases = b.phases(dict(Firmware=14500123, Loader=7000100, Kernel=0,
                               InitRD=621123, Userspace=1830456, Finish=5510300))
        self.assertEqual(phases['firmware'], 7500023)
        self.assertEqual(phases['total'], 20010423)
        self.assertEqual(sum(phases[key] for key in b.PHASES), phases['total'])

    def test_missing_data(self):
        sample = b.phases(dict(Firmware=0, Loader=0, InitRD=0, Userspace=100, Finish=250))
        self.assertIsNone(sample['firmware'])
        self.assertIsNone(sample['initrd'])
        self.assertEqual(sample['kernel'], 100)
        self.assertEqual(sample['total'], 250)
        self.assertIsNone(b.phases({})['total'])
        self.assertIsNone(b.phases(dict(Userspace=100, Finish=0))['total'])
        self.assertIsNone(b.phases(dict(Userspace=100, Finish=90))['userspace'])

    def test_failed_services_not_stored(self):
        with patch.object(b, 'systemctl', side_effect=['example.service loaded failed failed test\n','',None]):
            self.assertEqual(b.failed(False), 1)
            self.assertEqual(b.failed(True), 0)
            self.assertIsNone(b.failed(True))

    def test_comparison(self):
        row = dict(total=35000000, loader=7000000, firmware=6000000)
        self.assertIn('следующей', b.comparison([row]))
        self.assertIn('быстрее', b.comparison([row, dict(row,total=36000000)]))
        self.assertIn('медленнее', b.comparison([row, dict(row,total=31000000)]))
        self.assertIn('разному', b.comparison([row, dict(row,firmware=None)]))


class Storage(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name)/'wintr/boot-history.json'
        self.row = dict(boot_id=str(uuid.uuid4()), started=123, total=None, shell=100, failed=0)

    def test_repeat_login(self):
        b.remember(self.row, self.path)
        rows = b.remember(dict(self.row, total=1000, shell=200, failed=1), self.path)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]['total'], 1000)
        self.assertEqual(rows[0]['shell'], 100)
        self.assertEqual(rows[0]['failed'], 1)
        self.assertEqual(self.path.stat().st_mode & 0o777, 0o600)

    def test_limit_and_privacy(self):
        for i in range(23):
            b.remember(dict(self.row,boot_id=str(uuid.uuid4()),started=i,username='private'),self.path)
        rows = b.read_history(self.path)
        self.assertEqual(len(rows),20)
        self.assertEqual(rows[0]['started'],22)
        self.assertEqual(rows[-1]['started'],3)
        self.assertNotIn('private',self.path.read_text())

    def test_preserve_corrupt_file(self):
        self.path.parent.mkdir()
        self.path.write_text('{broken')
        with self.assertRaises(ValueError):
            b.remember(self.row, self.path)
        self.assertEqual(self.path.read_text(), '{broken')


if __name__ == '__main__':
    unittest.main()
