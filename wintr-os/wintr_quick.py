#!/usr/bin/python3 -I
"""Wintr OS quick launch. Queries only filter existing application and folder objects."""
from dataclasses import dataclass
import os
from pathlib import Path
import shutil
import gi

gi.require_version('Gtk', '3.0')
gi.require_version('Gdk', '3.0')
from gi.repository import Gdk, Gio, GLib, Gtk, Pango
try:
    from gi.repository import GioUnix
except ImportError:
    GioUnix = Gio

EN = "`qwertyuiop[]asdfghjkl;'zxcvbnm,./"
RU = 'ёйцукенгшщзхъфывапролджэячсмитьбю.'
SWAP = (str.maketrans(EN, RU), str.maketrans(RU, EN))
PIN = ['winter-center.desktop', 'org.gnome.Nautilus.desktop', 'firefox.desktop',
       'org.gnome.Terminal.desktop', 'org.gnome.Settings.desktop', 'lsa.desktop', 'lsw.desktop']
ALIASES = {
    'winter-center.desktop': 'wintrctrl винтр центр управления',
    'org.gnome.Nautilus.desktop': 'проводник файлы папки',
    'org.gnome.Settings.desktop': 'настройки параметры системы settings',
    'org.gnome.Terminal.desktop': 'консоль терминал командная строка',
    'firefox.desktop': 'браузер интернет файрфокс',
    'lsa.desktop': 'android андроид приложения apk',
    'lsw.desktop': 'windows виндовс программы wine exe msi',
    'wintr-disks.desktop': 'диски разделы uefi',
}
PANELS = {'wifi':'Wi-Fi', 'display':'Дисплеи', 'power':'Питание', 'network':'Сеть',
          'bluetooth':'Bluetooth', 'sound':'Звук', 'background':'Оформление',
          'keyboard':'Клавиатура', 'mouse':'Мышь', 'notifications':'Уведомления'}
FOLDERS = [('DOWNLOAD','Загрузки','Downloads'), ('DOCUMENTS','Документы','Documents'),
           ('PICTURES','Изображения','Pictures фото'), ('DESKTOP','Рабочий стол','Desktop'),
           ('MUSIC','Музыка','Music'), ('VIDEOS','Видео','Videos')]


@dataclass
class Entry:
    title: str
    caption: str
    icon: object
    target: object
    keywords: str = ''

    def __post_init__(self):
        self.name = self.title.casefold()
        self.command = self.caption.casefold()
        self.search = ' '.join((self.name, self.command, self.keywords.casefold()))

    def launch(self, context):
        if isinstance(self.target, Path):
            return Gio.AppInfo.launch_default_for_uri(self.target.as_uri(), context)
        return self.target.launch([], context)


def catalog():
    found = {}
    for app in Gio.AppInfo.get_all():
        key = app.get_id()
        if not key or key == 'wintr-quick.desktop' or not app.should_show():
            continue
        command = Path(app.get_executable() or '').name
        tags = ' '.join(app.get_keywords() or []) if hasattr(app, 'get_keywords') else ''
        found[key] = Entry(app.get_display_name(), command, app.get_icon(), app,
                           ' '.join((key.removesuffix('.desktop'), ALIASES.get(key,''), tags)))
    result = [found.pop(key) for key in PIN if key in found]
    folder = Gio.ThemedIcon.new('folder')
    result.append(Entry('Домашняя папка','Home',folder,Path.home(),'домой'))
    for code, title, caption in FOLDERS:
        value = GLib.get_user_special_dir(getattr(GLib.UserDirectory, 'DIRECTORY_' + code))
        if value and Path(value).is_absolute() and Path(value) != Path.home():
            result.append(Entry(title, caption, folder, Path(value)))
    if 'GNOME' in os.getenv('XDG_CURRENT_DESKTOP','').upper() and shutil.which('gnome-control-center'):
        for panel, title in PANELS.items():
            key = 'gnome-' + panel + '-panel.desktop'
            app = GioUnix.DesktopAppInfo.new_from_filename('/usr/share/applications/'+key)
            if app and not app.get_is_hidden():
                found.pop(key, None)
                result.append(Entry(title,'Параметры GNOME',app.get_icon(),app,'settings настройки '+panel))
    return result + sorted(found.values(), key=lambda row: row.name)


def matches(entries, query):
    text = query.casefold().strip()
    if not text:
        return entries
    variants = list(dict.fromkeys([text] + [text.translate(table) for table in SWAP]))
    scores = []
    for i, row in enumerate(entries):
        best = 100
        for alt, phrase in enumerate(variants):
            if not all(word in row.search for word in phrase.split()):
                continue
            if phrase in (row.name, row.command):
                rank = 0
            elif row.name.startswith(phrase) or row.command.startswith(phrase):
                rank = 1
            elif phrase in row.name:
                rank = 2
            else:
                rank = 3
            best = min(best, rank*3+alt)
        if best < 100:
            scores.append((best, i, row))
    return [entry for _, _, entry in sorted(scores)]


