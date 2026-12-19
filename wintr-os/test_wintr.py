"""Run with /usr/bin/python3 -m unittest -v test_wintr on Wintr OS."""
import os
from pathlib import Path
import tempfile
import time
import unittest
from unittest.mock import patch, Mock

import wintr_info as info


class DataTests(unittest.TestCase):
    def test_cpu_ignores_guest_and_counter_reset(self):
        self.assertEqual(info.processor('cpu  1 2 3 4 5 6 7 8 9 10'), (36, 9))
        self.assertEqual(info.utilization((100, 25), (120, 35)), 0.5)
        self.assertIsNone(info.utilization((100, 20), (100, 20)))

    def test_network_interfaces(self):
        net = info.network('lo: 12 0 0 0 0 0 0 0 13\nwlan0: 123 0 0 0 0 0 0 0 5')
        self.assertEqual(net, {'wlan0': (123, 5)})
        self.assertEqual(info.rates({'wlan0': (121, 33)}, net, 2), {'wlan0': (1, 0)})
        self.assertEqual(info.rates({}, net, 2), {})

    def test_memory_without_swap(self):
        ram, swap = info.memory('MemTotal: 20 kB\nMemAvailable: 4 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB')
        self.assertEqual(ram, (16384, 20480))
        self.assertEqual(swap, (0, 0))

    def test_common_efi_is_not_root(self):
        part = dict(name='p1', efi=True, root=False, partuuid='A1', label='', partlabel='',
                    type='part', size_bytes=1, fstype='vfat', mountpoints=[])
        root = dict(part, name='p7', root=True, efi=False, partuuid='B1')
        entry = dict(name='First', id='0001', partuuid='a1', current=True)
        boot, rows = info.inventory(dict(devices=[part, root],
                                         firmware=[entry,dict(entry, current=False, id='0002',name='Second')]))
        self.assertIn('First', boot)
        self.assertEqual(len(rows[0][-1]), 2)
        self.assertEqual(rows[1][4], 'Текущая система')
        self.assertFalse(rows[1][-1])

    def test_packages(self):
        self.assertEqual(info.changes({'a':'1','b':'2','c':'3'}, {'a':'1','b':'3','d':'2'}),
                         [('b','2','3','Изменён'),('c','3','—','Удалён'),('d','—','2','Добавлен')])
        with patch.object(info, 'run', return_value='pahole 1:1-1 -> 1:1-2\n'):
            self.assertEqual(info.updates()[0][2], '1:1-2')
        with patch.object(info.subprocess, 'run', return_value=Mock(returncode=2)):
            self.assertEqual(info.updates(), [])
        with patch.object(info, 'run', return_value='broken'):
            with self.assertRaises(ValueError):
                info.updates()

    def test_inventory_accepts_only_app_ids(self):
        with patch.object(info,'run',side_effect=['--home\tbad\ncom.foo\tgood\n','ok']):
            self.assertEqual(info.subsystem('lsa'), ('ok', [('com.foo','good')]))
        with patch.object(info,'run',side_effect=['bad\ttitle\n','ok']):
            self.assertEqual(info.subsystem('lsw'), ('ok', []))

    def test_live_includes_pillow_once(self):
        from build_iso import live_profile
        required = ('libyuv', 'libavif', 'libraqm', 'python-packaging', 'python-pillow')
        core = ''.join(f'{name}-1.pkg.tar.zst\n' for name in required).encode()
        with self.assertRaises(ValueError):
            live_profile(b'', core.splitlines(keepends=True)[0])
        base = b'wine-1.pkg.tar.zst\n'
        fixed = live_profile(base, core)
        self.assertEqual(fixed, base + core)
        self.assertEqual(live_profile(fixed, core), fixed)

    def test_iso_builder_keeps_existing_files(self):
        from build_iso import build
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'test.iso'
            path.write_bytes(b'keep')
            with self.assertRaises(ValueError):
                build(path, path)
            self.assertEqual(path.read_bytes(), b'keep')
            with self.assertRaises(ValueError):
                build(path, path.parent/'another.iso')

    def test_corrupt_names(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'names'
            path.write_text('{"a": 5}')
            with self.assertRaises(ValueError):
                info.mapping(path)


@unittest.skipUnless(Path('/etc/wintr-profile').exists() and
                     (os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY')), 'Requires Wintr OS desktop')
class WindowTests(unittest.TestCase):
    def setUp(self):
        import wintrctrl
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        home = self.temp.name
        self.enterContext(patch.dict(os.environ, HOME=home, XDG_CONFIG_HOME=home, XDG_STATE_HOME=home))
        self.win = wintrctrl.build()
        self.d = self.win.dashboard
        self.enterContext(patch.object(wintrctrl.Gtk, 'main_quit'))
        self.addCleanup(self.win.destroy)

    def wait(self, widget):
        from gi.repository import GLib
        start = time.monotonic()
        while not widget.get_sensitive():
            self.assertLess(time.monotonic()-start, 10)
            GLib.MainContext.default().iteration(False)
            time.sleep(.005)

    def test_title_and_tabs(self):
        self.assertEqual(self.win.get_title(), 'WintrCtrl')
        self.assertEqual(self.win.get_child().get_n_pages(), 5)
        self.assertEqual(len(self.d.stack.get_children()), 5)

    def test_android_image_action(self):
        import wintr_dashboard as dash
        import wintrctrl
        with patch.object(dash,'image_launcher',return_value=('/usr/local/bin/lsa',)), patch.object(dash.Dashboard,'refresh_apps'):
            win = wintrctrl.build('apps')
            self.addCleanup(win.destroy)
            rows = win.dashboard.actions.get_children()
            images = next(r.action for r in rows if r.action.title=='Образы Android')
            self.assertEqual(images.command,('/usr/local/bin/lsa','--images'))

    def test_alias_saved_and_removed(self):
        d = self.d
        d.prior = ''
        d.render_disks(('no efi', [('p7','root','btrfs','80','Текущая система','abc',[])]))
        d.set_name('abc','Мой диск')
        self.assertEqual(info.mapping(d.names_file)['abc'],'Мой диск')
        d.set_name('abc','')
        self.assertEqual(info.mapping(d.names_file),{})

    def test_shortcut_star(self):
        d = self.d
        row = d.actions.get_children()[-1]
        star = row.get_child().get_children()[0]
        with patch.object(self.win,'launch_action') as launch:
            star.clicked()
            self.assertIn(row.action.title, info.mapping(d.fav_file))
            self.assertEqual(row.get_index(),0)
            star.clicked()
            self.assertEqual(info.mapping(d.fav_file),{})
            launch.assert_not_called()

    def test_subsystem_dispatch(self):
        d = self.d
        d.app_model.append(['Android','App','com.test'])
        d.app_view.get_selection().select_path(0)
        with patch.object(self.win,'launch_action') as launch:
            d.open_app()
            self.assertEqual(launch.call_args.args[0].command, ('/usr/local/bin/lsa','--gui','--launch','com.test'))

    def test_snapshot_diff_filter_export(self):
        d = self.d
        with patch.object(info, 'packages', side_effect=[{'a':'1','b':'1'}, {'a':'2','c':'3'}]):
            for mode in ('save','diff'):
                d.query(mode)
                self.wait(d.pkg_controls)
        self.assertEqual(len(d.packages), 3)
        dest = Path(self.temp.name)/'out.tsv'
        d.search.set_text('удалён')
        with patch.object(self.win,'choose',return_value=dest):
            d.export_packages()
        self.assertEqual(dest.read_text().splitlines()[1:], ['b\t1\t—\tУдалён'])


if __name__ == '__main__':
    unittest.main()
