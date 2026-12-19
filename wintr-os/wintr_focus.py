#!/usr/bin/python3 -I
"""Wintr Фокус — a session-local focus timer. Closing the window stops it."""
import sys
import math
import time

NAME = 'Wintr Фокус'
APP_ID = 'org.wintr.Focus'
PRESETS = {'work': (25, 50, 90), 'rest': (5, 10, 15)}
MODES = {'work': 'Работа', 'rest': 'Перерыв'}
ACCENTS = {'work': '#63e8cc', 'rest': '#8dc8ff'}


def clock():
    # BOOTTIME includes time spent asleep and ignores wall-clock adjustments.
    if hasattr(time, 'CLOCK_BOOTTIME'):
        return time.clock_gettime(time.CLOCK_BOOTTIME)
    return time.monotonic()


def display(seconds):
    hours, seconds = divmod(max(0, math.ceil(seconds)), 3600)
    minutes, seconds = divmod(seconds, 60)
    return (f'{hours}:' if hours else '') + f'{minutes:02d}:{seconds:02d}'


class Timer:
    """Only update() may finish a running interval. It returns True exactly once."""
    def __init__(self, now=clock):
        self.now = now
        self.mode = 'work'
        self.minutes = {key: values[0] for key, values in PRESETS.items()}
        self.reset()

    @property
    def duration(self):
        return self.minutes[self.mode] * 60

    @property
    def editable(self):
        return self.state in ('ready', 'done')

    @property
    def progress(self):
        return 1 - self.left / self.duration

    def reset(self):
        self.left = self.duration
        self.deadline = None
        self.state = 'ready'

    def configure(self, mode, minutes=None):
        if not self.editable:
            raise RuntimeError('Сначала сбрось таймер.')
        if mode not in PRESETS:
            raise ValueError('Неизвестный режим.')
        if minutes is not None:
            if type(minutes) is not int or not 1 <= minutes <= 180:
                raise ValueError('Выбери от 1 до 180 минут.')
            self.minutes[mode] = minutes
        self.mode = mode
        self.reset()

    def start(self):
        if self.state == 'running':
            return
        if self.state == 'done':
            self.reset()
        self.deadline = self.now() + self.left
        self.state = 'running'

    def update(self):
        if self.state != 'running':
            return False
        self.left = max(0, min(self.duration, self.deadline-self.now()))
        if self.left > 0:
            return False
        self.deadline = None
        self.state = 'done'
        return True

    def pause(self):
        if self.update():
            return True
        if self.state == 'running':
            self.deadline = None
            self.state = 'paused'
        return False


class IdleLock:
    """Manage a single temporary idle inhibitor. Never inhibit suspend or logout."""
    def __init__(self, acquire, release):
        self.acquire = acquire
        self.release = release
        self.cookie = 0

    def sync(self, requested, running):
        if requested and running:
            if not self.cookie:
                self.cookie = self.acquire()
            return bool(self.cookie)
        if self.cookie:
            self.release(self.cookie)
            self.cookie = 0
        return True


CSS = b"""
#wintr-focus .hero {
 background-image:linear-gradient(115deg,#102039,#153e53);
 border-radius:17px; padding:16px;
}
#wintr-focus .hero label { color:#effaff; }
#wintr-focus .hero .kicker { font-size:12px; font-weight:bold; letter-spacing:1px; color:#b6d6e8; }
#wintr-focus .hero .clock { font: bold 40px monospace; }
#wintr-focus .hero .small { font: bold 33px monospace; }
#wintr-focus .hero .status { font-size:15px; font-weight:bold; }
#wintr-focus .hero .hint { color:#c1d9e8; font-size:13px; }
#wintr-focus .controls button { border-radius:9px; padding:8px; }
#wintr-focus .controls button:checked {
 background-image:none; background-color:#195667; border-color:#349484;
 color:white; box-shadow:none; text-shadow:none;
}
#wintr-focus .controls button:checked label { color:white; }
#wintr-focus .heading {font-weight:bold;}
#wintr-focus button.primary {
 border-width:0; border-radius:11px; background-image:none; background-color:#62e5cb;
 box-shadow:none; text-shadow:none; padding:12px;
}
#wintr-focus button.primary:hover {background-color:#86f4dc;}
#wintr-focus button.primary:active {background-color:#41c8b3;}
#wintr-focus button.primary label {font-size:15px; font-weight:bold; color:#0a2b3c;}
#wintr-focus .secondary {padding:10px 16px; border-radius:11px;}
"""


