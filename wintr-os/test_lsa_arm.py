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
        self.assertEqual(apps.image_request(['--','disk.img.bz2']),['disk.img.bz2'])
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
            self.assertTrue(self.win.interpret.get_visible())
            self.assertFalse(self.win.interpret.get_active())
            self.win.interpret.set_active(True)
            self.win.play.clicked()
            self.idle()
            self.assertEqual(call.call_args.kwargs['ram'],2048)
            self.assertEqual(call.call_args.kwargs['display'],'540 × 960')
            self.assertTrue(call.call_args.kwargs['interpret'])
            with patch.object(g,'example',return_value=self.home/'other.img'):
                self.win.load(self.path)
                self.idle()
                self.assertFalse(self.win.interpret.get_active())

    def test_hash_comparison(self):
        self.win.load(self.path)
        self.idle()
        self.win.checksum.clicked()
        self.idle()
        self.win.expected.set_text('f'*64)
        self.assertIn('не совпадает',self.win.status.get_text())
        self.win.expected.set_text(hashlib.sha256(self.path.read_bytes()).hexdigest()+'  boot.img')
        self.assertEqual(self.win.status.get_text(),'Сумма совпадает')


class GuestProfile(unittest.TestCase):
    def setUp(self):
        self.scope = {'__name__':'test'}
        exec(compile(g.SUPERVISOR,'guest','exec'),self.scope)
        self.calls = []
        self.props = {'ro.debuggable':b'1','ro.build.version.sdk':b'33'}
        self.uid = b'2000'
        self.scope['guest'] = self.guest
        self.enterContext(patch.object(self.scope['time'],'sleep'))

    def guest(self,*args):
        self.calls.append(args)
        if args[:2]==('shell','getprop'):
            return self.props.get(args[2],b'')
        if args[:2]==('shell','setprop'):
            self.props[args[2]] = args[3].encode()
        if args==('root',):
            self.uid = b'0'
        if args==('unroot',):
            self.uid = b'2000'
        if args==('shell','id','-u'):
            return self.uid
        return b''

    def test_guest_setting_is_transient(self):
        self.assertTrue(self.scope['art_profile']())
        changes = [args for args in self.calls if args[:2]==('shell','setprop')]
        self.assertEqual(changes,[('shell','setprop','dalvik.vm.usejit','false'),
                                  ('shell','setprop','dalvik.vm.extra-opts','-Xint')])
        self.assertLess(self.calls.index(('shell','stop')),self.calls.index(changes[0]))
        self.assertLess(self.calls.index(changes[0]),self.calls.index(('shell','start')))
        self.assertEqual(self.uid,b'2000')

    def test_production_and_other_versions_are_left_alone(self):
        for key,value in [('ro.debuggable',b'0'),('ro.build.version.sdk',b'34'),
                          ('dalvik.vm.extra-opts',b'-Xms24m')]:
            with patch.dict(self.props,{key:value}):
                self.scope['art_profile']()
        self.assertTrue(all(call[:2]==('shell','getprop') for call in self.calls))

    def test_cleanup_if_guest_error(self):
        def error(*args):
            if args[:2]==('shell','setprop'):
                raise OSError()
            return self.guest(*args)
        self.scope['guest'] = error
        with self.assertRaises(OSError):
            self.scope['art_profile']()
        self.assertIn(('shell','start'),self.calls)
        self.assertEqual(self.uid,b'2000')

    def test_watchdog_is_restored(self):
        from unittest.mock import Mock
        key = self.scope['WATCHDOG']
        for before in (b'null',b'60000',b'12345',b'unknown',None):
            guest = Mock(side_effect=[b'Service settings: found',before,b'',b''])
            self.scope['guest'] = guest
            old = self.scope['allow_slow_boot']()
            self.scope['restore_wait'](old)
            if before in (b'null',b'60000'):
                self.assertEqual(old,before)
                self.assertEqual(guest.call_args_list[2].args,('shell','settings','put','global',key,'480000'))
                if before==b'null':
                    guest.assert_called_with('shell','settings','delete','global',key)
                else:
                    guest.assert_called_with('shell','settings','put','global',key,'60000')
            else:
                self.assertIsNone(old)
                self.assertEqual(guest.call_count,2)


