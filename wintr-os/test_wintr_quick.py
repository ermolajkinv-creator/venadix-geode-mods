import os
from pathlib import Path
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import wintr_quick as q


class Search(unittest.TestCase):
    def setUp(self):
        self.items = [q.Entry('Параметры', 'settings', None, None),
                      q.Entry('Mozilla Firefox', 'firefox', None, None),
                      q.Entry('Параметры сети', 'network', None, None)]

    def test_wrong_keyboard(self):
        self.assertIs(q.matches(self.items,'АШКУАЩЧ')[0], self.items[1])
        self.assertIs(q.matches(self.items,'gfhfvtnhs')[0], self.items[0])

    def test_terms_and_empty(self):
        self.assertEqual(q.matches(self.items,'сети параметры'),[self.items[2]])
        self.assertEqual(q.matches(self.items,''),self.items)
        self.assertEqual(q.matches(self.items,'firefox --private-window'),[])

    def test_fixed_target(self):
        target = Mock()
        item = q.Entry('Firefox','firefox',None,target)
        item.launch('context')
        target.launch.assert_called_once_with([], 'context')

    def test_known_directory(self):
        with patch.object(q.Gio.AppInfo,'launch_default_for_uri') as launch:
            q.Entry('Домой','Home',None,Path('/tmp/a b')).launch(None)
            launch.assert_called_once_with('file:///tmp/a%20b',None)


@unittest.skipUnless(os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY'), 'Requires graphical session')
class Window(unittest.TestCase):
    def setUp(self):
        self.entries = [q.Entry(f'App {i}',f'tool{i}',None,Mock()) for i in range(35)]
        self.win = q.Quick(None,self.entries)
        self.addCleanup(self.win.destroy)

    def test_arrow_and_enter(self):
        self.win.key(None,SimpleNamespace(keyval=q.Gdk.KEY_Down))
        self.win.key(None,SimpleNamespace(keyval=q.Gdk.KEY_Page_Down))
        self.assertEqual(self.win.index,8)
        self.win.search.emit('activate')
        self.entries[8].target.launch.assert_called_once()

    def test_search_updates_before_enter(self):
        self.win.search.set_text('tool21')
        self.win.search.emit('activate')
        self.entries[21].target.launch.assert_called_once()

    def test_empty_and_escape(self):
        self.win.search.set_text('unknown; xterm')
        self.win.search.emit('activate')
        self.assertFalse(any(row.target.launch.called for row in self.entries))
        with patch.object(self.win,'destroy') as close:
            self.win.key(None,SimpleNamespace(keyval=q.Gdk.KEY_Escape))
            close.assert_called_once()

    def test_real_catalog_no_launch(self):
        items = q.catalog()
        self.assertTrue(items)
        self.assertTrue(any(row.target==Path.home() for row in items))
        self.assertTrue(all(isinstance(row.target,(Path,q.Gio.AppInfo)) for row in items))
        self.assertFalse(any(row.caption == 'wintr-quick' for row in items))


if __name__ == '__main__':
    unittest.main()
