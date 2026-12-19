#!/usr/bin/python3 -I
"""Local photo and audio conversion for the Wintr OS file manager."""
import contextlib
import ctypes
import errno
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import threading
import time

MODES = {'--webp': 'Фото в WebP', '--pdf': 'Собрать PDF', '--mp3': 'Извлечь MP3'}
IMAGES = 'JPEG PNG BMP GIF TIFF WEBP AVIF'.split()
AUDIO = 'wav,mp3,flac,ogg,matroska,webm,mov,mp4,m4a,3gp,3g2,mj2,avi,aac,asf,mpeg,mpegts'
MIB = 1024**2
MAX_PIXELS = 32_000_000


class Cancelled(Exception):
    pass


def check(stop):
    if stop.is_set():
        raise Cancelled()


def safe_text(value):
    return ''.join(c if c.isprintable() else ' ' for c in str(value))


@contextlib.contextmanager
def source(path, audio):
    # Recheck the descriptor after opening so a replaced symlink or FIFO is rejected.
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, 'rb') as stream:
        before = os.fstat(fd)
        if not stat.S_ISREG(before.st_mode) or not before.st_size:
            raise ValueError('Нужен непустой обычный файл.')
        maximum = 32768 if audio else 96
        if before.st_size > maximum * MIB:
            raise ValueError(f'Размер файла превышает {maximum} МиБ.')
        yield stream
        after = path.lstat()
        for attr in ('st_dev', 'st_ino', 'st_size', 'st_mtime_ns'):
            if getattr(after, attr) != getattr(before, attr):
                raise ValueError('Исходник изменился во время обработки.')


def publish(tmp, target):
    """Atomic no-replace rename, including exFAT volumes which lack hard links."""
    rename = getattr(ctypes.CDLL(None, use_errno=True), 'renameat2', None)
    for n in range(1, 1001):
        name = target if n == 1 else target.with_name(f'{target.stem} ({n}){target.suffix}')
        try:
            if rename is not None:
                if rename(-100, os.fsencode(tmp), -100, os.fsencode(name), 1) == 0:
                    return name
                code = ctypes.get_errno()
                if code not in (errno.ENOSYS, errno.EINVAL, errno.EOPNOTSUPP):
                    raise OSError(code, os.strerror(code))
            os.link(tmp, name)
            return name
        except FileExistsError:
            continue
    raise ValueError('В этой папке уже слишком много одноимённых файлов.')


def image_page(src, out, page):
    from PIL import Image, ImageOps
    try:
        picture = Image.open(src, formats=IMAGES)
    except (OSError, Image.DecompressionBombError, SyntaxError) as exc:
        raise ValueError('Не удалось открыть изображение. Проверь формат и размеры.') from exc
    with picture:
        if picture.width * picture.height > MAX_PIXELS or max(picture.size) > 16383:
            raise ValueError('Допустимо до 32 Мп и 16 383 пикселей по каждой стороне.')
        if getattr(picture, 'is_animated', False) or getattr(picture, 'n_frames', 1) > 1:
            raise ValueError('Для конвертации нужны отдельные кадры. Анимация и многостраничные файлы не поддерживаются.')
        if page is not None:
            picture.draft('RGB', (2400, 2400))
            picture.thumbnail((2400, 2400), Image.Resampling.LANCZOS)
        ImageOps.exif_transpose(picture, in_place=True)
        with picture.convert('RGBA') as rgba:
            if page is None:
                rgba.save(out, format='WEBP', quality=88, method=4)
            else:
                with Image.new('RGB', rgba.size, 'white') as white:
                    white.paste(rgba, mask=rgba.getchannel('A'))
                    out.seek(0)
                    white.save(out, format='PDF', append=page > 0, resolution=180, title='Wintr OS', quality=90)


def mp3_command(fd):
    # Only the already open local descriptor can be read. No file names, URLs or
    # scripts from the selection are passed to ffmpeg; no playlist demuxers.
    return ['/usr/bin/prlimit', '--as=2684354560', '--fsize=1073741824', '--cpu=1800', '--',
            '/usr/bin/ffmpeg', '-nostdin', '-hide_banner', '-v', 'error', '-xerror',
            '-max_alloc', '67108864', '-filter_threads', '1', '-threads', '1',
            '-protocol_whitelist', 'fd', '-format_whitelist', AUDIO,
            '-fd', str(fd), '-i', 'fd:', '-map', '0:a:0', '-vn', '-sn', '-dn',
            '-map_metadata', '-1', '-map_chapters', '-1', '-ac', '2',
            '-c:a', 'libmp3lame', '-q:a', '3', '-f', 'mp3', 'pipe:1']