class GuestSupervisor(unittest.TestCase):
    def setUp(self):
        from unittest.mock import Mock, mock_open
        import io
        import sys
        self.scope = {'__name__':'test'}
        exec(compile(g.SUPERVISOR,'guest','exec'),self.scope)
        self.proc = Mock()
        self.proc.poll.return_value = None
        self.proc.wait.return_value = 0
        self.enterContext(patch('builtins.open',mock_open()))
        self.enterContext(patch.object(self.scope['time'],'sleep'))
        self.enterContext(patch.object(self.scope['subprocess'],'Popen',return_value=self.proc))
        self.argv = ['-c','/sdk/'+str(arm.ENGINE)]
        self.enterContext(patch.object(sys,'argv',self.argv))
        self.out = self.enterContext(patch.object(sys,'stdout',io.StringIO()))
        self.calls = []
        self.ready = b'0'
        self.pids = iter((b'12',b'12',b'14',b'17',b'21'))
        self.scope['adb'] = self.adb

    def adb(self,*args,**kwargs):
        self.calls.append(args)
        if args[-1]=='ro.build.version.release':
            return b'11'
        if args[-1]=='sys.boot_completed':
            return self.ready
        if args[-1]=='system_server':
            return next(self.pids)
        return b''

    def test_detect_guest_loop(self):
        self.assertEqual(self.scope['main'](),1)
        self.assertIn('LSA_CRASH_LOOP',self.out.getvalue())
        self.proc.terminate.assert_called_once()
        self.assertNotIn('LSA_ANDROID_BOOTED',self.out.getvalue())
        self.assertTrue(all(call==('start-server',) or call[:3]==('-s','emulator-5554','shell')
                            and call[3] in ('getprop','pidof') for call in self.calls))

    def test_quick_boot(self):
        self.ready = b'1'
        for name in ('/sdk/'+str(arm.ENGINE),'/sdk/emulator/emulator'):
            self.argv[1] = name
            self.assertEqual(self.scope['main'](),0)
        self.assertEqual(self.out.getvalue().count('LSA_ANDROID_BOOTED'),2)
        self.proc.terminate.assert_not_called()

    def test_interpreter_is_guest_only_and_restores_settings(self):
        from unittest.mock import Mock
        self.argv.insert(1,'--interpret')
        self.scope['art_profile'] = Mock(return_value=True)
        self.scope['allow_slow_boot'] = Mock(return_value=b'null')
        self.scope['restore_wait'] = Mock()
        def boot(*args,**kwargs):
            if args[-1]=='system_server':
                self.ready = b'1'
            return self.adb(*args,**kwargs)
        self.scope['adb'] = boot
        self.assertEqual(self.scope['main'](),0)
        self.scope['art_profile'].assert_called_once()
        self.scope['restore_wait'].assert_called_once_with(b'null')
        self.assertIn('LSA_SETTINGS',self.out.getvalue())
        self.assertIn('LSA_ANDROID_BOOTED',self.out.getvalue())
        self.assertEqual(self.scope['subprocess'].Popen.call_args.args[0],self.argv[2:])

    def test_x86_skips_compatibility(self):
        from unittest.mock import Mock
        self.argv[1:] = ['--interpret','/sdk/emulator/emulator']
        self.scope['art_profile'] = Mock()
        self.ready = b'1'
        self.assertEqual(self.scope['main'](),0)
        self.scope['art_profile'].assert_not_called()

    def test_report_failures(self):
        for flag,error in ((b'LSA_ADB_ERROR',RuntimeError),(b'LSA_CRASH_LOOP',ValueError)):
            with tempfile.TemporaryFile() as state:
                state.write(flag)
                state.flush()
                with self.assertRaises(error):
                    g.boot_status(state)
