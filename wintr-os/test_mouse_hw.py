"""Solaar backend tests. No HID interface is opened."""
import json
import os
from pathlib import Path
import struct
import subprocess
from types import SimpleNamespace
import unittest
from unittest.mock import Mock,patch

import wintr_mouse_hw as hw


class NoDevice(Exception):
    pass


class FeatureError(Exception):
    pass


class FakeMouse:
    protocol = 4.5
    kind = 'mouse'
    name = 'Signature Plus M750 L'
    online = True
    battery = b'\x5a\x08\x00\x00'
    fail_write = False

    def __init__(self):
        self.features = {hw.DPI,hw.KEYS,hw.BATTERY}
        self.dpi = 1600
        self.actions = {k:k for k in hw.CID.values()}
        self.flags = {}
        self.writes = []
        self.keys = [self.control(k) for k in (*hw.CID.values(),0x50)]
        self.close = Mock()

    def control(self,cid):
        allowed = [0x53,0x56] if cid in (0x53,0x56) else list(hw.CID.values())
        def remap(target):
            self.writes.append(('remap',cid,target))
            if not self.fail_write:
                self.actions[cid] = target
        return SimpleNamespace(key=cid,flags=SimpleNamespace(value=0x10),
                               remappable_to=allowed,remap=remap)

    def ping(self):
        return self.online

    def feature_request(self,feature,function,*args):
        if feature == hw.BATTERY and function == 0x10:
            return self.battery
        if feature == hw.DPI and function == 0x20:
            return struct.pack('!BHH',0,self.dpi,1000)
        if feature == hw.DPI and function == 0x30:
            sensor,dpi = struct.unpack('!BH',bytes(args))
            self.writes.append(('dpi',sensor,dpi))
            if not self.fail_write:
                self.dpi = dpi
            return bytes(args)
        if feature == hw.KEYS and function == 0x20:
            cid, = struct.unpack('!H',bytes(args))
            target = self.actions[cid]
            return struct.pack('!HBH',cid,self.flags.get(cid,0),0 if target==cid else target)
        raise AssertionError((feature,function,args))


def info(product='B02C',path='/dev/hidraw-fake'):
    bolt = product=='C548'
    return SimpleNamespace(path=path,bus_id=3 if bolt else 5,vendor_id='046D',
                           product_id=product,interface=2 if bolt else None,isDevice=None if bolt else True)


