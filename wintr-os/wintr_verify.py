#!/usr/bin/python3 -I
"""Single-file SHA-256 verification. Local files only, no cache or history."""
from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import re
import stat
import sys
import threading

HASH = r'[0-9a-fA-F]{64}'
INVALID = 'Вставь одну сумму SHA-256 из 64 шестнадцатеричных цифр или одну строку sha256sum.'
CHANGED = 'Файл изменился или был заменён. Выбери его заново.'
CHUNK = 2*1024**2


def parse_hash(text: str) -> str:
    """Parse a single raw, GNU or BSD checksum. Never interpret filenames as paths."""
    if len(text) > 8192:
        raise ValueError(INVALID)
    value = text.strip()
    if '\n' in value or '\r' in value or len(re.findall(HASH,value)) != 1:
        raise ValueError(INVALID)
    for pattern in (rf'({HASH})', rf'\\?({HASH}) [ *].+',
                    rf'(?i:SHA-?256) \(.+\) = ({HASH})',rf'(?i:SHA-?256):\s*({HASH})'):
        found = re.fullmatch(pattern,value)
        if found:
            return found[1].lower()
    raise ValueError(INVALID)


def selection(argv, environ=None) -> Path:
    args = list(argv)
    if args[:1] == ['--']:
        args.pop(0)
    if not args:
        env = os.environ if environ is None else environ
        items = env.get('NAUTILUS_SCRIPT_SELECTED_FILE_PATHS','').removesuffix('\n')
        args = items.split('\n') if items else []
        if args and not Path(args[0]).is_absolute():
            raise ValueError('Открой папку с локальным файлом.')
    if len(args)!=1 or not args[0] or '\0' in args[0] or re.match(r'^[\w+.-]+://',args[0]):
        raise ValueError('Выбери один локальный файл для проверки SHA-256.')
    return Path(args[0]).absolute()


def stamp(info):
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns


@dataclass(frozen=True)
class Result:
    path: Path
    digest: str
    identity: tuple

    def current(self):
        try:
            return stamp(self.path.lstat()) == self.identity
        except OSError:
            return False


class Cancelled(Exception):
    pass


def calculate(path, stop, progress):
    """Report (bytes read, file size) at most once per percentage point."""
    if stop.is_set():
        raise Cancelled()
    before = path.lstat()
    if not stat.S_ISREG(before.st_mode):
        raise ValueError('Выбери обычный файл. Ссылки, устройства и папки не поддерживаются.')
    identity = stamp(before)
    total = before.st_size
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW),'rb') as src:
        if stamp(os.fstat(src.fileno())) != identity:
            raise ValueError(CHANGED)
        digest = hashlib.sha256()
        done, last = 0, -1
        while done < total:
            if stop.is_set():
                raise Cancelled()
            block = src.read(min(total-done,CHUNK))
            if not block:
                raise ValueError(CHANGED)
            digest.update(block)
            done += len(block)
            percent = done*100//total
            if last != percent:
                progress(done,total)
                last = percent
        if stop.is_set():
            raise Cancelled()
        if src.read(1) or stamp(os.fstat(src.fileno())) != identity:
            raise ValueError(CHANGED)
        result = Result(path,digest.hexdigest(),identity)
        if not result.current():
            raise ValueError(CHANGED)
    return result


def display_size(n):
    for power,unit in ((3,'ГиБ'),(2,'МиБ'),(1,'КиБ')):
        if n >= 1024**power:
            return f'{n/1024**power:.1f} {unit}'.replace('.',',')
    return f'{n} Б'


STYLE = b"""
#wintr-verify {background:#101b2c;}
#wintr-verify label {color:#ebf3ff;}
#wintr-verify .intro {background:linear-gradient(115deg,#182e4a,#12505c);border-radius:14px;padding:16px;}
#wintr-verify .title {font-size:18px;font-weight:bold;}
#wintr-verify .sub {font-size:13px;color:#b0c5d9;}
#wintr-verify .ok {font-weight:bold;color:#82e8ce;}
#wintr-verify .error {color:#ffb5a7;}
#wintr-verify entry {color:#f0f7ff;caret-color:#82e8ce;background:#182b40;border-radius:8px;
 border:1px solid #34516b;box-shadow:none;padding:6px 10px;font:13px monospace;}
#wintr-verify entry:focus {border-color:#82e8ce;}
#wintr-verify button {background:#213952;border:1px solid #34516b;border-radius:9px;
 box-shadow:none;text-shadow:none;padding:6px 12px;}
#wintr-verify button:hover {background:#30516d;}
#wintr-verify .primary:not(:disabled) {background:#82e8cd;border-color:#82e8cd;}
#wintr-verify .primary:not(:disabled):hover {background:#b4ffea;}
#wintr-verify .primary:not(:disabled) label {font-weight:bold;color:#0e2c32;}
#wintr-verify button:disabled label {color:#93a9bd;}
#wintr-verify progressbar trough {border:none;background:#132639;min-height:6px;}
#wintr-verify progressbar progress {border:none;background:#82e8ce;min-height:6px;}
"""


