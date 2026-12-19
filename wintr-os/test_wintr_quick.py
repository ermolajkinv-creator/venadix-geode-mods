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



class Calculator(unittest.TestCase):
    def test_precedence_and_localized_decimals(self):
        for text, answer in [('1,25 + .75', '2'), ('2+3*4','14'), ('(2+3)×4','20'),
                             ('3^2','9'), ('15 ÷ 4','3,75'), ('−2^2','-4'),
                             ('250*10%', '25'), ('0,1 + 0.2','0,3'), ('=5','5')]:
            with self.subTest(text=text):
                self.assertEqual(q.calculate(text),answer)

    def test_conversion(self):
        for text, answer in [('1 ГиБ в МБ','1073,741824 МБ'), ('1 GiB to MiB','1024 МиБ'),
                             ('1 км → м','1000 м'), ('12,5м в см','1250 см'),
                             ('32°F в °C','0 °C'), ('-40 °С в °F','-40 °F'),
                             ('0 °C в K','273,15 K'), ('2 ч в мин','120 мин'),
                             ('5 kg -> g','5000 г')]:
            with self.subTest(text=text):
                self.assertEqual(q.calculate(text),answer)
        with self.assertRaises(ValueError):
            q.calculate('1 м в кг')

    def test_limits_and_non_math(self):
        for query in ('1/0','9^10000000','1+','1 2+3','9'*30+'+1','('*15+'2+3'+')'*15,'1+'*34+'1'):
            with self.assertRaises((ValueError, q.DecimalException)):
                q.calculate(query)
        for query in ('terminal','firefox --help','1; id','__import__("os")','1 + abc', '1+'*1000):
            self.assertIsNone(q.calculate(query))

    def test_bad_pins(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp, patch.dict(os.environ, XDG_CONFIG_HOME=tmp):
            q.save_pins(['safe.desktop'])
            self.assertEqual(q.read_pins(), ['safe.desktop'])
            self.assertEqual(q.pin_path().stat().st_mode & 0o777, 0o600)
            q.pin_path().write_text('{"exec":"arbitrary"}')
            with self.assertRaises(ValueError):
                q.read_pins()


@unittest.skipUnless(os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY'), 'Requires graphical session')
class NewWindow(unittest.TestCase):
    def setUp(self):
        import tempfile
        config = self.enterContext(tempfile.TemporaryDirectory())
        self.enterContext(patch.dict(os.environ, XDG_CONFIG_HOME=config))
        self.apps = [row for row in q.catalog() if q.app_id(row)][:8]
        if len(self.apps) < 2:
            self.skipTest('Needs two installed applications')
        self.win = q.Quick(None,self.apps)
        self.addCleanup(self.win.destroy)

    def test_pins_persist_and_remove(self):
        self.win.select(1)
        key = q.app_id(self.apps[1])
        self.win.key(None,SimpleNamespace(keyval=q.Gdk.KEY_d,state=q.Gdk.ModifierType.CONTROL_MASK))
        self.assertEqual(q.read_pins(),[key])
        win2 = q.Quick(None,self.apps)
        self.addCleanup(win2.destroy)
        self.assertEqual(q.app_id(win2.result[0]),key)
        win2.key(None,SimpleNamespace(keyval=q.Gdk.KEY_Cyrillic_ve,state=q.Gdk.ModifierType.CONTROL_MASK))
        self.assertEqual(q.read_pins(),[])
        self.assertEqual(win2.result,self.apps)

    def test_copy_only(self):
        with patch.object(q.Gtk.Clipboard,'get') as clipboard, patch.object(q.Entry,'launch') as launch:
            self.win.search.set_text('1,5 км в м')
            self.win.search.emit('activate')
            clipboard.return_value.set_text.assert_called_once_with('1500 м',-1)
            self.win.search.set_text('1/0')
            self.win.search.emit('activate')
            self.assertFalse(self.win.result)
            self.assertEqual(clipboard.return_value.set_text.call_count,1)
            launch.assert_not_called()

    def test_pins_never_inject_commands(self):
        q.save_pins(['not-a-command.desktop','/tmp/no-exec'])
        window = q.Quick(None,self.apps)
        self.addCleanup(window.destroy)
        self.assertEqual(window.result,self.apps)
        window.search.set_text('no-exec')
        self.assertFalse(window.result)


if __name__ == '__main__':
    unittest.main()