class Backend(unittest.TestCase):
    def setUp(self):
        self.dev = FakeMouse()
        self.api = SimpleNamespace(
            hid=SimpleNamespace(get_name=lambda d:d.name),
            errors=SimpleNamespace(NoSuchDevice=NoDevice,FeatureCallError=FeatureError,
                                   NoReceiver=NoDevice,DeviceUnreachable=NoDevice),
            resolutions=lambda *_:[400,800,1000,1600,2000,4000],
            base=SimpleNamespace(receivers_and_devices=Mock(return_value=[info()]),
                                 open_path=Mock(return_value=7),close=Mock(),request=Mock(),ping=Mock()),
            device=SimpleNamespace(create_device=Mock(return_value=self.dev),Device=Mock(return_value=self.dev)))
        self.access = self.enterContext(patch.object(hw.os,'access',return_value=True))
        self.enterContext(patch.object(hw,'_library',return_value=self.api))
        self.enterContext(patch.object(hw.logging,'disable'))

    def query(self):
        return hw._worker({'action':'probe'})

    def change(self,dpi=800,**buttons):
        return hw._worker(dict(action='apply',dpi=dpi,buttons=buttons))

    def test_bluetooth_query(self):
        state = self.query()
        self.assertEqual(state['state'],'ok')
        self.assertEqual(state['battery'],'90 %')
        self.assertEqual(state['dpi'],1600)
        self.assertEqual(state['buttons']['back'],['back','forward'])
        self.assertEqual(state['mapped'],{n:n for n in hw.CID})
        self.assertFalse(self.dev.writes)
        self.dev.close.assert_called_once()

    def test_generic_bolt_pairings(self):
        self.api.base.receivers_and_devices.return_value = [info('C548')]
        def pairing(bolt,slot):
            if slot==1:
                return dict(wpid='B012',kind='keyboard')
            if slot==4:
                return dict(wpid='B02C',kind='mouse')
            raise NoDevice
        self.api.hidpp10 = SimpleNamespace(read_register=Mock())
        self.api.bolt = SimpleNamespace(device_codename=Mock(),device_pairing_information=pairing)
        self.assertEqual(self.query()['dpi'],1600)
        self.assertEqual(self.api.device.Device.call_args.args[2],4)
        self.api.device.Device.assert_called_once()
        self.api.base.close.assert_called_once_with(7)
        self.assertFalse(self.dev.writes)

    def test_missing_offline_access(self):
        self.access.return_value = False
        self.assertEqual(self.query()['state'],'access')
        self.api.device.create_device.assert_not_called()
        self.access.return_value = True
        self.dev.online = False
        self.assertEqual(self.query()['state'],'offline')
        with patch.object(hw,'_library',side_effect=ImportError):
            self.assertEqual(self.query()['state'],'missing')

    def test_filters_devices_and_ambiguous_names(self):
        other = info()
        other.vendor_id='1234'
        self.api.base.receivers_and_devices.return_value = [info('B123'),other]
        self.assertEqual(self.change()['state'],'offline')
        self.api.device.create_device.assert_not_called()
        self.api.base.receivers_and_devices.return_value = [info()]
        self.dev.name = 'M750 impostor'
        self.assertEqual(self.change()['state'],'offline')
        self.dev.name = 'Logi M750'
        self.api.base.receivers_and_devices.return_value = [info(),info(path='/dev/hidraw-other')]
        self.assertEqual(self.change()['state'],'error')
        self.assertFalse(self.dev.writes)

    def test_missing_features_and_diverted_buttons(self):
        self.dev.flags[hw.CID['back']] = 1
        self.dev.battery = b'\x00\x02\x00\x00'
        result = self.query()
        self.assertNotIn('back',result['buttons'])
        self.assertEqual(result['battery'],'Низкий')
        self.assertEqual(self.change(back='forward')['state'],'error')
        self.dev.features.clear()
        result = self.query()
        self.assertEqual((result['dpi'],result['choices'],result['buttons'],result['battery']),(None,[],{},''))
        self.assertFalse(self.dev.writes)

    def test_validate_everything_before_write(self):
        for dpi,buttons in ((900,{}),(1000,dict(back='middle')),(1000,dict(back='forward',left='dpi'))):
            self.assertEqual(self.change(dpi,**buttons)['state'],'error')
        self.assertFalse(self.dev.writes)

    def test_changes_and_readback(self):
        status = self.change(800,back='forward',forward='back')
        self.assertEqual(status['state'],'ok')
        self.assertEqual(status['mapped']['back'],'forward')
        self.assertEqual(status['dpi'],800)
        self.assertEqual(self.dev.writes,[('dpi',0,800),('remap',83,86),('remap',86,83)])
        self.dev.writes.clear()
        self.change(800,back='forward',forward='back')
        self.assertFalse(self.dev.writes)

    def test_unconfirmed_writes_are_errors(self):
        self.dev.fail_write = True
        self.assertEqual(self.change(800,back='forward')['state'],'error')
        self.assertEqual(self.dev.writes,[('dpi',0,800)])
        self.assertEqual(self.change(1600,back='forward')['state'],'error')


class Worker(unittest.TestCase):
    def test_worker_no_session_side_effects(self):
        env = os.environ.copy()
        expected = hw._result('offline',hw.OFFLINE)
        with patch.object(subprocess,'run',return_value=SimpleNamespace(stdout=json.dumps(expected))) as run:
            self.assertEqual(hw.probe(),expected)
            args = run.call_args.kwargs
            self.assertEqual(json.loads(args['input']),{'action':'probe'})
            self.assertLessEqual(args['timeout'],20)
            self.assertNotIn('DISPLAY',args['env'])
            self.assertNotIn('WAYLAND_DISPLAY',args['env'])
            self.assertFalse(Path(args['env']['XDG_CONFIG_HOME']).exists())
        self.assertEqual(dict(os.environ),env)

    def test_bad_arguments_and_timeout(self):
        with patch.object(subprocess,'run',side_effect=subprocess.TimeoutExpired('worker',18)) as run:
            for dpi,buttons in ((True,None),(1000,{'left':'back'}),(9999,None),(800,[])):
                self.assertEqual(hw.apply(dpi,buttons)['state'],'error')
            run.assert_not_called()
            self.assertEqual(hw.apply(1600)['state'],'error')
            run.assert_called_once()


if __name__ == '__main__':
    unittest.main()
