#!/usr/bin/python3 -I
"""Searchable LSA/LSW frontend for the Wintr OS 1.0 subsystem handlers."""
from pathlib import Path
import subprocess
import sys
import threading

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, '/usr/local/lib/wintr-subsystems')
import bridge
import launcher_ui as ui
from launcher_ui import GLib, Gtk, Pango

PAGE = 32
IMAGES = ('.gsi','.img','.iso','.raw','.qcow2','.xz','.gz','.zip','.simg','.zst','.bz2')


def image_request(args):
    if args and args[0] == '--images':
        return args[1:]
    positional = [a for a in args if a not in ('--gui','--')]
    if len(positional)==1 and positional[0].lower().endswith(IMAGES) and not positional[0].startswith('--'):
        return positional
    return None


def supports_images():
    return (HERE/'lsa_images.py').is_file()


def android_title(key):
    # Display metadata only. The original handler validates and runs the package ID.
    if not bridge.PACKAGE.fullmatch(key):
        return key
    path = bridge.APPS / f'waydroid.{key}.desktop'
    try:
        if path.is_symlink() or not path.is_file() or path.stat().st_size > 65536:
            return key
        data = GLib.KeyFile()
        data.load_from_file(str(path), GLib.KeyFileFlags.KEEP_TRANSLATIONS)
        for locale in ('ru', None):
            try:
                title = bridge.clean(data.get_locale_string('Desktop Entry', 'Name', locale)).strip()
            except GLib.Error:
                continue
            if title:
                return title[:120]
    except (OSError, GLib.Error, UnicodeError):
        pass
    return key


def inventory(mode):
    rows = []
    for key, name in bridge.list_apps(mode):
        title = android_title(key) if mode == 'lsa' else name
        rows.append((key, title, (title + ' ' + key).casefold()))
    return sorted(rows, key=lambda row: row[1].casefold())


class FastLauncher(ui.Launcher):
    def __init__(self, mode, args):
        self.version = 0
        self.entries = []
        self.ready = False
        super().__init__(mode, args)
        if not self.windows and not self.direct and supports_images():
            action = ui.button('Образы Android   ·   GSI, IMG и ISO', self.show_images)
            action.set_tooltip_text('Проверить образ или открыть его в отдельной виртуальной машине')
            self.controls.pack_start(action, False, False, 0)
            self.controls.reorder_child(action, 2)
            self.state.set_text('Перетащи APK или образ в это окно.')
            self.set_default_size(580, 565)
        self.connect('destroy', self.closed)

    def show_images(self, *files):
        try:
            subprocess.Popen(['/usr/bin/python3','-I',str(HERE/'wintr_apps.py'),
                              'lsa','--images',*files], start_new_session=True)
        except OSError as exc:
            self.state.set_text(str(exc))

    def closed(self, *_):
        self.version += 1

    def add_search(self):
        line = ui.box(6, True)
        self.search = Gtk.SearchEntry()
        self.search.set_placeholder_text('Программа или профиль Wine' if self.windows else
                                         'Название или пакет Android')
        self.search.connect('search-changed', self.filter_rows)
        self.search.connect('activate', self.open_first)
        line.pack_start(self.search, True, True, 0)
        self.reload = ui.button('Обновить', self.refresh)
        line.pack_start(self.reload, False, False, 0)
        self.controls.pack_start(line, False, False, 0)
        self.controls.reorder_child(line, len(self.controls.get_children()) - 2)
        self.count = ui.label('')
        self.links.pack_start(self.count, False, False, 0)
        self.ready = True

    def refresh(self):
        # Called from the system Launcher's constructor as well as after each action.
        if self.direct:
            return
        if not self.ready:
            self.add_search()
        self.version += 1
        version = self.version
        self.reload.set_sensitive(False)
        self.count.set_text('Чтение ярлыков…')

        def worker():
            try:
                result = inventory(self.mode)
            except Exception as exc:
                GLib.idle_add(self.loaded, version, [], str(exc))
            else:
                GLib.idle_add(self.loaded, version, result, None)
        threading.Thread(target=worker, daemon=True).start()

    def loaded(self, version, entries, error):
        if version != self.version:
            return False
        self.reload.set_sensitive(True)
        self.entries = entries
        self.filter_rows()
        if error:
            self.count.set_text('Не удалось прочитать список. ' + error)
        return False

    def filter_rows(self, *_):
        if not self.reload.get_sensitive():
            return
        terms = self.search.get_text().casefold().split()
        self.matches = [row for row in self.entries if all(term in row[2] for term in terms)]
        for child in self.links.get_children():
            if child is not self.count:
                child.destroy()
        self.shown = 0
        self.more = None
        self.append_page()

    def append_page(self):
        if self.more is not None:
            self.more.destroy()
            self.more = None
        for key, title, _ in self.matches[self.shown:self.shown + PAGE]:
            row = ui.box(8, True)
            text = title if self.windows or title == key else title + '  ·  ' + key
            action = '--shortcut' if self.windows else '--launch'
            launch = ui.button(text, lambda k=key: self.run(action, k))
            launch.get_child().set_ellipsize(Pango.EllipsizeMode.END)
            launch.get_child().set_max_width_chars(38)
            launch.set_tooltip_text(text)
            row.pack_start(launch, True, True, 0)
            if self.windows:
                remove = ui.button('Убрать', lambda k=key: self.run('--unpin', k))
                remove.set_tooltip_text('Убрать ярлык, сохранив саму программу')
                row.pack_start(remove, False, False, 0)
            self.links.pack_start(row, False, False, 0)
            self.shown += 1
        if self.shown < len(self.matches):
            self.more = ui.button('Показать ещё', self.append_page)
            self.links.pack_start(self.more, False, False, 0)
        if not self.entries:
            message = 'Здесь появятся закреплённые EXE.' if self.windows else 'Здесь появятся приложения Android.'
        elif not self.matches:
            message = 'Нет совпадений. Попробуй другую часть названия.'
        else:
            message = f'Показано {self.shown} из {len(self.matches)}'
        self.count.set_text(message)
        self.links.show_all()

    def open_first(self, *_):
        if not self.reload.get_sensitive() or self.busy:
            return
        # SearchEntry emits search-changed after a delay. Use the actual query now.
        self.filter_rows()
        if len(self.matches) == 1:
            self.run('--shortcut' if self.windows else '--launch', self.matches[0][0])

    def run(self, *args):
        if (not self.windows and not self.busy and supports_images() and
                len(args)==2 and args[0]=='--' and args[1].lower().endswith(IMAGES)):
            self.show_images(args[1])
            return
        if self.windows:
            try:
                bridge.prefix(self.profiles.get_child().get_text().strip())
            except ValueError as exc:
                self.state.set_text(str(exc))
                return
        super().run(*args)


if __name__ == '__main__':
    if len(sys.argv) < 2 or sys.argv[1] not in ('lsa', 'lsw'):
        sys.exit('Укажи lsa или lsw.')
    request = image_request(sys.argv[2:]) if sys.argv[1]=='lsa' else None
    if request is not None and supports_images():
        bridge.require_user()
        import lsa_images
        sys.exit(lsa_images.main(request))
    ui.Launcher = FastLauncher
    sys.exit(bridge.main(sys.argv[1], sys.argv[2:]))
