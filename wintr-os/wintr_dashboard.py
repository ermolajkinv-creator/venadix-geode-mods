"""WintrCtrl overview, storage, package history and shortcuts (GTK 3)."""
from collections import deque
import json
import os
from pathlib import Path
import platform
import threading
import time

import gi
gi.require_version('Gtk', '3.0')
gi.require_version('Gdk', '3.0')
from gi.repository import Gdk, GLib, Gtk, Pango

from control_actions import Action, APPLICATIONS, PACKAGES
from maintenance import atomic_write, config_dir
import wintr_info as info

STYLE = b"""
#wintr-overview .hero {
 background-image: linear-gradient(110deg, #10243d, #154666);
 border-radius: 12px; padding: 16px 20px;
}
#wintr-overview .hero label { color:#f2faff; }
#wintr-overview .hero .muted { color:#bedbea; }
#wintr-overview .hero .cyan { color:#65ebdf; }
#wintr-overview .hero .sky { color:#83c5ff; }
#wintr-overview .title { font-size: 19px; font-weight: bold; }
#wintr-overview .stat { font-size: 17px; font-weight: bold; }
#wintr-overview .section { font-weight: bold; }
#wintr-overview .card { border:1px solid alpha(currentColor,0.16); border-radius:10px; padding:12px; }
#wintr-overview .card progressbar trough, #wintr-overview .card progressbar progress {
 min-height:6px; border-radius:6px;
}
#wintr-overview .card progressbar progress { background:#188aae; }
#wintr-overview .card progressbar.low progress { background:#d47829; }
"""


def image_launcher():
    data = Path(os.getenv('XDG_DATA_HOME') or Path.home()/'.local/share')
    for lib in (data/'wintr-desktop', Path('/usr/local/lib/wintr-desktop')):
        if lib.is_absolute() and all((lib/file).is_file() for file in ('wintr_apps.py','lsa_images.py')):
            return ('/usr/bin/python3','-I',str(lib/'wintr_apps.py'),'lsa')
    return ()


def mouse_launcher():
    data = Path(os.getenv('XDG_DATA_HOME') or Path.home()/'.local/share')
    for lib in (data/'wintr-desktop',Path('/usr/local/lib/wintr-desktop')):
        if lib.is_absolute() and (lib/'wintr_mouse.py').is_file():
            return ('/usr/bin/python3','-I',str(lib/'wintr_mouse.py'))
    return ()


def box(vertical=False, spacing=8, style=None):
    item = Gtk.Box(orientation=Gtk.Orientation.VERTICAL if vertical else Gtk.Orientation.HORIZONTAL,
                   spacing=spacing)
    if style:
        item.get_style_context().add_class(style)
    return item


def label(text='', classes='', wrap=False):
    item = Gtk.Label(label=text, xalign=0, wrap=wrap)
    if wrap:
        item.set_line_wrap_mode(Pango.WrapMode.WORD_CHAR)
        item.set_max_width_chars(70)
    for name in classes.split():
        item.get_style_context().add_class(name)
    return item


def button(text, fn):
    item = Gtk.Button(label=text)
    item.connect('clicked', lambda _: fn())
    return item


def scroll(child):
    panel = Gtk.ScrolledWindow()
    panel.set_policy(Gtk.PolicyType.AUTOMATIC, Gtk.PolicyType.AUTOMATIC)
    panel.add(child)
    return panel


def table(model, columns):
    view = Gtk.TreeView(model=model)
    for index, (name, width) in enumerate(columns):
        cell = Gtk.CellRendererText(xpad=7, ypad=6, ellipsize=Pango.EllipsizeMode.END)
        col = Gtk.TreeViewColumn(name, cell, text=index)
        col.set_min_width(width)
        col.set_expand(index != 2 or len(columns) == 4)
        col.set_resizable(True)
        view.append_column(col)
    return view


def save(path, values):
    atomic_write(path, json.dumps(values, ensure_ascii=False, sort_keys=True, indent=2).encode())


def speed(n):
    for unit in ('Б', 'КиБ', 'МиБ', 'ГиБ'):
        if n < 1024:
            break
        n /= 1024
    return f'{n:.1f} {unit}/с'