CSS = b"""
#wintr-quick, #wintr-quick list {background: #102032; color:#f1f8ff;}
#wintr-quick entry {background:#162e45; color:#f1f8ff; border:1px solid #65dfd2;
                    border-radius:10px; padding:9px 14px; font-size:17px; box-shadow:none;}
#wintr-quick row {border-radius:8px; padding:8px 12px; color:#ecf8ff;}
#wintr-quick row:hover {background:#1b344c;}
#wintr-quick row:selected {background:#21526b; color:#abffed;}
#wintr-quick .muted {color:#b4cadc; font-size:13px;}
#wintr-quick .brand {color:#75ead9; font-size:13px; font-weight:bold;}
"""


class Quick(Gtk.ApplicationWindow):
    def __init__(self, app, entries):
        super().__init__(application=app, title='Wintr · Быстрый запуск')
        self.entries = entries
        self.set_name('wintr-quick')
        self.set_icon_name('winteros')
        self.set_decorated(False)
        self.set_position(Gtk.WindowPosition.CENTER)
        self.set_default_size(580, 438)
        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10, border_width=16)
        self.add(body)
        self.search = Gtk.SearchEntry(placeholder_text='Приложение, команда или папка')
        body.add(self.search)
        self.listing = Gtk.ListBox()
        self.listing.set_activate_on_single_click(True)
        self.listing.set_selection_mode(Gtk.SelectionMode.SINGLE)
        self.listing.connect('row-activated', self.activate_row)
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        scroll.add(self.listing)
        self.scroll = scroll
        body.pack_start(scroll, True, True, 0)
        footer = Gtk.Box(spacing=10)
        brand = Gtk.Label(label='WINTR')
        brand.get_style_context().add_class('brand')
        footer.add(brand)
        self.status = Gtk.Label(xalign=1, ellipsize=Pango.EllipsizeMode.END)
        self.status.get_style_context().add_class('muted')
        footer.pack_start(self.status, True, True, 0)
        body.add(footer)
        scroll.connect("scroll-event", self.wheel)
        self.search.connect('changed', self.refresh)
        self.search.connect('activate', lambda *_: self.activate_row(self.listing,self.listing.get_selected_row()))
        self.connect('key-press-event', self.key)
        self.refresh()

    def refresh(self, *_):
        self.result = matches(self.entries, self.search.get_text())
        self.page = -1
        self.status.set_text('↑ ↓  Выбор      Enter  Открыть      Esc  Закрыть' if self.result else 'Ничего не найдено')
        self.select(0)

    def select(self, index):
        self.index = max(0, min(index, len(self.result)-1))
        page = self.index // 7
        if self.page != page:
            self.page = page
            for row in self.listing.get_children():
                row.destroy()
            for item in self.result[page*7:page*7+7]:
                line = Gtk.Box(spacing=14)
                icon = item.icon or Gio.ThemedIcon.new('application-x-executable')
                line.add(Gtk.Image.new_from_gicon(icon, Gtk.IconSize.LARGE_TOOLBAR))
                line.pack_start(Gtk.Label(label=item.title,xalign=0,ellipsize=Pango.EllipsizeMode.END),True,True,0)
                caption = Gtk.Label(label=item.caption,max_width_chars=24,ellipsize=Pango.EllipsizeMode.END)
                caption.get_style_context().add_class('muted')
                line.add(caption)
                self.listing.add(line)
                line.get_parent().item = item
            self.listing.show_all()
        if self.result:
            row = self.listing.get_row_at_index(self.index % 7)
            self.listing.select_row(row)
            area = row.get_allocation()
            if area.height > 1:
                self.scroll.get_vadjustment().clamp_page(area.y, area.y+area.height)
            if len(self.result)>7:
                self.status.set_text(f'{self.index+1} / {len(self.result)}     ↑ ↓  Выбор      Enter  Открыть      Esc  Закрыть')

    def wheel(self, _, event):
        if event.direction == Gdk.ScrollDirection.SMOOTH:
            _, _, dy = event.get_scroll_deltas()
        else:
            dy = {Gdk.ScrollDirection.DOWN:1, Gdk.ScrollDirection.UP:-1}.get(event.direction, 0)
        if dy:
            self.select(self.index + (1 if dy > 0 else -1))
        return True

    def key(self, _, event):
        if event.keyval == Gdk.KEY_Escape:
            self.destroy()
            return True
        step = {Gdk.KEY_Up:-1, Gdk.KEY_Down:1, Gdk.KEY_Page_Up:-7, Gdk.KEY_Page_Down:7}.get(event.keyval)
        if step:
            self.select(self.index + step)
            return True
        return False

    def activate_row(self, _, row):
        if row is None:
            return
        try:
            context = self.get_display().get_app_launch_context()
            context.set_timestamp(Gtk.get_current_event_time())
            if row.item.launch(context):
                self.destroy()
                return
            self.status.set_text('Программа не запустилась')
        except (GLib.Error, OSError) as exc:
            self.status.set_text(str(exc))


def show(app):
    window = app.get_active_window()
    if not window:
        window = Quick(app, catalog())
        window.show_all()
    window.present()
    window.search.grab_focus()


if __name__ == '__main__':
    app = Gtk.Application(application_id='org.wintr.Quick')
    app.connect('activate', show)
    css = Gtk.CssProvider()
    css.load_from_data(CSS)
    Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(),css,Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
    raise SystemExit(app.run())
