#!/usr/bin/python3 -I
"""Local Wintr OS boot history. Times use systemd's monotonic microseconds."""
import argparse
import datetime
import fcntl
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import uuid

PHASES = ('firmware', 'loader', 'kernel', 'initrd', 'userspace')
NAMES = ('Прошивка', 'Загрузчик', 'Ядро', 'Initrd', 'Службы ОС')
COLORS = ('#818cf8', '#42b4db', '#f7be65', '#c193ec', '#44c8aa')
FIELDS = (*PHASES, 'total', 'shell', 'efi', 'failed', 'user_failed')
MAX_RECORDS = 20


def state_path():
    root = Path(os.environ.get('XDG_STATE_HOME') or Path.home()/'.local/state')
    return root/'wintr/boot-history.json'


def systemctl(*args, user=False):
    cmd = ['/usr/bin/systemctl', '--no-pager']
    if user:
        cmd.append('--user')
    try:
        p = subprocess.run([*cmd, *args], env=dict(os.environ, LC_ALL='C', SYSTEMD_COLORS='0'),
                           stdin=subprocess.DEVNULL, capture_output=True, timeout=4,
                           encoding='utf-8', errors='replace')
    except (OSError, subprocess.SubprocessError):
        return None
    return p.stdout if p.returncode == 0 else None


def stamps(keys, unit=None, user=False):
    suffix = 'TimestampMonotonic'
    props = ','.join(k+suffix for k in keys)
    args = ['show', '--property='+props]
    if unit:
        args.append(unit)
    out = systemctl(*args, user=user)
    values = {}
    for line in (out or '').splitlines():
        key, _, value = line.partition('=')
        if key.endswith(suffix) and value.isdigit():
            values[key.removesuffix(suffix)] = int(value)
    return values


def failed(user):
    out = systemctl('--failed', '--type=service', '--no-legend', '--plain', user=user)
    if out is None:
        return None
    return sum(1 for line in out.splitlines() if line.split() and line.split()[0].endswith('.service'))


def difference(end, start):
    if start is not None and end is not None and end > 0 and end >= start:
        return end-start
    return None


def phases(times):
    # Firmware and loader stamps are both measured backwards from kernel entry.
    fw = times.get('Firmware') or None
    loader = times.get('Loader') or None
    kernel_start = times.get('Kernel', 0)
    initrd = times.get('InitRD') or None
    user = times.get('Userspace') or None
    finish = times.get('Finish') or None
    # Without firmware timestamps, systemd reports a shorter measured interval.
    cpu_span = difference(finish, kernel_start)
    if not user or not finish or finish < user or user < kernel_start:
        cpu_span = None
    return dict(firmware=difference(fw, loader), loader=loader,
                kernel=difference(initrd or user, kernel_start),
                initrd=difference(user, initrd), userspace=difference(finish, user),
                total=cpu_span + (fw or loader or 0) if cpu_span is not None else None)


def measure():
    boot_id = str(uuid.UUID(Path('/proc/sys/kernel/random/boot_id').read_text().strip()))
    boot_time = next((int(line.split()[1]) for line in Path('/proc/stat').read_text().splitlines()
                      if line.startswith('btime ')), 0)
    values = phases(stamps(('Firmware','Loader','Kernel','InitRD','Userspace','Finish')))
    shell = stamps(('InactiveExit','ActiveEnter'), 'org.gnome.Shell@user.service', user=True)
    mount = stamps(('InactiveExit','ActiveEnter'), 'boot-efi.mount')
    values.update(boot_id=boot_id, started=boot_time, failed=failed(False), user_failed=failed(True),
                  efi=difference(mount.get('ActiveEnter'), mount.get('InactiveExit') or None),
                  shell=difference(shell.get('ActiveEnter'), shell.get('InactiveExit') or None))
    if all(values[k] is None for k in FIELDS):
        raise RuntimeError('Не удалось получить данные systemd.')
    return values


def clean(row):
    if not isinstance(row, dict):
        raise ValueError('record')
    result = {'boot_id': str(uuid.UUID(str(row.get('boot_id'))))}
    for key in ('started', *FIELDS):
        value = row.get(key)
        if value is not None and (type(value) is not int or not 0 <= value < 2**53):
            raise ValueError('value')
        result[key] = value
    return result


def read_history(path):
    if not path.exists():
        return []
    try:
        if path.stat().st_size > 256*1024:
            raise ValueError('oversize')
        rows = json.loads(path.read_text(encoding='utf-8'))
        if not isinstance(rows, list):
            raise ValueError('history')
        return [clean(row) for row in rows][:MAX_RECORDS]
    except (ValueError, RecursionError) as exc:
        raise ValueError('История повреждена. Исходный файл сохранён без изменений.') from exc