def chart(area, cr, points):
    w, h = area.get_allocated_width(), area.get_allocated_height()
    cr.set_line_width(1)
    cr.set_source_rgba(0.7, 0.9, 1, 0.15)
    for i in range(5):
        cr.move_to(0, i*h/4)
        cr.line_to(w, i*h/4)
    cr.stroke()
    for col, rgb in enumerate(((0.4, 0.92, 0.87), (0.51, 0.77, 1))):
        cr.set_source_rgb(*rgb)
        cr.set_line_width(2)
        for i, point in enumerate(points):
            x = w * (1 - (len(points)-1-i)/(points.maxlen-1))
            y = 2 + (h-4) * (1-point[col])
            if not i:
                cr.move_to(x, y)
            cr.line_to(x, y)
        cr.stroke()
        if points:
            cr.arc(w-2, y, 2, 0, 6.29)
            cr.fill()


class Dashboard:
    def __init__(self, win):
        self.win = win
        self.alive = True
        self.folder = config_dir()/'wintr'
        state = Path(os.environ.get('XDG_STATE_HOME') or Path.home()/'.local/state')
        self.reference = state/'wintr/packages.json'
        self.page = box(True, 12)
        self.page.set_name('wintr-overview')
        self.page.set_border_width(12)
        self.provider = Gtk.CssProvider()
        self.provider.load_from_data(STYLE)
        Gtk.StyleContext.add_provider_for_screen(win.get_screen(), self.provider,
                                                 Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        self.stack = Gtk.Stack()
        self.stack.set_homogeneous(False)
        switcher = Gtk.StackSwitcher(stack=self.stack, halign=Gtk.Align.CENTER)
        self.page.add(switcher)
        self.page.pack_start(self.stack, True, True, 0)
        self.status = label('', 'dim-label', wrap=True)
        self.page.add(self.status)
        self.first_disks = True
        self.first_monitor = True
        self.monitor_page()
        self.disk_page()
        self.package_page()
        self.first_apps = True
        self.subsystem_page()
        self.shortcuts_page()
        self.page.connect('map', self.on_map)
        self.page.connect('unmap', self.on_unmap)
        self.page.connect('destroy', self.close)
        self.timer = None
        self.stack.connect('notify::visible-child-name', self.change_page)

    def close(self, *_):
        self.alive = False
        self.on_unmap()
        Gtk.StyleContext.remove_provider_for_screen(self.win.get_screen(), self.provider)

    def on_map(self, *_):
        if self.timer is None:
            self.tick()
            self.timer = GLib.timeout_add_seconds(2, self.tick)

    def on_unmap(self, *_):
        if self.timer is not None:
            GLib.source_remove(self.timer)
            self.timer = None
        self.last = None
        self.points.clear()

    def change_page(self, *_):
        name = self.stack.get_visible_child_name()
        if name == 'apps' and self.first_apps:
            self.first_apps = False
            self.refresh_apps()
        if name == 'disks' and self.first_disks:
            self.first_disks = False
            self.reload_disks()
        if name == 'monitor':
            self.tick()
        else:
            self.last = None
            self.points.clear()

    def job(self, task, done, failed, control=None):
        if control is not None:
            control.set_sensitive(False)

        def finish(callback, result):
            if self.alive:
                if control is not None:
                    control.set_sensitive(True)
                callback(result)
            return GLib.SOURCE_REMOVE

        def worker():
            try:
                result = task()
            except Exception as exc:
                GLib.idle_add(finish, failed, str(exc))
            else:
                GLib.idle_add(finish, done, result)
        threading.Thread(target=worker, daemon=True).start()

    def monitor_page(self):
        page = box(True, 12)
        self.stack.add_titled(scroll(page), 'monitor', 'Система')
        hero = box(True, 9, 'hero')
        page.add(hero)
        header = box()
        try:
            self.os_name = platform.freedesktop_os_release().get('PRETTY_NAME', 'Linux')
        except OSError:
            self.os_name = 'Linux'
        header.pack_start(label(self.os_name, 'title'), True, True, 0)
        self.uptime = label('', 'muted')
        header.add(self.uptime)
        hero.add(header)
        session = '  ·  '.join(filter(None, (platform.release(), os.getenv('XDG_CURRENT_DESKTOP'),
                                             os.getenv('XDG_SESSION_TYPE'))))
        hero.add(label(session, 'muted', True))
        stats = box(spacing=22)
        self.cpu = label('ЦП  …', 'stat cyan')
        self.ram = label('Память  …', 'stat sky')
        stats.add(self.cpu)
        stats.pack_start(self.ram, True, True, 0)
        self.time_label = label('Последняя минута', 'muted')
        stats.add(self.time_label)
        hero.add(stats)
        self.points = deque(maxlen=31)
        self.plot = Gtk.DrawingArea(height_request=80)
        try:
            gi.require_foreign('cairo')
        except ImportError:
            self.time_label.set_text('')
        else:
            self.plot.connect('draw', chart, self.points)
            hero.add(self.plot)
        self.temps = label('', 'muted', True)
        hero.add(self.temps)
        grid = Gtk.Grid(column_homogeneous=True, column_spacing=12, row_spacing=10)
        page.add(grid)
        self.metrics = {}
        for i, (name, title) in enumerate((('disk','Системный раздел'), ('swap','Подкачка'),
                                           ('power','Питание'), ('net','Сеть'))):
            card = box(True, 6, 'card')
            card.add(label(title, 'section'))
            value = label('…', wrap=True)
            card.add(value)
            bar = Gtk.ProgressBar() if i < 2 else None
            if bar is not None:
                card.add(bar)
            self.metrics[name] = value, bar
            grid.attach(card, i%2, i//2, 1, 1)
        self.hardware = label('Чтение сведений об оборудовании…', 'dim-label', True)
        page.add(self.hardware)
        bottom = box()
        self.pause = Gtk.ToggleButton(label='Пауза')
        self.pause.connect('toggled', self.pause_changed)
        bottom.add(self.pause)
        bottom.pack_end(button('Копировать сводку', self.copy_info), False, False, 0)
        page.add(bottom)
        self.last = None
        self.loading = False

    def pause_changed(self, *_):
        self.last = None
        if not self.pause.get_active():
            self.points.clear()
        self.pause.set_label('Продолжить' if self.pause.get_active() else 'Пауза')
        self.tick()

    def tick(self):
        if not self.loading and self.stack.get_visible_child_name() == 'monitor' and not self.pause.get_active():
            if self.first_monitor:
                self.first_monitor = False
                self.job(info.hardware, self.hardware.set_text, self.hardware.set_text)
            self.loading = True
            self.job(info.sample, self.display, self.sample_error)
        return GLib.SOURCE_CONTINUE

    def sample_error(self, message):
        self.loading = False
        self.temps.set_text('Данные недоступны. ' + message)

    def display(self, data):
        self.loading = False
        if self.pause.get_active() or self.stack.get_visible_child_name() != 'monitor':
            return
        previous, self.last = self.last, data
        sec = data['uptime']
        self.uptime.set_text(f"В работе  {sec//86400} д  {sec//3600%24} ч  {sec//60%60} мин")
        used, total = data['ram']
        self.ram.set_text(f'Память  {used/info.GIB:.1f} / {total/info.GIB:.1f} ГиБ')
        if previous:
            cpu = info.utilization(previous['cpu'], data['cpu'])
            if cpu is not None:
                self.cpu.set_text(f'ЦП  {cpu:.0%}')
                self.points.append((cpu, used/max(1, total)))
                self.plot.queue_draw()
            rates = info.rates(previous['net'], data['net'], data['timestamp']-previous['timestamp'])
            active = sorted(rates, key=lambda n: sum(rates[n]), reverse=True)
            text = '\n'.join(f'{name}   ↓ {speed(rates[name][0])}   ↑ {speed(rates[name][1])}'
                             for name in active if sum(rates[name]) > 0)
            self.metrics['net'][0].set_text(text or 'Нет трафика')
        total, used, free = data['disk']
        disk, progress = self.metrics['disk']
        low = free < total*0.1
        disk.set_text(('Мало места · ' if low else '') + f'Свободно {free/info.GIB:.1f} из {total/info.GIB:.1f} ГиБ')
        progress.set_fraction(used/max(1, total))
        ctx = progress.get_style_context()
        (ctx.add_class if low else ctx.remove_class)('low')
        used, total = data['swap']
        swap, progress = self.metrics['swap']
        swap.set_text(f'Занято {used/info.GIB:.2f} из {total/info.GIB:.1f} ГиБ' if total else 'Отключена')
        progress.set_fraction(used/max(1, total))
        temps, power = data['sensors']
        self.temps.set_text('    ·    '.join(f'{k}  {v:.0f} °C' for k,v in temps.items()) or 'Температура недоступна')
        self.metrics['power'][0].set_text('\n'.join(power) or 'Нет данных об аккумуляторе')

    def copy_info(self):
        lines = [self.os_name, platform.release(), self.hardware.get_text(), self.uptime.get_text(), self.cpu.get_text(),
                 self.ram.get_text(), self.temps.get_text()]
        for name, title in [('disk','Корень'), ('swap','Подкачка'), ('power','Питание'), ('net','Сеть')]:
            lines.append(title + '  ' + self.metrics[name][0].get_text())
        self.copy('\n'.join(lines))

    def copy(self, text):
        Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD).set_text(text, -1)
        self.status.set_text('Скопировано в буфер обмена')

    def disk_page(self):
        page = box(True, 10)
        self.stack.add_titled(page, 'disks', 'Диски и UEFI')
        line = box()
        self.boot = label('', 'section', True)
        line.pack_start(self.boot, True, True, 0)
        line.add(button('Подробнее', lambda: self.win.launch_action(
            Action('Диски и UEFI', '', ('/usr/local/bin/wintr-disks',)), self.status)))
        self.refresh = button('Обновить', self.reload_disks)
        line.add(self.refresh)
        page.add(line)
        self.devices = Gtk.ListStore(str, str, str, str, str, str, str, object)
        self.view = table(self.devices, [('Раздел',112), ('Метка',108), ('ФС',65), ('ГиБ',64),
                                         ('Назначение',142), ('Моя подпись',116)])
        self.view.get_selection().connect('changed', self.select)
        page.pack_start(scroll(self.view), True, True, 0)
        self.details = label('', wrap=True)
        self.details.set_selectable(True)
        self.details.set_valign(Gtk.Align.START)
        frame = scroll(self.details)
        frame.set_min_content_height(68)
        page.add(frame)
        row = box()
        self.rename = button('Подписать…', self.rename_device)
        self.copy_id = button('Копировать PARTUUID', lambda: self.copy(self.selected()[6]))
        row.add(self.rename)
        row.add(self.copy_id)
        page.add(row)
        page.add(label('Подписи хранятся в твоём профиле. Несколько ОС могут использовать один раздел EFI. '
                       'Запись UEFI сама по себе не определяет установленную ОС.', 'dim-label', True))
        self.select()

    def reload_disks(self):
        row = self.selected()
        self.prior = row[6] if row is not None else ''
        self.devices.clear()
        self.boot.set_text('Чтение разделов…')
        self.job(lambda: info.inventory(info.disks()), self.render_disks, self.boot.set_text, self.refresh)

    def render_disks(self, data):
        current, rows = data
        self.boot.set_text('Загрузка через UEFI   ·   ' + current)
        self.names_file = self.folder/'partition-names.json'
        try:
            legacy = Path.home()/'.config/winteros/partition-names.json'
            if not self.names_file.exists() and legacy.is_file():
                save(self.names_file, info.mapping(legacy))
            self.names = info.mapping(self.names_file)
        except (ValueError, OSError) as exc:
            self.names = None
            self.status.set_text(f'Подписи недоступны. {exc}')
        target = 0
        for i, (*fields, uid, entries) in enumerate(rows):
            self.devices.append([*fields, (self.names or {}).get(uid,''), uid, entries])
            if (self.prior and uid == self.prior) or (not self.prior and fields[4] == 'Текущая система'):
                target = i
        if rows:
            self.view.get_selection().select_path(target)
        else:
            self.details.set_text('Разделы не найдены')

    def selected(self):
        model, it = self.view.get_selection().get_selected()
        return model[it] if it is not None else None

    def select(self, *_):
        row = self.selected()
        enabled = row is not None and bool(row[6])
        self.rename.set_sensitive(enabled and self.names is not None)
        self.copy_id.set_sensitive(enabled)
        if row is None:
            self.details.set_text('')
            return
        self.details.set_text(f"{row[0]}   ·   PARTUUID  {row[6] or '—'}\n" +
                              ('   ·   '.join(row[7]) or row[5] or row[4]))

    def rename_device(self):
        row = self.selected()
        dialog = Gtk.Dialog(title='Подпись · ' + row[0], transient_for=self.win, modal=True)
        dialog.add_buttons('Отмена', Gtk.ResponseType.CANCEL, 'Сохранить', Gtk.ResponseType.OK)
        dialog.set_default_response(Gtk.ResponseType.OK)
        area = dialog.get_content_area()
        area.set_border_width(16)
        area.set_spacing(10)
        area.add(label('Пустое поле удаляет подпись. Метка на диске не изменится.', wrap=True))
        entry = Gtk.Entry(text=row[5], max_length=36, activates_default=True)
        area.add(entry)
        dialog.show_all()
        response = dialog.run()
        name = entry.get_text().strip()
        dialog.destroy()
        if response == Gtk.ResponseType.OK:
            self.set_name(row[6], name)

    def set_name(self, uid, name):
        if not uid:
            return
        try:
            values = info.mapping(self.names_file)
            if name:
                values[uid] = name
            else:
                values.pop(uid, None)
            save(self.names_file, values)
        except (ValueError, OSError) as exc:
            self.win.notice(str(exc))
            return
        self.names = values
        for row in self.devices:
            row[5] = values.get(row[6], '')
        self.select()

    def package_page(self):
        page = box(True, 10)
        self.stack.add_titled(page, 'updates', 'Обновления')
        self.pkg_controls = box()
        for title, mode in [('Проверить обновления','check'), ('Установленные','list'),
                            ('Запомнить версии','save'), ('Сравнить','diff')]:
            self.pkg_controls.add(button(title, lambda mode=mode: self.query(mode)))
        page.add(self.pkg_controls)
        self.pkg_status = label('Проверка обновлений использует отдельную базу pacman.', 'section', True)
        page.add(self.pkg_status)
        self.search = Gtk.SearchEntry(placeholder_text='Найти пакет или состояние')
        page.add(self.search)
        self.packages = Gtk.ListStore(str, str, str, str)
        self.filtered = self.packages.filter_new()
        self.filtered.set_visible_func(self.matches)
        self.search.connect('search-changed', lambda *_: self.filtered.refilter())
        self.pkg_table = table(self.filtered, [('Пакет',166), ('Версия',132), ('Другая версия',132),
                                               ('Состояние',110)])
        page.pack_start(scroll(self.pkg_table), True, True, 0)
        page.add(label('«Запомнить версии» сохраняет список пакетов pacman для сравнения. '
                       'Восстановить файлы из списка нельзя. Для установки потребуется подтверждение в терминале.',
                       'dim-label', True))
        row = box()
        self.export = button('Экспорт списка…', self.export_packages)
        self.export.set_sensitive(False)
        row.add(self.export)
        upgrade = Action('Обновление системы', '', ('/usr/local/bin/apt','upgrade'), terminal=True)
        row.pack_end(button('Обновить систему в терминале…',
                            lambda: self.win.launch_action(upgrade, self.status)), False, False, 0)
        page.add(row)

    def matches(self, model, it, *_):
        return self.search.get_text().casefold().strip() in ' '.join(model[it]).casefold()

    def query(self, mode):
        if mode == 'save' and self.reference.exists() and not self.win.notice(
                'Заменить прошлый список версий текущим? Старое сравнение станет недоступно.', True):
            return
        self.search.set_text('')
        self.packages.clear()
        self.export.set_sensitive(False)
        self.pkg_status.set_text('Проверка репозиториев…' if mode == 'check' else 'Чтение списка пакетов…')
        columns = {'check': ('Установлено','Доступно'), 'diff': ('Было','Стало')}
        before, after = columns.get(mode, ('Установлено',''))
        self.pkg_table.get_column(1).set_title(before)
        self.pkg_table.get_column(2).set_title(after)
        self.pkg_table.get_column(2).set_visible(bool(after))

        def fetch():
            if mode == 'check':
                rows = info.updates()
                return 'Доступно обновлений', rows
            if mode == 'diff' and not self.reference.is_file():
                raise ValueError('Сначала нажми «Запомнить версии». Сравни список после обновления.')
            now = info.packages()
            if mode == 'diff':
                old = info.mapping(self.reference)
                stamp = time.strftime('%d.%m.%Y %H:%M', time.localtime(self.reference.stat().st_mtime))
                return f'Изменений с {stamp}', info.changes(old, now)
            if mode == 'save':
                save(self.reference, now)
            title = 'Сохранено версий' if mode == 'save' else 'Установлено пакетов'
            return title, [(name, version, '', 'Установлен') for name, version in sorted(now.items())]

        def show(result):
            title, rows = result
            for row in rows:
                self.packages.append(row)
            self.pkg_status.set_text(f"{title}  ·  {len(rows)}     /     {time.strftime('%H:%M')}")
            self.export.set_sensitive(bool(rows))

        self.job(fetch, show, self.pkg_status.set_text, self.pkg_controls)

    def export_packages(self):
        self.filtered.refilter()
        if not len(self.filtered):
            self.win.notice('Нет строк для экспорта.')
            return
        path = self.win.choose('Сохранить видимые пакеты', 'wintr-packages.tsv')
        if path:
            cols = [i for i, c in enumerate(self.pkg_table.get_columns()) if c.get_visible()]
            lines = ['\t'.join(self.pkg_table.get_column(i).get_title() for i in cols)]
            lines.extend('\t'.join(row[i] for i in cols) for row in self.filtered)
            try:
                atomic_write(path, ('\n'.join(lines)+'\n').encode())
                self.status.set_text(f'Сохранено строк  ·  {len(lines)-1}')
            except OSError as exc:
                self.win.notice(str(exc))

    def subsystem_page(self):
        page = box(True, 10)
        self.stack.add_titled(page, 'apps', 'Android и Windows')
        controls = box()
        self.reload_apps = button('Обновить', self.refresh_apps)
        controls.add(self.reload_apps)
        lsa = image_launcher()
        targets = [('Открыть LSA', (*(lsa or ('/usr/local/bin/lsa',)), '--gui'))]
        if lsa:
            targets.append(('Образы Android', (*lsa, '--images')))
        targets.append(('Открыть LSW', ('/usr/local/bin/lsw','--gui')))
        for text, argv in targets:
            command = Action(text, '', argv)
            controls.add(button(text, lambda action=command: self.win.launch_action(action, self.status)))
        page.add(controls)
        self.app_labels = {}
        grid = Gtk.Grid(column_homogeneous=True, column_spacing=10)
        for i, (tool, title) in enumerate([('lsa','Android   /   Waydroid'), ('lsw','Windows   /   Wine')]):
            card = box(True, 5, 'card')
            card.add(label(title, 'section'))
            self.app_labels[tool] = label('…', wrap=True)
            card.add(self.app_labels[tool])
            grid.attach(card, i, 0, 1, 1)
        page.add(grid)
        self.app_search = Gtk.SearchEntry(placeholder_text='Найти приложение Android или ярлык LSW')
        page.add(self.app_search)
        self.app_model = Gtk.ListStore(str, str, str)
        self.app_filter = self.app_model.filter_new()
        self.app_filter.set_visible_func(lambda m, it, *_:
            self.app_search.get_text().strip().casefold() in ' '.join(m[it]).casefold())
        self.app_search.connect('search-changed', lambda *_: self.app_filter.refilter())
        self.app_view = table(self.app_filter, [('Среда',100), ('Приложение',340)])
        page.pack_start(scroll(self.app_view), True, True, 0)
        self.run_app = button('Запустить выбранное', self.open_app)
        self.run_app.set_sensitive(False)
        self.app_view.get_selection().connect('changed', lambda sel:
            self.run_app.set_sensitive(sel.get_selected()[1] is not None))
        self.app_view.connect('row-activated', lambda *_: self.open_app())
        bottom = box()
        bottom.pack_start(label('Запуск Android может включить Waydroid. Приложения Wine имеют доступ к твоим файлам.',
                                'dim-label', True), True, True, 0)
        bottom.add(self.run_app)
        page.add(bottom)

    def refresh_apps(self):
        self.app_model.clear()
        self.reload_apps.set_sensitive(False)
        self.pending_apps = len(self.app_labels)

        def finish(tool, data):
            status, apps = data
            self.app_labels[tool].set_text(status)
            for key, title in apps:
                self.app_model.append(['Android' if tool == 'lsa' else 'Windows', title, key])
            self.pending_apps -= 1
            if not self.pending_apps:
                self.reload_apps.set_sensitive(True)

        for tool, field in self.app_labels.items():
            field.set_text('Проверка…')
            self.job(lambda t=tool: info.subsystem(t), lambda data, t=tool: finish(t, data),
                     lambda error, t=tool: finish(t, (error, [])))

    def open_app(self):
        model, it = self.app_view.get_selection().get_selected()
        if it is None:
            return
        env, title, key = model[it]
        tool, flag = ('lsa','--launch') if env == 'Android' else ('lsw','--shortcut')
        action = Action(title, '', ('/usr/local/bin/'+tool, '--gui', flag, key))
        self.win.launch_action(action, self.status)

    def shortcuts_page(self):
        page = box(True, 10)
        self.stack.add_titled(page, 'quick', 'Быстрый запуск')
        row = box()
        self.find = Gtk.SearchEntry(placeholder_text='Поиск по действиям и командам')
        self.pinned = Gtk.ToggleButton(label='Только избранные')
        row.pack_start(self.find, True, True, 0)
        row.add(self.pinned)
        page.add(row)
        self.fav_file = self.folder/'pinned-actions.json'
        try:
            self.favorites = info.mapping(self.fav_file)
        except (OSError, ValueError) as exc:
            self.favorites = None
            self.status.set_text(f'Избранное недоступно. {exc}')
        self.actions = Gtk.ListBox(selection_mode=Gtk.SelectionMode.NONE)
        empty = label('Нет подходящих действий. Звезда закрепляет действие в начале списка.')
        empty.show()
        self.actions.set_placeholder(empty)
        lsa = image_launcher()
        images = {'Android': [Action('Образы Android', 'LSA · GSI, IMG, ISO и QCOW2', (*lsa,'--images'))]} if lsa else {}
        mouse = mouse_launcher()
        devices = {'Устройства':[Action('Мышь Logitech', 'M750 L · заряд, DPI, кнопки и прокрутка',mouse)]} if mouse else {}
        for catalog in (APPLICATIONS, devices, images, PACKAGES):
            for group, actions in catalog.items():
                for action in actions:
                    if lsa and action.command==('lsa',):
                        action = Action(action.title, action.detail, (*lsa,'--gui'))
                    item = Gtk.ListBoxRow()
                    item.action = action
                    item.keywords = ' '.join([group, action.title, action.detail, *action.command]).casefold()
                    item.favorite = action.title in (self.favorites or {})
                    line = box(spacing=12)
                    line.set_border_width(6)
                    star = Gtk.ToggleButton(active=item.favorite)
                    self.star_icon(star)
                    star.set_tooltip_text('Закрепить или убрать из избранного')
                    star.set_sensitive(self.favorites is not None)
                    star.connect('toggled', self.favorite, item)
                    line.add(star)
                    labels = box(True, 2)
                    labels.add(label(action.title, 'section'))
                    labels.add(label(action.detail, 'dim-label', True))
                    line.pack_start(labels, True, True, 0)
                    line.add(Gtk.Image.new_from_icon_name('go-next-symbolic', Gtk.IconSize.MENU))
                    item.add(line)
                    self.actions.add(item)
        self.actions.set_sort_func(lambda a,b: int(b.favorite)-int(a.favorite))
        self.actions.set_filter_func(lambda r: (r.favorite or not self.pinned.get_active()) and
                                     self.find.get_text().strip().casefold() in r.keywords)
        self.actions.connect('row-activated', lambda _, r: self.win.launch_action(r.action, self.status))
        self.find.connect('search-changed', lambda *_: self.actions.invalidate_filter())
        self.pinned.connect('toggled', lambda *_: self.actions.invalidate_filter())
        page.pack_start(scroll(self.actions), True, True, 0)

    @staticmethod
    def star_icon(star):
        icon = 'starred-symbolic' if star.get_active() else 'non-starred-symbolic'
        star.set_image(Gtk.Image.new_from_icon_name(icon, Gtk.IconSize.MENU))

    def favorite(self, star, row):
        if star.get_active() == row.favorite:
            return
        try:
            values = info.mapping(self.fav_file)
            if star.get_active():
                values[row.action.title] = '1'
            else:
                values.pop(row.action.title, None)
            save(self.fav_file, values)
        except (OSError, ValueError) as exc:
            star.set_active(row.favorite)
            self.win.notice(str(exc))
            return
        self.favorites = values
        row.favorite = star.get_active()
        self.star_icon(star)
        row.changed()


def attach(win, section='monitor'):
    tabs = win.get_child()
    if not hasattr(win, 'dashboard'):
        win.dashboard = Dashboard(win)
        tabs.prepend_page(win.dashboard.page, Gtk.Label(label='Обзор'))
        win.dashboard.page.show_all()
        tabs.set_current_page(0)
        win.set_default_size(884, 670)
    if section in ('monitor','disks','updates','apps','quick'):
        win.dashboard.stack.set_visible_child_name(section)
    return win.dashboard
