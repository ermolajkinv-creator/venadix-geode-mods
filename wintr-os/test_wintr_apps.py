"""Integration with installed Wintr OS 1.0 GTK handlers without launching any applications."""
import tempfile
import time
import unittest
from pathlib import Path
from unittest.mock import patch

import wintr_apps as w


class TestApps(unittest.TestCase):
    def test_title_and_command_separation(self):
        with tempfile.TemporaryDirectory() as root, patch.object(w.bridge, 'APPS', Path(root)):
            entry = Path(root)/'waydroid.com.test.desktop'
            entry.write_text('[Desktop Entry]\nName=Calendar\nName[ru]=Календарь\nExec=invalid command\n')
            self.assertEqual(w.inventory('lsa')[0][:2], ('com.test', 'Календарь'))
            entry.write_text('broken')
            self.assertEqual(w.inventory('lsa')[0][:2], ('com.test', 'com.test'))

    def setUp(self):
        self.enterContext(patch.object(w.Gtk, 'main_quit'))

    def make(self, mode, entries):
        self.enterContext(patch.object(w, 'inventory', return_value=entries))
        widget = w.FastLauncher(mode, w.bridge.arguments(mode, ['--gui', '--']))
        self.addCleanup(widget.destroy)
        start = time.monotonic()
        while not widget.reload.get_sensitive():
            self.assertLess(time.monotonic() - start, 3)
            w.GLib.MainContext.default().iteration(False)
            time.sleep(.002)
        return widget

    def test_paged_search(self):
        entries = [(f'com.test{i}', f'App {i}', f'программа {i} com.test{i}') for i in range(1000)]
        widget = self.make('lsa', entries)
        self.assertEqual(widget.shown, w.PAGE)
        widget.more.clicked()
        self.assertEqual(widget.shown, 2*w.PAGE)
        with patch.object(widget, 'run') as launch:
            widget.search.set_text('тест')
            widget.open_first()
            launch.assert_not_called()
            widget.search.set_text('ПРОГРАММА com.test997')
            widget.open_first()
            launch.assert_called_once_with('--launch','com.test997')

    def test_windows_profile(self):
        widget = self.make('lsw', [('a'*64, 'Office · home', 'office · home')])
        widget.profiles.get_child().set_text('--wrong')
        widget.run('--folder')
        self.assertIn('профиля', widget.state.get_text())
        widget.profiles.get_child().set_text('main')
        with patch.object(widget, 'dispatch') as dispatch:
            widget.search.set_text('Office home')
            widget.open_first()
            self.assertEqual(dispatch.call_args.args[0].shortcut, 'a'*64)

    def test_direct_open_skips_scanning_and_preserves_dispatch(self):
        args = w.bridge.arguments('lsa', ['--gui', '--', 'sample.apk'])
        # Other GTK windows can still enqueue callbacks from worker threads.
        with patch.object(w.ui, 'GLib') as glib, patch.object(w, 'inventory') as scan:
            widget = w.FastLauncher('lsa', args)
            self.addCleanup(widget.destroy)
            scan.assert_not_called()
            self.assertFalse(widget.ready)
            glib.idle_add.assert_called_once_with(widget.dispatch, args)

    def test_stale_response(self):
        win = self.make('lsa', [])
        win.loaded(win.version - 1, [('x', 'X', 'x')], None)
        self.assertEqual(win.entries, [])


if __name__ == '__main__':
    unittest.main()