def notify(connection, title, body, GLib, Gio):
    """Send an asynchronous, transient desktop notification if a bus is available."""
    if not connection:
        return
    args = GLib.Variant('(susssasa{sv}i)', (
        NAME, 0, 'alarm-symbolic', title, body, [],
        {'desktop-entry': GLib.Variant('s', APP_ID), 'transient': GLib.Variant('b', True)}, -1))
    try:
        connection.call('org.freedesktop.Notifications','/org/freedesktop/Notifications',
                        'org.freedesktop.Notifications','Notify', args, None,
                        Gio.DBusCallFlags.NONE, 3000, None, None)
    except GLib.Error:
        pass  # The completion state is always visible in the window.


def make_ui(app, window):
    import gi
    gi.require_version('Gtk','3.0')
    gi.require_version('Gdk','3.0')
    from gi.repository import Gtk, Gdk, GLib, Gio
    try:
        gi.require_foreign('cairo')
        cairo_available = True
    except ImportError:
        cairo_available = False

    timer = Timer()
    window.set_title(NAME)
    window.set_icon_name('alarm-symbolic')
    window.set_name('wintr-focus')
    window.set_default_size(448, -1)
    window.set_position(Gtk.WindowPosition.CENTER)
    sheet = Gtk.CssProvider()
    sheet.load_from_data(CSS)
    Gtk.StyleContext.add_provider_for_screen(window.get_screen(), sheet,
                                             Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

    def style(w, name):
        w.get_style_context().add_class(name)
        return w

    def box(vertical=False, spacing=8, equal=False):
        return Gtk.Box(spacing=spacing, homogeneous=equal, orientation=(
            Gtk.Orientation.VERTICAL if vertical else Gtk.Orientation.HORIZONTAL))

    def text(value, kind):
        return style(Gtk.Label(label=value), kind)

    main = box(True, 12)
    main.set_border_width(18)
    window.add(main)
    hero = style(box(True,8), 'hero')
    main.add(hero)
    kicker = text('', 'kicker')
    hero.add(kicker)
    ring = Gtk.DrawingArea(height_request=202)
    progress = Gtk.ProgressBar()
    dashboard = Gtk.Overlay()
    dashboard.add(ring)
    center = box(True,4)
    center.set_valign(Gtk.Align.CENTER)
    dashboard.add_overlay(center)
    digits = text('', 'clock')
    status = text('', 'status')
    center.add(digits)
    center.add(status)
    hero.add(dashboard)
    if not cairo_available:
        ring.set_size_request(-1,115)
        hero.add(progress)
    hint = text('', 'hint')
    hero.add(hint)

    def draw(area, cr):
        x,y = area.get_allocated_width()/2, area.get_allocated_height()/2
        radius = min(x,y)-9
        if radius <= 0:
            return
        cr.set_line_width(8)
        cr.set_source_rgba(.74,.87,1,.15)
        cr.arc(x,y,radius,0,2*math.pi)
        cr.stroke()
        color = Gdk.RGBA()
        color.parse(ACCENTS[timer.mode])
        cr.set_source_rgb(color.red,color.green,color.blue)
        angle = -math.pi/2
        end = angle + timer.progress * 2 * math.pi
        cr.set_line_cap(1)
        cr.arc(x,y,radius,angle,end)
        cr.stroke()
        cr.arc(x+radius*math.cos(end),y+radius*math.sin(end),5,0,2*math.pi)
        cr.fill()

    if cairo_available:
        ring.connect('draw',draw)

    controls = style(box(True,10), 'controls')
    main.add(controls)
    modes = box(equal=True)
    controls.add(modes)
    buttons = {}
    for key in MODES:
        w = Gtk.ToggleButton(label=MODES[key])
        buttons[key] = w
        modes.add(w)

    settings = box()
    controls.add(settings)
    presets = box(equal=True)
    settings.pack_start(presets,True,True,0)
    choices = [Gtk.Button() for _ in range(3)]
    for w in choices:
        presets.add(w)
    minutes = Gtk.SpinButton.new_with_range(1,180,1)
    minutes.set_numeric(True)
    minutes.set_update_policy(Gtk.SpinButtonUpdatePolicy.IF_VALID)
    minutes.set_tooltip_text('Своя длительность от 1 до 180 минут')
    minutes.get_accessible().set_name('Длительность в минутах')
    settings.add(minutes)
    settings.add(text('мин','dim-label'))

    actions = box()
    main.add(actions)
    primary = style(Gtk.Button(), 'primary')
    reset = style(Gtk.Button(label='Сбросить'), 'secondary')
    actions.pack_start(primary,True,True,0)
    actions.add(reset)
    next_mode = Gtk.Button()
    next_mode.set_no_show_all(True)
    main.add(next_mode)
    awake = Gtk.CheckButton(label='Не гасить экран во время отсчёта')
    awake.set_tooltip_text('Пока идёт отсчёт, это может отложить автоматическую блокировку экрана.')
    main.add(awake)
    note = text('Закрытие окна остановит таймер.', 'dim-label')
    note.set_line_wrap(True)
    note.set_max_width_chars(49)
    note.set_xalign(0)
    main.add(note)
    token = IdleLock(lambda: app.inhibit(window, Gtk.ApplicationInhibitFlags.IDLE, NAME),
                     app.uninhibit)
    source = None
    changing = False

    def idle(*_):
        try:
            ok = token.sync(awake.get_active(),timer.state=='running')
        except GLib.Error:
            ok = False
        if not ok:
            awake.set_active(False)
            note.set_text('Среда не разрешила удерживать экран включённым.')
        elif token.cookie:
            note.set_text('Автоблокировка экрана может отложиться до конца отсчёта.')
        else:
            note.set_text('Закрытие окна остановит таймер.')

    def update_time():
        remaining = display(timer.left)
        digits.set_text(remaining)
        ctx = digits.get_style_context()
        (ctx.add_class if len(remaining)>5 else ctx.remove_class)('small')
        window.set_title((remaining + ' · ' if not timer.editable else '')+NAME)
        if cairo_available:
            ring.queue_draw()
        else:
            progress.set_fraction(timer.progress)

    def sync():
        nonlocal changing
        changing = True
        try:
            for key, w in buttons.items():
                w.set_active(timer.mode==key)
            minutes.set_value(timer.minutes[timer.mode])
            for w,value in zip(choices, PRESETS[timer.mode]):
                w.set_label(str(value))
                w.set_tooltip_text(f'Установить {value} мин')
            controls.set_sensitive(timer.editable)
            reset.set_sensitive(timer.state!='ready')
            kicker.set_text('WINTR   /   '+MODES[timer.mode].upper())
            status.set_text({'ready':'Готово к старту','paused':'Пауза','done':'Время вышло',
                             'running': 'Работаем' if timer.mode=='work' else 'Отдыхаем'}[timer.state])
            if timer.state=='done':
                hint.set_text('Пора отдохнуть.' if timer.mode=='work' else 'Можно вернуться к работе.')
            else:
                hint.set_text(f'Длительность   ·   {timer.minutes[timer.mode]} мин')
            primary.set_label({'ready':'Начать','running':'Пауза','paused':'Продолжить','done':'Повторить'}[timer.state])
            other = 'rest' if timer.mode=='work' else 'work'
            next_mode.set_label(f'{MODES[other]}   ·   {timer.minutes[other]} мин')
            next_mode.set_visible(timer.state=='done')
            update_time()
            idle()
        finally:
            changing = False

    def finish():
        sync()
        title = 'Работа завершена' if timer.mode=='work' else 'Перерыв завершён'
        notify(app.get_dbus_connection(), title, hint.get_text(), GLib, Gio)

    def tick():
        nonlocal source
        if timer.update():
            source = None
            finish()
            return GLib.SOURCE_REMOVE
        update_time()
        return GLib.SOURCE_CONTINUE

    def stop_tick():
        nonlocal source
        if source is not None:
            GLib.source_remove(source)
            source = None

    def toggle(*_):
        nonlocal source
        if timer.state=='running':
            stop_tick()
            if timer.pause():
                finish()
                return
        else:
            if timer.editable:
                minutes.update()
            timer.start()
            source = GLib.timeout_add(250,tick)
        sync()

    def clear(*_):
        stop_tick()
        timer.reset()
        sync()

    def choose(key, value=None):
        if changing or not timer.editable:
            return
        timer.configure(key,value)
        sync()

    def change_mode(*_):
        if timer.state=='done':
            choose('rest' if timer.mode=='work' else 'work')
            toggle()

    def close(*_):
        stop_tick()
        timer.reset()
        token.sync(False,False)
        Gtk.StyleContext.remove_provider_for_screen(window.get_screen(), sheet)

    for key,w in buttons.items():
        w.connect('toggled',lambda _, key=key: choose(key))
    for i,w in enumerate(choices):
        w.connect('clicked',lambda _, i=i: choose(timer.mode,PRESETS[timer.mode][i]))
    minutes.connect('value-changed',lambda w: choose(timer.mode,w.get_value_as_int()))
    primary.connect('clicked',toggle)
    reset.connect('clicked',clear)
    next_mode.connect('clicked',change_mode)
    awake.connect('toggled',idle)
    window.connect('destroy',close)
    sync()
    window.show_all()
    primary.grab_focus()


def main():
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gio, GLib, Gtk
    GLib.set_application_name(NAME)
    app = Gtk.Application(application_id=APP_ID,flags=Gio.ApplicationFlags.DEFAULT_FLAGS)

    def activate(application):
        window = application.get_active_window()
        if window is None:
            window = Gtk.ApplicationWindow(application=application)
            make_ui(application,window)
        window.present()

    app.connect('activate',activate)
    return app.run(sys.argv)


if __name__ == '__main__':
    raise SystemExit(main())
