"""Integration boundaries, with no user Android data or interactive windows."""
import gzip
import hashlib
import os
from pathlib import Path
import tempfile
import threading
import time
import unittest
from unittest.mock import patch
import zipfile

import lsa_images as ui
import lsa_formats as f
import lsa_gsi as g
import wintr_apps as apps


class Backend(unittest.TestCase):
    def setUp(self):
        self.home=Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.dict(os.environ,XDG_STATE_HOME=str(self.home/'state')))
        self.stop=threading.Event()
        self.image=f.Image(self.home/'system.img','system','x86_64','Android 13',4096,'','ext4')

    def test_route(self):
        for name in ['ROM.GSI','system.img.xz','system.img.gz','a.iso','d.QCOW2','/a/b.tar.zip']:
            self.assertEqual(apps.image_request(['--gui','--',name]),[name])
        self.assertEqual(apps.image_request(['--images']),[])
        self.assertIsNone(apps.image_request(['--gui','--','a.apk']))
        self.assertIsNone(apps.image_request(['--launch','abc.example.img']))

    def test_architecture(self):
        for arch in ['arm','arm64','x86','unknown']:
            img=f.Image(self.home/'x86_64.img','system',arch,'Android',4096,'','ext4')
            self.assertFalse(ui.plan(img).mode)
        with patch.object(g,'sdk',return_value=None):
            self.assertFalse(ui.plan(self.image).mode)
        for kind in ['vendor','filesystem','super','boot','unknown']:
            img=f.Image(self.home/'system.img',kind,'x86_64','',4096,'','ext4')
            self.assertFalse(ui.plan(img).mode)

    def test_private_avd(self):
        g.avd(self.home,3072,2)
        args,emu,env=g.command(self.home/'sdk',self.home,3072,2,True)
        self.assertIn('--unshare-all',args)
        self.assertIn('-no-snapshot',emu)
        self.assertIn('-no-metrics',emu)
        self.assertNotIn('DISPLAY',env)
        self.assertEqual(env['HOME'],'/work/home')
        self.assertNotIn(str(Path.home()),repr(env))
        self.assertTrue((self.home/'home/.android/avd/Wintr_LSA.avd/config.ini').is_file())

    def test_layout_limits(self):
        for size in (0,1,4095,g.MAX_SYSTEM+4096):
            with self.assertRaises(ValueError):
                g.layout(self.home,size)
        with self.image.path.open('wb') as out:
            out.write(bytes(4096))
        with self.image.path.open('rb') as src:
            self.assertFalse(g.valid_base(src,self.stop))

    @unittest.skipUnless(Path('/usr/bin/lpmake').exists(), 'android-tools required')
    def test_layout(self):
        path,offsets=g.layout(self.home,1024**3)
        self.assertEqual(path.stat().st_size,g.SUPER_SIZE)
        self.assertEqual(set(offsets),set(g.SOURCE)|{'system'})
        self.assertLessEqual(offsets['system']+1024**3,g.SUPER_SIZE)
        self.assertTrue(all(v%g.ALIGN==0 for v in offsets.values()))

    def test_history(self):
        for i in range(10):
            ui.remember(self.home/str(i))
        ui.remember(self.home/'8')
        self.assertEqual(ui.recent()[0],str(self.home/'8'))
        self.assertEqual(len(set(ui.recent())),6)
        self.assertEqual(ui.state_path().stat().st_mode & 0o777,0o600)
        ui.state_path().write_text('["../relative"]')
        with self.assertRaises(ValueError):
            ui.recent()

    def test_distributed_gsi_zip(self):
        archive=self.home/'gsi.zip'
        with zipfile.ZipFile(archive,'w') as bundle:
            bundle.writestr('rom/vbmeta.img',b'test data')
            bundle.writestr('rom/system.img',b'ANDROID!boot placeholder')
        folder=self.home/'out'
        folder.mkdir()
        image=f.prepare(archive,folder,self.stop,lambda *_:None)
        self.assertEqual(image.kind,'boot')
        self.assertEqual(list(folder.iterdir()),[image.path])
        self.assertEqual(image.path.read_bytes(),b'ANDROID!boot placeholder')

    def test_digest(self):
        self.image.path.write_bytes(b'abc')
        self.assertEqual(ui.digest(self.image.path,self.stop,lambda *_:None),hashlib.sha256(b'abc').hexdigest())
        self.stop.set()
        with self.assertRaises(f.Cancelled):
            ui.digest(self.image.path,self.stop,lambda *_:None)
        with self.assertRaises(f.Cancelled):
            g.run(self.image,'gsi',self.home,self.stop,lambda *_:None)


@unittest.skipUnless(os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY'),'graphical session needed')
class Window(unittest.TestCase):
    def setUp(self):
        self.home=Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.dict(os.environ,XDG_STATE_HOME=str(self.home/'state'),
                                    XDG_CACHE_HOME=str(self.home/'cache')))
        self.enterContext(patch.object(ui.Gtk,'main_quit'))
        self.enterContext(patch.object(ui.Library,'show_all'))
        self.win=ui.Library()
        self.addCleanup(self.win.destroy)

    def idle(self):
        deadline=time.monotonic()+5
        while self.win.task:
            self.assertLess(time.monotonic(),deadline)
            ui.GLib.MainContext.default().iteration(False)
            time.sleep(.002)

    def test_gates_and_mutation(self):
        bad=self.home/'boot.img'
        bad.write_bytes(b'ANDROID!')
        self.win.load(bad)
        self.idle()
        self.assertFalse(self.win.play.get_sensitive())
        img=self.home/'bootable.img'
        img.write_bytes(b'boot'+bytes(506)+b'\x55\xaa')
        with patch.object(ui.vm,'run') as run,patch.object(ui.vm,'QEMU','/usr/bin/true'):
            self.win.load(img)
            self.idle()
            self.assertTrue(self.win.play.get_sensitive())
            self.assertEqual(self.win.firmware.get_active(),1)
            run.assert_not_called()
            self.win.play.clicked()
            self.idle()
            run.assert_called_once()
            img.write_bytes(b'changed')
            self.win.play.clicked()
            self.idle()
            run.assert_called_once()
            self.assertIn('изменился',self.win.status.get_text())

    def test_cleanup(self):
        a=self.home/'boot.img.gz'
        a.write_bytes(gzip.compress(b'ANDROID!'))
        self.win.load(a)
        self.idle()
        scratch=self.win.image.path
        self.assertTrue(scratch.exists())
        self.win.clean()
        self.assertFalse(scratch.exists())
        self.assertTrue(a.exists())
