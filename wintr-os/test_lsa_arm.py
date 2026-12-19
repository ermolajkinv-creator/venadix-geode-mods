"""Architecture resolution and isolation in the Wintr image library."""
import hashlib
import os
from pathlib import Path
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

import lsa_arm as arm
import lsa_gsi as g
import lsa_formats as f
import lsa_images as ui
import wintr_apps as apps


class Profile(unittest.TestCase):
    def setUp(self):
        self.home = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.img = f.Image(self.home/'system.img','system','arm64','Android 13',4096,'','ext4')

    def test_android_isolated(self):
        g.avd(self.home,2048,4,'arm64')
        data = (self.home/'home/.android/avd/Wintr_LSA.avd/config.ini').read_text()
        for value in ('abi.type=arm64-v8a','hw.cpu.arch=arm64','width=540','height=960','hw.ramSize=2048',str(arm.ANDROID)):
            self.assertIn(value,data)
        args,emu,env = g.command(self.home/'sdk',self.home,2048,4,True,'arm64')
        self.assertIn('--unshare-all',args)
        self.assertNotIn('/dev/kvm',args)
        self.assertNotIn('DISPLAY',env)
        self.assertTrue(emu[0].endswith('qemu-system-aarch64-headless'))
        for value in ('virt','tcg,thread=multi','-no-snapshot','-no-metrics','-no-window'):
            self.assertIn(value,emu)
        self.assertIn('/sdk/'+str(arm.ANDROID)+'/system.img',emu)
        with patch.dict(os.environ,DISPLAY=':7'):
            args,emu,env = g.command(self.home/'sdk',self.home,2048,4,False,'arm64')
            self.assertTrue(emu[0].endswith('qemu-system-aarch64'))
            self.assertIn('/tmp/.X11-unix/X7',args)
            self.assertEqual(env['DISPLAY'],':7')

    def test_gsi_no_kvm(self):
        with patch.object(g,'sdk',return_value=self.home), patch.object(os,'access',side_effect=lambda p,m:p!='/dev/kvm'):
            self.assertEqual(ui.plan(self.img).mode,'gsi')
            with self.assertRaisesRegex(ValueError,'2 ГиБ'):
                g.run(self.img,'gsi',self.home,threading.Event(),print,ram=3072)
        with patch.object(g,'sdk',return_value=None):
            self.assertFalse(ui.plan(self.img).mode)

    def test_sdk_disk(self):
        path = self.home/arm.ANDROID/'system.img'
        item = f.Image(path,'disk','unknown','',g.DISK_SIZE,'Android Emulator · vbmeta + super','gpt')
        with patch.object(g,'sdk',return_value=self.home),patch.object(os,'access',return_value=True):
            self.assertEqual(g.sdk_disk(item),'arm64')
            self.assertEqual(g.example('arm64'),path)
            self.assertEqual(ui.plan(item).mode,'avd')
        with patch.object(g,'sdk',return_value=None):
            self.assertFalse(ui.plan(item,'arm64').mode)
            self.assertFalse(ui.boot_disk(item))

    def test_routes(self):
        self.assertEqual(apps.image_request(['--','image.IMG.ZST']),['image.IMG.ZST'])
        for kind in ui.DISKS:
            img = f.Image(self.home/'arm.img',kind,'arm64','',4096,'','gpt')
            self.assertEqual(ui.disk_cpu(img),'arm64')
            self.assertEqual(ui.disk_cpu(img,'x86_64'),'x86_64')
            with patch.object(ui.vm,'arm_available',return_value=True):
                self.assertEqual(ui.plan(img).mode,'disk')
                self.assertIn('UEFI',ui.plan(img).description)
            with patch.object(ui.vm,'arm_available',return_value=False):
                self.assertFalse(ui.plan(img).mode)
        with self.assertRaises(ValueError):
            ui.disk_cpu(img,'arm')

    @unittest.skipUnless(Path('/usr/bin/lpmake').exists(), 'android-tools required')
    def test_sdk_sizes(self):
        self.assertNotEqual(g.BASE_SHA,arm.BASE_SHA)
        for start,count in arm.SOURCE.values():
            self.assertLessEqual((start+count)*512,g.SUPER_SIZE)
        _,offsets = g.layout(self.home,g.MAX_SYSTEM,arm.SOURCE)
        self.assertLessEqual(offsets['system']+g.MAX_SYSTEM,g.SUPER_SIZE)
        self.assertEqual(set(offsets),set(arm.SOURCE)|{'system'})


@unittest.skipUnless(os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY'),'graphical session needed')
class ControlTests(unittest.TestCase):
    def setUp(self):
        self.home = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.dict(os.environ,XDG_STATE_HOME=str(self.home/'state'),
                                    XDG_CACHE_HOME=str(self.home/'cache')))
        self.enterContext(patch.object(ui.Gtk,'main_quit'))
        self.enterContext(patch.object(ui.Library,'show_all'))
        self.win = ui.Library()
        self.addCleanup(self.win.destroy)
        self.path = self.home/'boot.img'
        self.path.write_bytes(b'boot'+bytes(506)+b'\x55\xaa')

    def idle(self):
        deadline = time.monotonic()+5
        while self.win.task:
            self.assertLess(time.monotonic(),deadline)
            ui.GLib.MainContext.default().iteration(False)
            time.sleep(.002)

    def test_switch_and_run(self):
        with patch.object(ui.vm,'run') as call,patch.object(ui.vm,'arm_available',return_value=True):
            self.win.load(self.path)
            self.idle()
            self.win.arch.set_active(2)
            self.assertFalse(self.win.firmware.get_sensitive())
            self.assertEqual(self.win.firmware.get_active(),0)
            self.win.play.clicked()
            self.idle()
            self.assertEqual(call.call_args.kwargs['arch'],'arm64')
            self.assertTrue(call.call_args.kwargs['uefi'])
            self.win.arch.set_active(1)
            self.assertTrue(self.win.firmware.get_sensitive())
            self.assertEqual(self.win.firmware.get_active(),1)

    def test_android_profile(self):
        item = f.Image(self.path,'system','arm64','Android 13',4096,'','ext4')
        with patch.object(g,'example',return_value=self.path),patch.object(f,'prepare',return_value=item), \
             patch.object(ui,'plan',return_value=ui.Plan('gsi','')),patch.object(g,'run') as call:
            self.win.arm_demo.clicked()
            self.idle()
            self.assertFalse(self.win.memory.get_sensitive())
            self.assertFalse(self.win.arch.get_visible())
            self.win.play.clicked()
            self.idle()
            self.assertEqual(call.call_args.kwargs['ram'],2048)
            self.assertEqual(call.call_args.kwargs['display'],'540 × 960')

    def test_hash_comparison(self):
        self.win.load(self.path)
        self.idle()
        self.win.checksum.clicked()
        self.idle()
        self.win.expected.set_text('f'*64)
        self.assertIn('не совпадает',self.win.status.get_text())
        self.win.expected.set_text(hashlib.sha256(self.path.read_bytes()).hexdigest()+'  boot.img')
        self.assertEqual(self.win.status.get_text(),'Сумма совпадает')