def remember(row, path):
    row = clean(row)
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with path.with_suffix('.lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        previous = read_history(path)
        # Keep the first measured GNOME startup on repeat logins. A later
        # reading can fill missing metrics and refresh the failure counts.
        seen = {row['boot_id']}
        rows = [row]
        for old in previous:
            key = old['boot_id']
            if key == row['boot_id']:
                for field in ('started', *FIELDS):
                    if old[field] is not None and (field not in ('failed','user_failed') or row[field] is None):
                        row[field] = old[field]
            if key not in seen:
                seen.add(key)
                rows.append(old)
        rows = rows[:MAX_RECORDS]
        if rows != previous:
            with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
                name = Path(tmp.name)
                try:
                    tmp.write((json.dumps(rows, indent=2)+'\n').encode())
                    tmp.flush()
                    os.fsync(tmp.fileno())
                    tmp.close()
                    os.replace(name, path)
                finally:
                    name.unlink(missing_ok=True)
        return rows


def pretty(value):
    return '—' if value is None else f'{value/1e6:.2f} с'.replace('.', ',')


def wintr_time(row):
    parts = [row.get(k) for k in ('kernel', 'initrd', 'userspace')]
    if parts[0] is None or parts[-1] is None:
        return None
    return sum(t or 0 for t in parts)


def os_comparison(rows):
    current = wintr_time(rows[0])
    summary = 'Wintr после загрузчика   ·   '+pretty(current)
    previous = wintr_time(rows[1]) if len(rows)>1 else None
    if current is None or previous is None:
        return summary
    delta = current - previous
    if abs(delta) < 5000:
        return summary + '   ·   без изменений'
    return summary + '   ·   на '+pretty(abs(delta))+(' быстрее' if delta < 0 else ' медленнее')


def date(row):
    try:
        if row.get('started'):
            return datetime.datetime.fromtimestamp(row['started']).strftime('%d.%m.%Y   %H:%M')
    except (OSError, OverflowError, ValueError):
        pass
    return 'Время недоступно'


def failures(row):
    return '  /  '.join('—' if row[k] is None else str(row[k]) for k in ('failed','user_failed'))


def comparison(rows):
    if len(rows) < 2:
        return 'После следующей загрузки здесь появится сравнение.'
    a, b = rows[:2]
    if a['total'] is None or b['total'] is None:
        return 'Для сравнения нужны два завершённых запуска.'
    if any((a[k] is None) != (b[k] is None) for k in ('firmware','loader')):
        return 'Начальные этапы измерены по-разному. Сравнение недоступно.'
    delta = a['total']-b['total']
    if abs(delta) < 5000:
        return 'Время загрузки почти не изменилось.'
    return f'На {pretty(abs(delta))} ' + ('быстрее' if delta < 0 else 'медленнее') + ' прошлого запуска.'


def gui():
    import gi
    gi.require_version('Gtk','3.0')
    gi.require_version('Gdk','3.0')
    from gi.repository import Gtk, Gdk, GLib
    try:
        gi.require_foreign('cairo')
        graphics = True
    except ImportError:
        graphics = False
    if not Gtk.init_check()[0]:
        raise RuntimeError('Требуется графический сеанс. Для записи используй --record.')
    window = Gtk.Window(title='Wintr OS · История загрузок')
    window.set_icon_name('winteros')
    window.set_default_size(920, 580)
    window.set_position(Gtk.WindowPosition.CENTER)
    window.connect('destroy', lambda *_: Gtk.main_quit())
    css = Gtk.CssProvider()
    css.load_from_data(b"""
    .panel {background-image:linear-gradient(110deg,#0f243d,#164c65);border-radius:14px;padding:17px;}
    .panel label {color:#ebf7ff;}
    .panel .big {font-size:28px;font-weight:bold;}
    .panel .subtitle {color:#a8e7ed;}
    .caption {font-weight:bold;font-size:17px;}
    .record {padding:8px 0;}
    """)
    Gtk.StyleContext.add_provider_for_screen(window.get_screen(),css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

    def label(value='', style='', wrap=False):
        w = Gtk.Label(label=value,xalign=0,wrap=wrap)
        if wrap:
            w.set_max_width_chars(84)
        if style:
            w.get_style_context().add_class(style)
        return w

    def box(vertical=False, spacing=8):
        return Gtk.Box(orientation=Gtk.Orientation.VERTICAL if vertical else Gtk.Orientation.HORIZONTAL,
                       spacing=spacing)

    main = box(True, 12)
    main.set_border_width(18)
    window.add(main)
    toolbar = box()
    toolbar.pack_start(label('История загрузок','caption'), True, True, 0)
    refresh = Gtk.Button(label='Обновить')
    toolbar.add(refresh)
    main.add(toolbar)
    panel = box(True, 8)
    panel.get_style_context().add_class('panel')
    main.add(panel)
    line = box()
    total = label('…','big')
    line.add(total)
    comment = label('', 'subtitle', True)
    line.pack_end(comment, False, False, 0)
    panel.add(line)
    operating = label('', 'subtitle')
    panel.add(operating)
    details = box()
    details.set_homogeneous(True)
    panel.add(details)
    metrics = {}
    for name,key,color in zip(NAMES,PHASES,COLORS):
        cell = box(True,3)
        title = label()
        title.set_markup(f'<span foreground="{color}">●</span>  {name}')
        cell.add(title)
        metrics[key] = label('—')
        cell.add(metrics[key])
        details.add(cell)
    status = label('Получение сведений systemd…', wrap=True)
    main.add(status)
    grid = Gtk.Grid(column_spacing=16, row_spacing=12)
    grid.set_border_width(7)
    scroller = Gtk.ScrolledWindow()
    scroller.set_policy(Gtk.PolicyType.AUTOMATIC, Gtk.PolicyType.AUTOMATIC)
    scroller.add(grid)
    main.pack_start(scroller, True, True, 0)
    main.add(label('EFI показывает время подключения раздела /boot/efi. Оно уже учтено в работе служб. GNOME измеряется отдельно. Сбои показывают число служб с ошибками в системе и сеансе.', 'dim-label', True))

    def paint(widget, cr, row, scale):
        width = widget.get_allocated_width()
        height = widget.get_allocated_height()
        x = 0
        cr.set_source_rgba(.45,.55,.65,.14)
        cr.rectangle(0, (height-14)/2, width, 14)
        cr.fill()
        for key,color in zip(PHASES,COLORS):
            length = width*(row[key] or 0)/scale
            cr.set_source_rgb(*(int(color[i:i+2],16)/255 for i in (1,3,5)))
            cr.rectangle(x,(height-14)/2,length,14)
            cr.fill()
            x += length

    def render(rows, error):
        refresh.set_sensitive(True)
        status.set_text(error)
        if not rows:
            return False
        for child in grid.get_children():
            grid.remove(child)
        first = rows[0]
        total.set_text(pretty(first['total']))
        comment.set_text(comparison(rows))
        operating.set_text(os_comparison(rows))
        for key, value in metrics.items():
            value.set_text(pretty(first[key]))
        if not error:
            status.set_text('Последний запуск   ·   '+date(first)+'   ·   '+
                            ('Загрузка ещё не завершена или время недоступно.' if first['total'] is None else
                             'Учтено только измеренное время systemd.'))
        scale = max([1]+[r['total'] or sum(r[k] or 0 for k in PHASES) for r in rows])
        for i,title in enumerate(('Время запуска','Этапы загрузки','Всего','Wintr','EFI','GNOME','Сбои')):
            grid.attach(label(title,'dim-label'),i,0,1,1)
        for i,row in enumerate(rows,1):
            grid.attach(label(date(row)),0,i,1,1)
            if graphics:
                plot = Gtk.DrawingArea(height_request=25)
                plot.connect('draw', paint, row, scale)
            else:
                plot = Gtk.ProgressBar(fraction=(row['total'] or 0)/scale)
            plot.set_size_request(145, 25)
            plot.set_hexpand(True)
            plot.set_tooltip_text('\n'.join(f'{name}   {pretty(row[key])}' for name,key in zip(NAMES,PHASES)))
            grid.attach(plot,1,i,1,1)
            for x,value in enumerate((pretty(row['total']),pretty(wintr_time(row)),pretty(row['efi']),
                                      pretty(row['shell']),failures(row)),2):
                grid.attach(label(value),x,i,1,1)
        grid.show_all()
        return False

    def reload(*_):
        refresh.set_sensitive(False)
        def work():
            try:
                rows = remember(measure(), state_path())
                GLib.idle_add(render, rows, '')
            except (OSError,ValueError,RuntimeError) as exc:
                try:
                    rows = read_history(state_path())
                except (ValueError,OSError):
                    rows = []
                GLib.idle_add(render, rows, 'Обновление не удалось. '+str(exc))
        threading.Thread(target=work, daemon=True).start()

    refresh.connect('clicked',reload)
    window.show_all()
    reload()
    Gtk.main()


def main():
    parser = argparse.ArgumentParser(description='История загрузок Wintr OS')
    parser.add_argument('--record',action='store_true',help='записать запуск без открытия окна')
    args = parser.parse_args()
    if args.record:
        rows = remember(measure(), state_path())
        latest = rows[0]
        print('Загрузка ОС', pretty(latest['total']), ' · GNOME', pretty(latest['shell']),
              ' · Сбои ОС / сеанса', failures(latest))
    else:
        gui()


if __name__ == '__main__':
    try:
        main()
    except (OSError,ValueError,RuntimeError,ImportError) as exc:
        sys.exit(str(exc))
