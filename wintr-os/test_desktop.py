import os
from pathlib import Path
import tempfile
import threading
import unittest
from unittest.mock import patch, Mock
from collections import namedtuple
from contextlib import ExitStack
import desktop_update as setup
import wintr_files as files
import wintr_watch as watch

Disk = namedtuple('Disk', 'total free')


class WatchTests(unittest.TestCase):
    def test_skip_recent_check(self):
        fetch = Mock()
        result, messages = watch.inspect(dict(checked=200000),200050,Disk(100,50),fetch)
        fetch.assert_not_called()
        self.assertFalse(messages)

    def test_low_disk_and_recovery(self):
        first, messages = watch.inspect({},200000,Disk(100,5),lambda: 7)
        self.assertEqual(len(messages),2)
        again, messages = watch.inspect(first,200010,Disk(100,4),lambda: 7)
        self.assertFalse(messages)
        ok,_ = watch.inspect(again,200015,Disk(100,15),lambda: 7)
        self.assertFalse(ok['low'])

    def test_offline_not_counted(self):
        status, _ = watch.inspect({},200000,Disk(100,90),lambda: None)
        self.assertNotIn('checked',status)
        with patch.object(watch,'online',return_value=False), patch.object(watch,'updates') as run:
            self.assertIsNone(watch.safe_fetch())
            run.assert_not_called()


class FilesTests(unittest.TestCase):
    def test_hash_cancel_and_link(self):
        with tempfile.TemporaryDirectory() as td:
            a = Path(td)/'a'
            a.write_bytes(b'abc')
            stop = threading.Event()
            run = lambda path: files.calculate([path],stop,lambda *_:None)
            self.assertEqual(run(a),'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad')
            link = Path(td)/'link'
            link.symlink_to(a)
            with self.assertRaises(ValueError):
                run(link)
            stop.set()
            self.assertEqual(run(a),'')


class InstallTests(unittest.TestCase):
    def test_install_remove(self):
        with tempfile.TemporaryDirectory() as td, ExitStack() as stack:
            root = Path(td)
            paths = dict(DATA=root/'data', CONFIG=root/'config', BACKUP=root/'backup.json',
                         LIB=root/'data/wintr', MENU=root/'data/applications', UNITS=root/'config/systemd/user')
            stack.enter_context(patch.multiple(setup, **paths))
            stack.enter_context(patch.object(setup,'userctl'))
            stack.enter_context(patch.object(setup,'desired',return_value=[]))
            hello = setup.CONFIG/'autostart/cachyos-hello.desktop'
            original = b'[Desktop Entry]\nType=Application\nName=Wintr\nExec=/usr/local/bin/winter-welcome\n'
            setup.write(hello,original)
            setup.install()
            self.assertIn('Hidden=true',hello.read_text())
            self.assertIn('wintr_quick.py',(setup.MENU/'wintr-quick.desktop').read_text())
            with self.assertRaises(ValueError):
                setup.install()
            setup.remove()
            self.assertEqual(hello.read_bytes(),original)
            self.assertFalse((setup.MENU/'wintr-quick.desktop').exists())
            setup.write(setup.MENU/'wintr-quick.desktop',b'My shortcut')
            with self.assertRaises(FileExistsError):
                setup.install()
            self.assertEqual((setup.MENU/'wintr-quick.desktop').read_bytes(),b'My shortcut')
