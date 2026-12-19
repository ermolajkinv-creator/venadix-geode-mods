"""Verification does not trust filenames, symlinks or stale file contents."""
import hashlib
import os
from pathlib import Path
import tempfile
import threading
import unittest
from unittest.mock import patch

import wintr_verify as v

ABC = 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'


class Inputs(unittest.TestCase):
    def test_hash_formats(self):
        for text in (ABC, ABC.upper(), '  '+ABC+' \n', ABC+'  file.img', ABC+' *file',
                     '\\'+ABC+r'  file\\name', 'SHA256 (folder/a file) = '+ABC,
                     'sha-256: '+ABC.upper(),ABC+'  $(echo **.img)'):
            self.assertEqual(v.parse_hash(text),ABC)

    def test_unrecognized_or_ambiguous(self):
        for text in ('',ABC[:-1],ABC+'a',ABC+' file',ABC+'  file\n'+ABC+'  b',
                     'z'+ABC[1:],ABC+'  file  '+ABC+'  b',ABC+'  '+'x'*8500):
            with self.assertRaises(ValueError):
                v.parse_hash(text)

    def test_selection(self):
        key = 'NAUTILUS_SCRIPT_SELECTED_FILE_PATHS'
        env = {key:'/selected file\n'}
        self.assertEqual(v.selection([],env),Path('/selected file'))
        self.assertEqual(v.selection(['--','-test'],env),Path.cwd()/'-test')
        self.assertEqual(v.selection(['/local path\nname'],env),Path('/local path\nname'))
        for args, values in (([],{}),(['a','b'],env),(['smb://host/share/file'],env),
                             ([],{key:'/one\n/two\n'}),([],{key:'relative\n'})):
            with self.assertRaises(ValueError):
                v.selection(args,values)


class Verification(unittest.TestCase):
    def setUp(self):
        self.home = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.file = self.home/'a file.img'
        self.file.write_bytes(b'abc')
        self.stop = threading.Event()

    def inspect(self, update=lambda *_:None):
        return v.calculate(self.file,self.stop,update)

    def test_read_only(self):
        steps = []
        result = self.inspect(lambda *items:steps.append(items))
        self.assertTrue(result.current())
        self.assertEqual(result.digest,ABC)
        self.assertEqual(steps,[(3,3)])
        self.assertEqual(list(self.home.iterdir()),[self.file])
        self.assertEqual(self.file.read_bytes(),b'abc')
        self.file.write_bytes(b'')
        self.assertFalse(result.current())
        self.assertEqual(self.inspect().digest,hashlib.sha256(b'').hexdigest())

    def test_cancel(self):
        with patch.object(v,'CHUNK',1), self.assertRaises(v.Cancelled):
            self.inspect(lambda *_: self.stop.set())
        with self.assertRaises(v.Cancelled):
            self.inspect()

    def test_change_during_read(self):
        with patch.object(v,'CHUNK',1), self.assertRaises(ValueError):
            self.inspect(lambda *_:self.file.write_bytes(b'xyz'))

    def test_replace_during_read(self):
        other = self.home/'second'
        other.write_bytes(b'abc')
        with self.assertRaises(ValueError):
            self.inspect(lambda *_:other.replace(self.file))

    def test_change_after_read(self):
        result = self.inspect()
        self.file.unlink()
        self.assertFalse(result.current())
        self.file.write_bytes(b'abc')
        self.assertFalse(result.current())

    def test_not_regular(self):
        link = self.home/'link'
        link.symlink_to(self.file)
        fifo = self.home/'pipe'
        os.mkfifo(fifo)
        for test in (link,self.home,fifo,Path('/dev/null')):
            with self.assertRaises(ValueError):
                v.calculate(test,self.stop,lambda *_:None)

    def test_progress_throttle(self):
        self.file.write_bytes(bytes(1025))
        events = []
        with patch.object(v,'CHUNK',1):
            self.inspect(lambda n,total:events.append(n/total))
        self.assertLessEqual(len(events),101)
        self.assertEqual(events,sorted(set(events)))
        self.assertEqual(events[-1],1)


if __name__ == '__main__':
    unittest.main()