def main(path: Path) -> int:
    import gi
    gi.require_version('Gtk','3.0')
    gi.require_version('Gdk','3.0')
    from gi.repository import Gdk, Gio, GLib, Gtk, Pango

    path = Path(path).absolute()
    window = Gtk.Window(title='Wintr · Проверка SHA-256',default_width=626)
    window.set_name('wintr-verify')
    window.set_icon_name('winteros')
    window.set_position(Gtk.WindowPosition.CENTER)
    sheet = Gtk.CssProvider()
    sheet.load_from_data(STYLE)
    Gtk.StyleContext.add_provider_for_screen(window.get_screen(),sheet,Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

    def style(widget,name):
        widget.get_style_context().add_class(name)
        return widget

    def label(value='',name='sub'):
        w = style(Gtk.Label(label=value,xalign=0),name)
        w.set_ellipsize(Pango.EllipsizeMode.MIDDLE)
        return w

    body = Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=10,border_width=17)
    window.add(body)
    header = style(Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=8),'intro')
    body.add(header)
    header.add(label('WINTR   /   SHA-256','ok'))
    filename = ''.join(c if c.isprintable() else ' ' for c in path.name)
    name = label(filename,'title')
    name.set_tooltip_text(filename)
    header.add(name)
    bar = Gtk.ProgressBar()
    header.add(bar)
    detail = label('Чтение файла…')
    header.add(detail)
    body.add(label('Сумма файла'))
    output = Gtk.Entry(editable=False,placeholder_text='Вычисление SHA-256…')
    body.add(output)
    body.add(label('Ожидаемая сумма'))
    expected = Gtk.Entry(placeholder_text='Вставь SHA-256 или строку sha256sum')
    body.add(expected)
    status = label('Введи ожидаемую сумму, чтобы сравнить её с полученной.')
    status.set_ellipsize(Pango.EllipsizeMode.NONE)
    status.set_max_width_chars(66)
    status.set_line_wrap(True)
    status.set_line_wrap_mode(Pango.WrapMode.WORD_CHAR)
    body.add(status)
    line = Gtk.Box(spacing=10)
    body.add(line)
    copy = style(Gtk.Button(label='Копировать SHA-256',sensitive=False),'primary')
    line.add(copy)
    close = Gtk.Button(label='Отмена')
    line.pack_end(close,False,False,0)
    stop = threading.Event()
    result = None
    code = 2

    def notice(text,kind='sub'):
        ctx = status.get_style_context()
        for style_name in ('ok','error','sub'):
            ctx.remove_class(style_name)
        ctx.add_class(kind)
        status.set_text(text)

    def invalid(message):
        nonlocal code, result
        code, result = 1, None
        output.set_text('')
        output.set_placeholder_text('Сумма недоступна')
        expected.set_sensitive(False)
        bar.hide()
        detail.set_text('Не удалось проверить файл')
        copy.set_sensitive(False)
        copy.set_label('Копировать SHA-256')
        notice(message,'error')

    def check(*_):
        if not result or stop.is_set():
            return False
        if not result.current():
            invalid(CHANGED)
            return False
        return True

    def compare(*_):
        if not check():
            return
        text = expected.get_text()
        if not text.strip():
            notice('Вставь ожидаемую сумму для сравнения.')
            return
        try:
            parsed = parse_hash(text)
        except ValueError as exc:
            notice(str(exc),'error')
            return
        if parsed == result.digest:
            notice('Суммы SHA-256 совпадают.','ok')
        else:
            notice('Суммы различаются. Проверь файл и источник контрольной суммы.','error')

    def share(*_):
        if check():
            cb = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD)
            cb.set_text(result.digest,-1)
            cb.store()
            copy.set_label('Скопировано')

    def step(n,total):
        if not stop.is_set() and code==2:
            bar.set_fraction(n/total)
            detail.set_text(f'{n*100//total} %   ·   {display_size(n)} из {display_size(total)}')
        return False

    def finish(value,error):
        nonlocal result, code
        if stop.is_set():
            return False
        close.set_label('Закрыть')
        if error:
            invalid(error)
        else:
            result,code = value,0
            bar.set_fraction(1)
            detail.set_text('Готово   ·   '+display_size(result.identity[2]))
            output.set_text(result.digest)
            copy.set_sensitive(True)
            compare()
        return False

    def worker():
        try:
            value = calculate(path,stop,lambda n,total:GLib.idle_add(step,n,total))
        except Cancelled:
            return
        except OSError as exc:
            GLib.idle_add(finish,None,'Не удалось прочитать файл. '+str(exc.strerror or ''))
        except ValueError as exc:
            GLib.idle_add(finish,None,str(exc))
        else:
            GLib.idle_add(finish,value,'')

    try:
        monitor = Gio.File.new_for_path(str(path)).monitor_file(Gio.FileMonitorFlags.NONE,None)
        monitor.connect('changed',check)
    except GLib.Error:
        monitor = None

    def closed(*_):
        stop.set()
        if monitor:
            monitor.cancel()
        Gtk.main_quit()

    expected.connect('changed',compare)
    copy.connect('clicked',share)
    close.connect('clicked',lambda *_:window.destroy())
    window.connect('destroy',closed)
    window.show_all()
    expected.grab_focus()
    threading.Thread(target=worker,daemon=True).start()
    Gtk.main()
    return code


def cli(argv):
    try:
        path = selection(argv)
    except ValueError as exc:
        import gi
        gi.require_version('Gtk','3.0')
        from gi.repository import Gtk
        dialog = Gtk.MessageDialog(message_type=Gtk.MessageType.INFO,buttons=Gtk.ButtonsType.CLOSE,text=str(exc))
        dialog.set_title('Wintr · Проверка SHA-256')
        dialog.run()
        dialog.destroy()
        return 1
    return main(path)


if __name__ == '__main__':
    sys.exit(cli(sys.argv[1:]))
