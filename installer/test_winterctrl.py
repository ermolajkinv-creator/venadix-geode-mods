"""Check that WinterCtrl dispatches user selections to the existing WinterOS handlers."""
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

LIB = Path(__file__).resolve().parents[1] / "root/usr/local/lib/winteros"
sys.path.insert(0, str(LIB))
from control_actions import APT, APPLICATIONS, PACKAGES, command_for, terminal_command


def action(catalog, title):
    return next(action for group in catalog.values() for action in group if action.title == title)


class ControlRoutes(unittest.TestCase):
    def test_existing_actions_are_reachable(self):
        for title, expected in {
            "WinterL": ["winterl"], "Скачать и открыть": ["winter-fetch"],
            "Nyarch Assistant": ["winter-ai", "nyarch"], "Экран телефона": ["winter-android", "phone"],
            "Состояние WinterC": ["winterc", "--status"],
            "Подготовить Wine": ["winter-runtime", "wine"],
            "Подготовить Waydroid": ["winter-runtime", "android"],
        }.items():
            self.assertEqual(command_for(action(APPLICATIONS, title)), expected)

    def test_files_are_passed_literally(self):
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp) / 'тест $(echo hi) "1".APK'
            file.touch()
            send = action(APPLICATIONS, "Отправить APK на телефон")
            self.assertEqual(command_for(send, file), ["winter-android", "phone", str(file)])
            with self.assertRaises(ValueError):
                command_for(action(PACKAGES, "Установить файл DEB"), file)

    def test_interactive_package_operations(self):
        install = action(PACKAGES, "Установить пакет")
        self.assertTrue(install.terminal)
        self.assertEqual(command_for(install, "extra/vlc"), [APT, "install", "extra/vlc"])
        for bad in ("--noconfirm", "-y", "vlc; id", ""):
            with self.assertRaises(ValueError):
                command_for(install, bad)
        nix = action(PACKAGES, "Запустить из nixpkgs")
        self.assertEqual(command_for(nix, "hello"), ["nix", "run", "nixpkgs#hello"])
        with self.assertRaises(ValueError):
            command_for(nix, "github:other/repo")
        query = action(PACKAGES, "Найти пакет")
        self.assertEqual(command_for(query, "a b"), [APT, "search", "a b"])

    def test_terminal_uses_argument_vectors(self):
        command = ["winter-deb", "/tmp/file with ' quote.deb"]
        with patch("shutil.which", side_effect=lambda app: app == "kgx"):
            self.assertEqual(terminal_command(command), ["kgx", "--", "winterctrl", "--terminal-run", *command])
        with patch("shutil.which", side_effect=lambda app: app == "kitty"):
            self.assertEqual(terminal_command(command), ["kitty", "--hold", *command])
        with patch("shutil.which", return_value=None), self.assertRaises(ValueError):
            terminal_command(command)


class ControlWindow(unittest.TestCase):
    @unittest.skipUnless(os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"),
                         "Для проверки GTK нужен графический сеанс")
    def test_application_search_and_dispatch(self):
        try:
            from center import Center, Gtk
        except (ImportError, ValueError) as error:
            self.skipTest(str(error))
        if not Gtk.init_check()[0]:
            self.skipTest("GTK не удалось подключиться к дисплею")
        window = Center()
        window.show_all()
        # The real app exits Gtk.main when its window is closed. There is no
        # main loop in this construction/dispatch test.
        with patch.object(Gtk, "main_quit"):
            try:
                book = window.get_child()
                labels = [book.get_tab_label_text(book.get_nth_page(i))
                          for i in range(book.get_n_pages())]
                self.assertEqual(labels, ["Приложения", "Пакеты", "Инструменты", "Рабочие столы"])

                page = book.get_nth_page(0)
                def widgets(widget):
                    yield widget
                    if isinstance(widget, Gtk.Container):
                        for child in widget.get_children():
                            yield from widgets(child)

                search = next(w for w in widgets(page) if isinstance(w, Gtk.SearchEntry))
                rows = next(w for w in widgets(page) if isinstance(w, Gtk.ListBox))
                search.set_text("WinterL")
                rows.invalidate_filter()
                visible = [r for r in rows.get_children() if r.get_child_visible()]
                self.assertLess(len(visible), len(rows.get_children()))
                row = next(r for r in visible if r.action.title == "WinterL")
                with patch("shutil.which", return_value="/usr/local/bin/winterl"), \
                     patch("subprocess.Popen") as popen, patch("center.GLib.timeout_add") as watch:
                    rows.emit("row-activated", row)
                    popen.assert_called_once_with(["winterl"])
                    popen.return_value.poll.return_value = 7
                    watch.call_args.args[1]()
                    self.assertTrue(any("код 7" in w.get_text() for w in widgets(page)
                                        if isinstance(w, Gtk.Label)))

                missing = action(APPLICATIONS, "Скачать и открыть")
                with patch("shutil.which", side_effect=lambda exe: None if exe == "zenity" else exe), \
                     patch.object(window, "notice") as notice:
                    window.launch_action(missing, Mock())
                    self.assertIn("zenity", notice.call_args.args[0])
            finally:
                window.destroy()


if __name__ == "__main__":
    unittest.main()
