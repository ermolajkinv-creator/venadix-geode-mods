"""Check the GTK panel with a simulated mouse and a private profile directory."""
import os
from pathlib import Path
import tempfile
import time
import unittest
from unittest.mock import patch
import wintr_mouse as panel
import wintr_mouse_profiles as prefs
from wintr_mouse_detect import MouseStatus


@unittest.skipUnless(os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY'),'graphical session needed')
class MousePanel(unittest.TestCase):
    def setUp(self):
        root=Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.multiple(prefs,STATE=root/'mouse.json',PLUGIN=root/'plugins/mouse.lua',
                                         AUTOSTART=root/'autostart/restore.desktop'))
        self.status=dict(state='ok',message='',battery='89 %',dpi=1600,choices=list(range(400,4001,100)),
                         buttons={'back':['back','forward'],'forward':['back','forward'],
                                  'middle':list(prefs.ACTIONS),'dpi':list(prefs.ACTIONS)},mapped=prefs.IDENTITY.copy())
        self.enterContext(patch.object(panel.detection,'detect',return_value=MouseStatus(bolt=True)))
        self.enterContext(patch.object(panel.hw,'probe',side_effect=lambda:self.status.copy()))
        self.apply=self.enterContext(patch.object(panel.hw,'apply',side_effect=self.set_mouse))
        self.enterContext(patch.object(panel.access,'request',side_effect=AssertionError))
        self.enterContext(patch.object(panel.Gtk,'main_quit'))

    def set_mouse(self,dpi,buttons):
        self.status.update(dpi=dpi,mapped=buttons.copy())
        return self.status.copy()

    def open(self,profile=None):
        self.win=panel.Panel(profile)
        self.addCleanup(self.win.destroy)
        self.idle()

    def idle(self):
        limit=time.monotonic()+3
        while self.win.busy:
            self.assertLess(time.monotonic(),limit)
            panel.GLib.MainContext.default().iteration(False)
            time.sleep(.002)

    def test_select_apply_and_reset(self):
        self.open()
        self.assertIn('Bolt',self.win.connection.get_text())
        self.assertEqual(self.win.sensor.get_text(),'1600')
        self.assertEqual(self.win.battery.get_text(),'89 %')
        self.win.tabs['game'].clicked()
        self.assertEqual(self.win.capture()['dpi'],800)
        self.apply.assert_not_called()
        self.win.combos['forward'].set_active_id('back')
        self.win.save.clicked()
        self.idle()
        self.assertEqual(self.status['dpi'],800)
        self.assertEqual(self.status['mapped']['forward'],'back')
        self.assertEqual(prefs.load()['active'],'game')
        self.win.reset.clicked()
        self.assertEqual(self.win.capture(),prefs.preset('work'))
        self.assertEqual(self.status['dpi'],800)
        self.win.save.clicked()
        self.idle()
        self.assertEqual(self.status['dpi'],1600)
        self.assertEqual(self.status['mapped'],prefs.IDENTITY)

    def test_desktop_game_action(self):
        self.open('game')
        self.apply.assert_called_once_with(800,prefs.IDENTITY)
        self.assertEqual(prefs.load()['original'],prefs.preset('work'))

    def test_custom_software_and_picker(self):
        self.open()
        self.win.tabs['custom'].clicked()
        self.win.slider.set_value(28)
        self.win.combos['back'].set_active_id('middle')
        self.win.smooth.set_active(False)
        self.win.restore.set_active(True)
        self.win.save.clicked()
        self.idle()
        self.assertEqual(self.status['dpi'],3200)
        self.assertEqual(self.status['mapped'],prefs.IDENTITY)
        self.assertIn("local back = 'middle'",prefs.PLUGIN.read_text())
        self.assertIn("local smooth = false",prefs.PLUGIN.read_text())
        self.assertTrue(prefs.AUTOSTART.exists())
        self.win.tabs['work'].clicked()
        self.win.tabs['custom'].clicked()
        self.assertEqual(self.win.capture()['dpi'],3200)

    def test_offline_no_hardware_and_permission_prompt(self):
        self.status.update(state='access',battery='',dpi=None,choices=[],buttons={},mapped={},message='Нужен доступ')
        self.open()
        self.assertTrue(self.win.access.get_visible())
        self.assertEqual(self.win.battery.get_text(),'Нет данных')
        self.win.tabs['game'].clicked()
        self.win.slider.set_value(12)
        self.win.save.clicked()
        self.idle()
        self.apply.assert_not_called()
        self.assertEqual(prefs.load()['profiles']['game']['dpi'],1600)
        self.assertIsNone(prefs.load()['original'])
