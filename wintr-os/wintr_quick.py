#!/usr/bin/python3 -I
"""Wintr OS quick launch. Local calculator, unit conversion and desktop search."""
from dataclasses import dataclass
from decimal import Decimal, DecimalException, Subnormal, localcontext
import json
import re
import tempfile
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
       'org.wintr.Focus.desktop', 'wintr-boot.desktop', 'wintr-mouse.desktop',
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
    'wintr-boot.desktop': 'винтр история загрузок старт время включения',
    'org.wintr.Focus.desktop': 'винтр фокус таймер помодоро',
    'wintr-mouse.desktop': 'мышь мышка логитек прокрутка чувствительность кнопки игра работа logi signature plus m750 m750l dpi bolt',
}
PANELS = {'wifi':'Wi-Fi', 'display':'Дисплеи', 'power':'Питание', 'network':'Сеть',
          'bluetooth':'Bluetooth', 'sound':'Звук', 'background':'Оформление',
          'keyboard':'Клавиатура', 'mouse':'Мышь', 'notifications':'Уведомления'}
FOLDERS = [('DOWNLOAD','Загрузки','Downloads'), ('DOCUMENTS','Документы','Documents'),
           ('PICTURES','Изображения','Pictures фото'), ('DESKTOP','Рабочий стол','Desktop'),
           ('MUSIC','Музыка','Music'), ('VIDEOS','Видео','Videos')]


# Local arithmetic with a closed grammar. No command or interpreter is invoked.
NUMBER = r'(?:[0-9]+(?:[.,][0-9]+)?|[.,][0-9]+)'
TOKEN = re.compile(NUMBER + r'|[()+*/^%-]')
UNIT = r'(?:°\s*)?[a-zа-яё]+'
CONVERSION = re.compile(
    rf'([+-]?{NUMBER})\s*({UNIT})\s*(?:в|to|->|→|=)\s*({UNIT})', re.I)
UNITS = {}


def unit(category, scale, *aliases):
    for alias in aliases:
        UNITS[alias.casefold()] = (category, Decimal(scale), aliases[0])


for index, (ru, en) in enumerate(zip(('Б','кБ','МБ','ГБ','ТБ','ПБ'), ('B','KB','MB','GB','TB','PB'))):
    unit('bytes', 1000**index, ru, en)
    if index:
        unit('bytes', 1024**index, ru[0]+'иБ', en[0]+'iB')
unit('length', 1, 'м', 'm')
unit('length', 1000, 'км', 'km')
unit('length', '0.01', 'см', 'cm')
unit('length', '0.001', 'мм', 'mm')
unit('length', '1609.344', 'миль', 'mi', 'mile', 'miles', 'миля', 'мили')
unit('length', '0.0254', 'дюйм', 'in', 'inch', 'дюймов', 'дюйма')
unit('length', '0.3048', 'фут', 'ft', 'feet', 'футов')
unit('time', 1, 'с', 's', 'сек')
unit('time', 60, 'мин', 'min')
unit('time', 3600, 'ч', 'h', 'час')
unit('time', 86400, 'дн', 'day', 'сут')
unit('mass', 1, 'г', 'g')
unit('mass', 1000, 'кг', 'kg')
unit('mass', '0.001', 'мг', 'mg')
unit('mass', '453.59237', 'фунт', 'lb', 'lbs')
unit('temp', 1, '°C', '°С', 'C', 'С')
unit('temp', 1, '°F', 'F', '°Ф', 'Ф')
unit('temp', 1, 'K', 'К')


def arithmetic(text):
    tokens = []
    pos = 0
    while pos < len(text):
        if text[pos].isspace():
            pos += 1
            continue
        token = TOKEN.match(text, pos)
        if not token or len(tokens) >= 64 or len(token[0]) > 25:
            raise ValueError('Слишком сложное выражение')
        tokens.append(token[0])
        pos = token.end()
    tokens.append('')
    i = 0

    def parse(priority=0, depth=0):
        nonlocal i
        if depth > 12:
            raise ValueError('Слишком много вложенных операций')
        current = tokens[i]
        i += 1
        if current == '(':
            value = parse(0, depth+1)
            if tokens[i] != ')':
                raise ValueError('Закрой скобку')
            i += 1
        elif current in ('+', '-'):
            value = parse(3, depth+1)
            if current == '-':
                value = -value
        elif current and current[0] in '0123456789.,':
            value = Decimal(current.replace(',', '.'))
        else:
            raise ValueError('Заверши выражение')
        levels = {'+':1, '-':1, '*':2, '/':2, '^':3, '%':4}
        while levels.get(tokens[i], -1) >= priority:
            op = tokens[i]
            i += 1
            if op == '%':
                value /= 100
                continue
            right = parse(levels[op] + (op != '^'), depth+1)
            if op == '+':
                value += right
            elif op == '-':
                value -= right
            elif op == '*':
                value *= right
            elif op == '/':
                if not right:
                    raise ValueError('На ноль делить нельзя')
                value /= right
            else:
                if right != right.to_integral_value() or abs(right) > 12:
                    raise ValueError('Степень должна быть целой от −12 до 12')
                value **= int(right)
        return value

    result = parse()
    if tokens[i]:
        raise ValueError('Проверь выражение')
    return result


def convert_units(value, source, target):
    first = UNITS.get(source.casefold().replace(' ', ''))
    second = UNITS.get(target.casefold().replace(' ', ''))
    if first is None or second is None:
        raise ValueError('Неизвестная единица измерения')
    if first[0] != second[0]:
        raise ValueError('Несовместимые единицы измерения')
    if first[0] == 'temp':
        if first[2] == '°F':
            value = (value-32)*5/9
        elif first[2] == 'K':
            value -= Decimal('273.15')
        if second[2] == '°F':
            value = value*9/5+32
        elif second[2] == 'K':
            value += Decimal('273.15')
    else:
        value = value*first[1]/second[1]
    return value, second[2]


