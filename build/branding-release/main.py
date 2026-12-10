"""Reconstruct the WinterOS live USB image from the released 0.1.3 ISO."""
import argparse
import ctypes
import errno
import hashlib
import json
import os
from pathlib import Path
import sys
import tempfile
import time
import zipfile

CHUNK = 4 * 1024 * 1024


def publish_new(temporary, output):
    if sys.platform == 'linux':
        libc = ctypes.CDLL(None, use_errno=True)
        rename = getattr(libc, 'renameat2', None)
        if rename is not None:
            result = rename(-100, os.fsencode(temporary), -100, os.fsencode(output), 1)
            if result == 0:
                return
            error = ctypes.get_errno()
            if error not in (errno.ENOSYS, errno.EINVAL, errno.EOPNOTSUPP):
                raise OSError(error, os.strerror(error), str(output))
    if os.name == 'nt':
        os.rename(temporary, output)
    else:
        os.link(temporary, output)


def find_input(name, app):
    dirs = (Path.cwd(), app.parent, Path.home() / 'Загрузки', Path.home() / 'Downloads')
    return next((folder / name for folder in dirs if (folder / name).is_file()), None)


def update_progress(stage, current, total, last):
    now = time.monotonic()
    if now - last >= 4:
        print(f'{stage} — {100 * current / total:.0f} %', flush=True)
        return now
    return last


def restore(archive, meta, base, output):
    if os.path.lexists(output):
        raise ValueError(f'По этому пути уже есть файл. Укажи новое имя через -o.\n{output}')
    rows = json.loads(archive.read('map.json'))
    literal_size = archive.getinfo('literal.dat').file_size
    with base.open('rb') as src:
        src_size = os.fstat(src.fileno()).st_size
        done, literal_used = 0, 0
        for offset, length in rows:
            if type(offset) is not int or type(length) is not int or length <= 0:
                raise ValueError('Повреждена карта образа.')
            if offset < 0:
                if -offset - 1 != literal_used:
                    raise ValueError('Неверное смещение в данных обновления.')
                literal_used += length
            elif offset + length > src_size:
                raise ValueError('Исходный ISO короче, чем требуется. Нужен полный образ WinterOS 0.1.3.')
            done += length
        if done != meta['size'] or literal_used != literal_size:
            raise ValueError('Длина данных отличается от карты обновления.')

        print('Проверяю исходный образ WinterOS 0.1.3…', flush=True)
        h = hashlib.sha256()
        last = time.monotonic()
        while data := src.read(CHUNK):
            h.update(data)
            last = update_progress('Проверено', src.tell(), src_size, last)
        if h.hexdigest() != meta['source_sha256']:
            raise ValueError('SHA-256 исходного образа отличается. Выбери оригинальный WinterOS 0.1.3.')
        print('Собираю новый ISO…', flush=True)
        temporary = None
        try:
            with tempfile.NamedTemporaryFile(dir=output.parent, prefix='.winter-', suffix='.part', delete=False) as dest:
                temporary = Path(dest.name)
                with archive.open('literal.dat') as literal:
                    h = hashlib.sha256()
                    done = 0
                    last = time.monotonic()
                    for offset, length in rows:
                        reader = src if offset >= 0 else literal
                        if offset >= 0:
                            src.seek(offset)
                        while length:
                            data = reader.read(min(CHUNK, length))
                            if not data:
                                raise ValueError('Исходные данные неожиданно закончились.')
                            dest.write(data)
                            h.update(data)
                            length -= len(data)
                            done += len(data)
                            last = update_progress('Записано', done, meta['size'], last)
                    if h.hexdigest() != meta['sha256']:
                        raise ValueError('SHA-256 результата отличается от контрольной суммы сборки.')
                    dest.flush()
                    os.fsync(dest.fileno())
            publish_new(temporary, output)
        finally:
            if temporary is not None:
                temporary.unlink(missing_ok=True)
    print(f'Готово: {output}\nSHA-256: {meta["sha256"]}')


def main():
    cli = argparse.ArgumentParser(description='Собрать образ WinterOS для флешки из исходного ISO версии 0.1.3.')
    cli.add_argument('source', metavar='ИСХОДНЫЙ_ISO', nargs='?', type=Path,
                     help='путь к WinterOS-0.1.3-x86_64.iso (автопоиск рядом с программой или в Загрузках)')
    cli.add_argument('-o', '--output', metavar='НОВЫЙ_ISO', type=Path,
                     help='путь к новому файлу (по умолчанию в папке исходного ISO)')
    args = cli.parse_args()
    app = Path(sys.argv[0]).resolve()
    with zipfile.ZipFile(app) as archive:
        meta = json.loads(archive.read('manifest.json'))
        base = args.source or find_input(meta['source_name'], app)
        if base is None:
            cli.error('Укажи путь к уже скачанному WinterOS-0.1.3-x86_64.iso.')
        output = args.output or (base.parent / meta['name'])
        restore(archive, meta, base, output)


if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        print('\nСборка остановлена.', file=sys.stderr)
        sys.exit(130)
    except (ValueError, OSError, zipfile.BadZipFile, KeyError) as exc:
        print(f'Сборка прервана: {exc}', file=sys.stderr)
        sys.exit(1)
