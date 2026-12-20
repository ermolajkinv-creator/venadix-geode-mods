"""Simulated sysfs and D-Bus. Nothing touches a real mouse, receiver or system service."""
from pathlib import Path
import tempfile
import unittest

import wintr_mouse_detect as m


class Detection(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.bt = {}
        self.up = {}
        self.calls = []

    def store(self, path, values):
        folder = self.root/path
        for key,value in values.items():
            dest = folder/key
            dest.parent.mkdir(parents=True,exist_ok=True)
            dest.write_text(str(value)+'\n')
        return folder

    def receiver(self):
        self.store('bus/usb/devices/3-1',dict(idVendor='046d',idProduct='c548'))

    def mouse(self,name='Logitech Signature Plus M750 L',vendor='046d',bus='0003'):
        self.store('class/input/input45',{'name':name,'id/vendor':vendor,'id/bustype':bus})

    def blue(self,connected=True,paired=True,percent=None,**props):
        d = dict(Name='Logi M750 L',Connected=connected,Paired=paired)
        d.update(props)
        record = {'org.bluez.Device1':d}
        if percent is not None:
            record['org.bluez.Battery1'] = {'Percentage':percent}
        self.bt['/org/bluez/hci0/dev_AA_01_02_03_04_05'] = record

    def battery(self,**props):
        data = dict(Model='Signature Plus M750 L',Vendor='Logitech',Type=5,IsPresent=True,
                    BatteryLevel=1,Percentage=55.0)
        data.update(props)
        self.up['/org/freedesktop/UPower/devices/mouse_x'] = data

    def query(self,service,path,interface,member,arg=None):
        self.calls.append(member)
        if member=='GetManagedObjects':
            self.assertEqual(service,'org.bluez')
            return self.bt
        if member=='EnumerateDevices':
            self.assertEqual(service,'org.freedesktop.UPower')
            return [*self.up,'/org/freedesktop/UPower/devices/battery_BAT0']
        self.assertEqual(member,'GetAll')
        self.assertEqual(arg,'org.freedesktop.UPower.Device')
        return self.up[path]

    def detect(self):
        return m._detect(self.root,self.query)

    def test_absence_and_receivers(self):
        self.assertEqual(m._detect(self.root,lambda *_:None),m.MouseStatus())
        self.store('bus/usb/devices/1-2',dict(idVendor='046d',idProduct='c52b'))
        self.assertEqual(self.detect(),m.MouseStatus())
        self.receiver()
        self.store('bus/hid/devices/0003:046D:C548.0002',{'uevent':'HID_NAME=Logi Bolt Receiver'})
        self.mouse('Logitech USB Receiver')
        self.assertEqual(self.detect(),m.MouseStatus(bolt=True))
        self.assertNotIn('GetAll', self.calls)

    def test_false_positives(self):
        self.receiver()
        for name,vendor in (('Logi M7500','046d'),('Another M750','1234'),('MX Master','046d'),
                            ('Logitech M650 L','046d'),('Logi M750 L','0001'),('Wireless mouse','046d')):
            self.mouse(name,vendor)
            self.blue(Name='Other mouse',Alias='Logi M750 L',percent=96)
            self.battery(Model='M7500')
            self.assertEqual(self.detect(),m.MouseStatus(bolt=True))

    def test_usb_with_coarse_battery(self):
        self.receiver()
        self.mouse()
        self.store('class/power_supply/hidpp_battery_0',dict(model_name='Signature Plus M750 L',
                   manufacturer='Logitech',online=1,capacity_level='Low'))
        self.battery(BatteryLevel=3,Percentage=25.0)
        d = self.detect()
        self.assertTrue(d.connected and d.bolt)
        self.assertEqual(d.connection,'Logi Bolt')
        self.assertEqual(d.model,'Logitech Signature Plus M750 L')
        self.assertIsNone(d.percent)
        self.assertEqual(d.battery,'Низкий')
        self.assertNotIn('EnumerateDevices',self.calls)

    def test_hid_id_and_missing_bus(self):
        self.store('bus/hid/devices/0005:046D:B02C.0001',
                   dict(uevent='HID_NAME=Wireless Mouse\nHID_UNIQ=AA:01:02:03:04:05'))
        d = m._detect(self.root,lambda *_:None)
        self.assertEqual(d.connection,'Bluetooth')
        self.assertEqual(d.model,m.MODEL)
        self.assertNotIn('AA:',repr(d))
        self.assertEqual(d.battery,'Нет данных')

    def test_bluetooth_and_bolt_coexist(self):
        self.receiver()
        self.blue(percent=0,Alias='AA:01:02:03:04:05')
        d = self.detect()
        self.assertEqual(d.connection,'Bluetooth')
        self.assertTrue(d.connected and d.paired and d.bolt)
        self.assertEqual(d.battery,'0 %')
        self.assertTrue(d.model.endswith(' L'))
        self.assertNotIn('AA',repr(d))
        self.assertEqual(self.calls,['GetManagedObjects'])

    def test_idle_or_unpaired(self):
        self.blue(connected=False,paired=False,percent=87)
        self.assertEqual(self.detect(),m.MouseStatus())
        self.blue(connected=False,percent=87)
        self.mouse(bus='0005')
        self.battery()
        d = self.detect()
        self.assertTrue(d.paired)
        self.assertFalse(d.connected)
        self.assertIsNone(d.percent)

    def test_receiver_offline(self):
        self.receiver()
        self.mouse()
        self.store('bus/hid/devices/0003:046D:B02C.0001',dict(uevent='HID_NAME=Wireless Mouse'))
        self.store('class/power_supply/hidpp_battery_0',dict(model_name='M750L',online=0,capacity=92))
        self.battery()
        d = self.detect()
        self.assertFalse(d.connected)
        self.assertTrue(d.bolt)
        self.assertIsNone(d.percent)

    def test_upower_levels(self):
        self.blue()
        for value,text in ((0,'Нет данных'),(3,'Низкий'),(4,'Критический'),
                           (6,'Средний'),(7,'Высокий'),(8,'Полный'),(255,'Нет данных')):
            self.battery(BatteryLevel=value)
            d = self.detect()
            self.assertIsNone(d.percent)
            self.assertEqual(d.battery,text)
        self.battery(BatteryLevel=1)
        self.assertEqual(self.detect().battery,'55 %')

    def test_upower_only(self):
        self.battery(NativePath='/org/bluez/hci0/dev_AA_01_02_03_04_05')
        d = self.detect()
        self.assertEqual(d.connection,'Bluetooth')
        self.assertEqual(d.percent,55)
        self.assertNotIn('AA',repr(d))
        self.battery(IsPresent=False)
        self.assertFalse(self.detect().connected)

    def test_invalid_or_unrelated_charge(self):
        self.blue(percent=255)
        self.battery(Model='MX Anywhere 3')
        self.assertIsNone(self.detect().percent)
        self.battery(Type=6)
        self.assertIsNone(self.detect().percent)
        self.battery(Type=2,PowerSupply=True)
        self.assertIsNone(self.detect().percent)
        self.battery(Percentage=-1)
        self.assertIsNone(self.detect().percent)

    def test_sysfs_charging(self):
        self.mouse('Logitech M750')
        self.store('class/power_supply/hidpp_battery_5',dict(model_name='M750',capacity=42,online=1))
        d = self.detect()
        self.assertEqual((d.model,d.connection,d.percent),(m.MODEL,'USB',42))


if __name__ == '__main__':
    unittest.main()
