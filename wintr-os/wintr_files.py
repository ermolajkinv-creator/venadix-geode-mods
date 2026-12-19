#!/usr/bin/python3 -I
"""Nautilus action to hash local files with cancellation and clipboard export."""
import hashlib
from pathlib import Path
import sys
import threading
import gi

gi.require_version('Gtk','3.0')
gi.require_version('Gdk','3.0')
from gi.repository import Gtk, Gdk, GLib


def calculate(paths, stop, progress):
    if not paths or any(p.is_symlink() or not p.is_file() for p in paths):
        raise ValueError('Выбери обычные локальные файлы. Убери папки и ссылки из выделения.')
    total = sum(p.stat().st_size for p in paths)
    read = 0
    lines = []
    for path in paths:
        h = hashlib.sha256()
        before = path.stat()
        with path.open('rb') as f:
            while not stop.is_set():
                data = f.read(2**20)
                if not data:
                    break
                h.update(data)
                read += len(data)
                progress(read/max(total,1), path.name)
        if stop.is_set():
            return ''
        after = path.stat()
        if (before.st_dev, before.st_ino, before.st_size, before.st_mtime_ns) != (
                after.st_dev, after.st_ino, after.st_size, after.st_mtime_ns):
            raise ValueError('Файл изменился во время проверки. Повтори проверку.')
        if len(paths) == 1:
            return h.hexdigest()
        name = path.name
        escaped = name.replace('\\', '\\\\').replace('\n','\\n').replace('\r','\\r')
        lines.append(('\\' if escaped != name else '') + h.hexdigest() + '  ' + escaped)
    return '\n'.join(lines)


def main():
    files = [Path(p) for p in sys.argv[1:]]
    window = Gtk.Window(title='Wintr OS · SHA-256', default_width=610, default_height=235)
    window.set_icon_name('winteros')
    box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12, border_width=18)
    window.add(box)
    status = Gtk.Label(xalign=0, label='Чтение файлов…', wrap=True)
    box.add(status)
    bar = Gtk.ProgressBar()
    box.add(bar)
    view = Gtk.TextView(editable=False, monospace=True, wrap_mode=Gtk.WrapMode.CHAR)
    scroll = Gtk.ScrolledWindow()
    scroll.add(view)
    box.pack_start(scroll, True, True, 0)
    expected = Gtk.Entry(placeholder_text='Вставь ожидаемую SHA-256 для сравнения')
    if len(files) == 1:
        box.add(expected)
    row = Gtk.Box(spacing=8)
    box.add(row)
    copy = Gtk.Button(label='Копировать', sensitive=False)
    close = Gtk.Button(label='Отмена')
    row.add(copy)
    row.pack_end(close, False, False, 0)
    stop = threading.Event()
    close.connect('clicked',lambda *_: window.destroy())
    window.connect('destroy',lambda *_: (stop.set(),Gtk.main_quit()))

    def finish(result, error):
        if stop.is_set():
            return False
        close.set_label('Закрыть')
        if error:
            status.set_text(error)
            return False
        bar.set_fraction(1)
        title = files[0].name if len(files) == 1 else f'Проверено файлов: {len(files)}'
        view.get_buffer().set_text(result)

        def compare(*_):
            value = expected.get_text().strip().casefold()
            status.set_text(title if not value else
                            'Сумма совпадает' if value == result else
                            'Введи 64 шестнадцатеричные цифры' if len(value) != 64 or
                            set(value)-set('0123456789abcdef') else 'Сумма не совпадает')
        compare()
        expected.connect('changed', compare)

        def share(*_):
            cb = Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD)
            cb.set_text(result,-1)
            cb.store()
            copy.set_label('Скопировано')
        copy.connect('clicked',share)
        copy.set_sensitive(True)
        return False

    def worker():
        last = -1
        def progress(fraction, name):
            nonlocal last
            step = int(100*fraction)
            if step > last:
                last = step
                GLib.idle_add(bar.set_fraction, min(fraction,1.0))
                GLib.idle_add(status.set_text, name)
        try:
            result = calculate(files, stop, progress)
        except (OSError, ValueError) as exc:
            GLib.idle_add(finish, '', str(exc))
        else:
            GLib.idle_add(finish, result, '')
    window.show_all()
    threading.Thread(target=worker, daemon=True).start()
    Gtk.main()


def dispatch():
    # Nautilus invokes Python with -I. Load only the installed sibling, never
    # modules from the folder containing the selected file.
    verifier = Path(__file__).resolve().with_name('wintr_verify.py')
    if len(sys.argv) != 2 or verifier.is_symlink() or not verifier.is_file():
        return main()
    import importlib.util
    spec = importlib.util.spec_from_file_location('wintr_verify',verifier)
    wintr_verify = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = wintr_verify
    spec.loader.exec_module(wintr_verify)
    return wintr_verify.main(Path(sys.argv[1]))


if __name__ == '__main__':
    sys.exit(dispatch())
