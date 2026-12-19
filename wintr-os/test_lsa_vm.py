"""Offline Wintr LSA virtual-machine tests. All boot media here are synthetic."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import threading
import unittest
from unittest.mock import patch

import lsa_vm as vm


class VmTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.path = self.root/'name,format=bad $(false).img'
        self.stop = threading.Event()

    def qcow(self, backing=0, flags=0, ext=0):
        data = bytearray(512)
        struct.pack_into('>4sIQIIQI',data,0,b'QFI\xfb',3,backing,0,9,16*vm.MiB,0)
        struct.pack_into('>Q',data,72,flags)
        struct.pack_into('>I',data,100,104)
        struct.pack_into('>II',data,104,ext,8)
        self.path.write_bytes(data)
        with self.path.open('rb') as src:
            return vm.qcow_size(src.fileno())

    def test_external_qcow(self):
        self.assertEqual(self.qcow(),16*vm.MiB)
        for kwargs in (dict(backing=256),dict(flags=4),dict(ext=0x44415441)):
            with self.assertRaises(ValueError):
                self.qcow(**kwargs)

    def test_parameters(self):
        for kind,ram,cpu in [('system',3072,2),('iso','512',2),('disk',512,10),
                             ('qcow2',512,False),('disk',8193,1),('disk',64,1)]:
            with self.assertRaises(ValueError):
                vm.parameters(kind,ram,cpu,False,True)

    def test_no_external_reference(self):
        args = vm.command('qcow2',2048,2,True,False,{1:5,2:6,3:7},vm.GiB)
        self.assertIn('clipboard=off',' '.join(args))
        self.assertIn('"backing": null',' '.join(args))
        self.assertIn('"backing": "base"',' '.join(args))
        self.assertIn('"read-only": true',' '.join(args))
        self.assertIn('pflash1=vars',' '.join(args))
        self.assertIn('spawn=deny',' '.join(args))
        for flag in ('-nic','-serial','-monitor'):
            self.assertEqual(args[args.index(flag)+1],'none')
        self.assertNotIn('-virtfs',args)
        args = vm.command('iso',1024,1,False,True,{1:5},vm.GiB)
        self.assertNotIn('pflash',' '.join(args))
        self.assertNotIn('ide-hd',' '.join(args))

    def test_cancel_before_start(self):
        self.stop.set()
        with patch.object(subprocess,'Popen') as launch:
            vm.run(self.path,'disk',self.root,self.stop,lambda *_:None)
            launch.assert_not_called()

    @patch.object(vm,'parameters')
    def test_refuse_non_regular(self,_):
        symlink = self.root/'link'
        self.path.write_bytes(bytes(1024))
        symlink.symlink_to(self.path)
        fifo = self.root/'fifo'
        os.mkfifo(fifo)
        with patch.object(subprocess,'Popen') as launch:
            for path in (symlink,fifo,self.root):
                with self.assertRaises(ValueError):
                    vm.run(path,'disk',self.root,self.stop,lambda *_:None,headless=True)
            launch.assert_not_called()

    @unittest.skipUnless(os.path.exists(vm.QEMU) and os.path.exists(vm.IMAGE),'requires QEMU')
    def test_disposable_bios(self):
        for kind in ('disk','qcow2'):
            subprocess.run([vm.IMAGE,'create','-q','-f','raw' if kind=='disk' else kind,
                            str(self.path),'4M'],check=True)
            initial = self.path.read_bytes()
            stop = threading.Event()
            closer = threading.Timer(.6,stop.set)
            try:
                vm.run(self.path,kind,self.root,stop,lambda s: closer.start() if s.startswith('QEMU') else None,
                       ram=512,cpus=1,uefi=False,headless=True)
                self.assertTrue(stop.is_set())
            finally:
                closer.cancel()
            self.assertEqual(self.path.read_bytes(),initial)
            self.assertEqual(list(self.root.iterdir()),[self.path])
            self.path.unlink()


if __name__ == '__main__':
    unittest.main()