def extract_audio(src, out, stop):
    fd = src.fileno()
    cmd = mp3_command(fd)
    with subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.DEVNULL,
                          pass_fds=(fd,), env={'PATH':'/usr/bin', 'LC_ALL':'C.UTF-8'}) as proc:
        deadline = time.monotonic() + 1800
        try:
            while proc.poll() is None:
                if stop.wait(.15):
                    raise Cancelled()
                if time.monotonic() > deadline:
                    raise ValueError('Превышено время обработки в 30 минут.')
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
        if proc.returncode or os.fstat(out.fileno()).st_size < 128:
            raise ValueError('Не удалось извлечь звук. Проверь аудиодорожку, формат и свободное место.')


def convert(mode, files, stop, progress, saved):
    if mode not in MODES or not 1 <= len(files) <= 64:
        raise ValueError('Выбери от 1 до 64 локальных файлов.')
    paths = [Path(p).absolute() for p in files]
    if any(not stat.S_ISREG(p.lstat().st_mode) for p in paths):
        raise ValueError('Выбери обычные файлы без папок и символических ссылок.')
    pdf = mode == '--pdf'
    groups = [paths] if pdf else [[p] for p in paths]
    done = 0
    for group in groups:
        check(stop)
        target = group[0].with_suffix('.' + mode[2:])
        with tempfile.TemporaryDirectory(prefix='.wintr-media-', dir=target.parent) as stage:
            tmp = Path(stage)/'output'
            fd = os.open(tmp, os.O_CREAT | os.O_EXCL | os.O_RDWR, 0o600)
            with os.fdopen(fd, 'w+b') as out:
                for page, path in enumerate(group):
                    check(stop)
                    progress(done, len(paths), safe_text(path.name))
                    try:
                        with source(path, mode == '--mp3') as src:
                            if mode == '--mp3':
                                extract_audio(src, out, stop)
                            else:
                                image_page(src, out, page if pdf else None)
                    except (OSError, ValueError) as exc:
                        raise ValueError(f'{safe_text(path.name)} — {exc}') from exc
                    done += 1
                check(stop)
                out.flush()
                os.fsync(out.fileno())
            check(stop)
            saved.append(publish(tmp, target))


def main(argv):
    import gi
    gi.require_version('Gtk','3.0')
    from gi.repository import Gtk, GLib, Pango

    mode, files = argv[0] if argv else '', argv[1:]
    if files[:1] == ['--']:
        files = files[1:]
    window = Gtk.Window(title='Wintr OS · ' + MODES.get(mode, 'Конвертация'), default_width=510)
    window.set_icon_name('winteros')
    window.set_position(Gtk.WindowPosition.CENTER)
    box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12, border_width=18)
    window.add(box)
    status = Gtk.Label(label='Подготовка…', xalign=0, wrap=True, max_width_chars=55)
    status.set_line_wrap_mode(Pango.WrapMode.WORD_CHAR)
    box.add(status)
    bar = Gtk.ProgressBar()
    box.add(bar)
    panel = Gtk.ScrolledWindow(min_content_height=80, max_content_height=165)
    result = Gtk.TextView(editable=False, cursor_visible=False, wrap_mode=Gtk.WrapMode.CHAR)
    panel.add(result)
    panel.set_no_show_all(True)
    box.pack_start(panel, True, True, 0)
    button = Gtk.Button(label='Отмена', halign=Gtk.Align.END)
    box.add(button)
    stop = threading.Event()
    saved = []
    running = True
    code = 0

    def close(*_):
        if running:
            stop.set()
            status.set_text('Отмена…')
            button.set_sensitive(False)
        else:
            window.destroy()
        return True

    def step(index, count, name):
        if not stop.is_set():
            status.set_text(f'{index+1} из {count}   ·   {name}')
            bar.set_fraction(index/count)
        return False

    def finish(message, exit_code):
        nonlocal running, code
        running, code = False, exit_code
        status.set_text(message)
        if code:
            bar.hide()
        else:
            bar.set_fraction(1)
        if saved:
            result.get_buffer().set_text('\n'.join(safe_text(p) for p in saved))
            panel.set_no_show_all(False)
            panel.show_all()
        button.set_sensitive(True)
        button.set_label('Закрыть')
        return False

    def worker():
        try:
            convert(mode, files, stop, lambda *args: GLib.idle_add(step, *args), saved)
        except Cancelled:
            GLib.idle_add(finish, f'Отменено. Сохранено файлов — {len(saved)}.', 2)
        except Exception as exc:
            GLib.idle_add(finish, 'Ошибка. ' + safe_text(exc)[:400], 1)
        else:
            GLib.idle_add(finish, f'Готово. Сохранено файлов — {len(saved)}.', 0)
    window.connect('delete-event', close)
    button.connect('clicked', close)
    window.connect('destroy', lambda *_: Gtk.main_quit())
    window.show_all()
    threading.Thread(target=worker, daemon=False).start()
    Gtk.main()
    return code


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