def calculate(query):
    if len(query) > 128:
        return None
    text = query.strip().translate(str.maketrans('×÷−', '*/-'))
    explicit = text.startswith('=')
    if explicit:
        text = text[1:].strip()
    if not text:
        return None
    with localcontext() as ctx:
        ctx.prec, ctx.Emin, ctx.Emax = 28, -96, 96
        ctx.traps[Subnormal] = True
        match = CONVERSION.fullmatch(text)
        suffix = ''
        if match:
            number, src, dest = match.groups()
            if len(number) > 25:
                raise ValueError('Слишком длинное число')
            value, suffix = convert_units(Decimal(number.replace(',', '.')), src, dest)
        elif re.fullmatch(r'[0-9.,()+*/^%\s-]+', text) and (
                explicit or re.search(r'[0-9)]\s*[+*/^%-]', text)):
            value = arithmetic(text)
        else:
            return None
        if value and not -24 <= value.adjusted() <= 32:
            raise ValueError('Результат за пределами диапазона')
        if value != value.to_integral_value():
            ctx.prec = 22
        result = format(value.normalize(), 'f').replace('.', ',') if value else '0'
        return result + (' ' + suffix if suffix else '')


def pin_path():
    root = Path(os.getenv('XDG_CONFIG_HOME') or Path.home()/'.config')
    return root/'wintr/quick-pins.json'


def app_id(row):
    if not isinstance(row.target, Gio.AppInfo):
        return None
    return row.target.get_id()


def read_pins():
    path = pin_path()
    if not path.exists():
        return []
    if not path.is_file() or path.stat().st_size > 32768:
        raise ValueError('Некорректный файл закреплений')
    values = json.loads(path.read_text(encoding='utf-8'))
    if not isinstance(values, list) or not all(isinstance(v, str) for v in values):
        raise ValueError('Некорректный файл закреплений')
    return list(dict.fromkeys(values))


def save_pins(values):
    path = pin_path()
    data = json.dumps(values, ensure_ascii=False, indent=2).encode()
    if len(data) > 32768:
        raise ValueError('Слишком много закреплений')
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        tmp = Path(out.name)
        try:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
            out.close()
            os.replace(tmp, path)
        finally:
            tmp.unlink(missing_ok=True)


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
        try:
            self.pins = read_pins()
        except (ValueError, OSError, RecursionError):
            self.pins = []
        self.set_name('wintr-quick')
        self.set_icon_name('winteros')
        self.set_decorated(False)
        self.set_position(Gtk.WindowPosition.CENTER)
        self.set_default_size(580, 438)
        body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10, border_width=16)
        self.add(body)
        self.search = Gtk.SearchEntry(placeholder_text='Поиск  ·  15 × 2,5  ·  1 ГиБ в МБ  ·  20 °C в °F')
        self.search.set_max_length(256)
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
        query = self.search.get_text()
        self.page = -1
        self.answer = None
        try:
            self.answer = calculate(query)
        except (ValueError, DecimalException) as exc:
            self.result = []
            self.status.set_text(str(exc) if isinstance(exc, ValueError) else 'Проверь числа и операции')
            self.select(0)
            return
        if self.answer is not None:
            self.result = [Entry(self.answer, 'Enter  ·  Скопировать',
                                 Gio.ThemedIcon.new('accessories-calculator'), None)]
            self.status.set_text('Дроби через точку или запятую     Esc  Закрыть')
        else:
            order = {key: i for i, key in enumerate(self.pins)}
            ordered = sorted(self.entries, key=lambda row: order.get(app_id(row), len(order)))
            self.result = matches(ordered, query)
            self.status.set_text('↑ ↓  Выбор   Enter  Открыть   Ctrl+D  Закрепить   Esc  Закрыть'
                                 if self.result else 'Нет совпадений  ·  Попробуй 2,5 × 4 или 1 ГиБ в МБ')
        self.select(0)

    def toggle_pin(self):
        if not self.result:
            return
        key = app_id(self.result[self.index])
        if not key:
            self.status.set_text('Закреплять можно приложения из меню')
            return
        try:
            pins = read_pins()
            adding = key not in pins
            if adding:
                pins.insert(0, key)
            else:
                pins.remove(key)
            save_pins(pins)
        except (OSError, ValueError, RecursionError):
            self.status.set_text('Не удалось сохранить закрепления')
            return
        self.pins = pins
        self.refresh()
        self.select(next((i for i, row in enumerate(self.result) if app_id(row) == key), 0))
        self.status.set_text('Закреплено  ·  Ctrl+D, чтобы убрать' if adding else 'Убрано из закреплённых')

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
                title = ('★  ' if app_id(item) in self.pins else '') + item.title
                line.pack_start(Gtk.Label(label=title,xalign=0,ellipsize=Pango.EllipsizeMode.END),True,True,0)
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
                self.status.set_text(f'{self.index+1} / {len(self.result)}     ↑ ↓   Enter  Открыть   Ctrl+D  Закрепить   Esc  Закрыть')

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
        if (getattr(event, 'state', 0) & Gdk.ModifierType.CONTROL_MASK
                and Gdk.keyval_to_lower(event.keyval) in (Gdk.KEY_d, Gdk.KEY_Cyrillic_ve)):
            self.toggle_pin()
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
            if self.answer is not None:
                clip = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD)
                clip.set_text(self.answer, -1)
                clip.store()
                self.status.set_text('Скопировано в буфер обмена  ·  Esc  Закрыть')
                return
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
