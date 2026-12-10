"""Reconstruct the original WinterOS image using signed, hash-pinned upstream content."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import time
import urllib.error
import urllib.request
import zipfile

CHUNK = 1024 * 1024

def fingerprint(stream, offset, length):
    stream.seek(offset)
    h = hashlib.sha256()
    while length:
        data = stream.read(min(CHUNK, length))
        if not data:
            return ''
        length -= len(data)
        h.update(data)
    return h.hexdigest()

def verified_copy(source, target, job):
    target.seek(job['offset'])
    remaining = job['size']
    h = hashlib.sha256()
    while remaining:
        data = source.read(min(CHUNK, remaining))
        if not data:
            raise OSError('Загрузка оборвалась')
        h.update(data)
        target.write(data)
        remaining -= len(data)
    if h.hexdigest() != job['sha']:
        raise OSError('Контрольная сумма загруженного блока не совпала')

def load_job(out, recipe, job, local_base, previous_iso=None):
    with out.open('r+b') as target:
        if fingerprint(target, job['offset'], job['size']) == job['sha']:
            return
        if previous_iso:
            with previous_iso.open('rb') as previous:
                previous.seek(job['previous'])
                verified_copy(previous, target, job)
            return
        if 'source' in job and local_base:
            with local_base.open('rb') as f:
                f.seek(job['source'])
                verified_copy(f, target, job)
            return
        if 'source' in job:
            urls = [recipe['base'], recipe['base'].replace('deac-riga.', 'netix.')]
        else:
            urls = job['urls']
        headers = {'User-Agent':'WinterOS-image/0.1','Accept':'application/octet-stream','Accept-Encoding':'identity'}
        if 'source' in job:
            a = job['source']
            b = a + job['size'] - 1
            headers['Range'] = f'bytes={a}-{b}'
        for attempt in range(6):
            try:
                request = urllib.request.Request(urls[attempt % len(urls)], headers=headers)
                with urllib.request.urlopen(request, timeout=90) as response:
                    if 'source' in job and response.headers.get('Content-Range') != f"bytes {a}-{b}/{recipe['base_size']}":
                        raise OSError('Зеркало не вернуло нужный диапазон ISO')
                    verified_copy(response, target, job)
                return
            except (OSError, EOFError) as err:
                if attempt == 5:
                    raise RuntimeError(f"{job['name']}: {err}") from err
                time.sleep(1 + attempt)

def main():
    parser = argparse.ArgumentParser(description='Скачать и собрать проверенный WinterOS ISO (без root)')
    parser.add_argument('--dir',type=Path,default=Path.cwd(),help='папка, куда сохранить ISO')
    parser.add_argument('--stock-iso',type=Path,help='уже скачанный оригинальный CachyOS Desktop 261122')
    parser.add_argument('--verify',type=Path,help='только проверить готовый ISO')
    parser.add_argument('--previous-iso',type=Path,help='готовый ISO WinterOS 0.1.2 для сборки без интернета')
    args = parser.parse_args()
    with zipfile.ZipFile(sys.argv[0]) as bundle:
        recipe = json.loads(bundle.read('manifest.json'))
        size = recipe['size']
        out = args.dir / recipe['name']
        if args.verify or out.exists():
            existing = args.verify or out
            with existing.open('rb') as f:
                ok = existing.stat().st_size == size and fingerprint(f, 0, size) == recipe['sha256']
            if not ok:
                raise ValueError(f'Файл не совпадает с этой сборкой: {existing}')
            print(f'Проверен SHA-256: {recipe["sha256"]}\n{existing}')
            return
        args.dir.mkdir(parents=True,exist_ok=True)
        part = out.with_suffix('.iso.part')
        if part.is_symlink() or part.exists() and not part.is_file():
            raise ValueError('Недопустимый путь временного файла')
        if not part.exists() and shutil.disk_usage(args.dir).free < size:
            raise OSError(f'Для сохранения ISO нужно {size/1e9:.2f} ГБ свободного места')
        if args.previous_iso:
            with args.previous_iso.open('rb') as previous:
                if args.previous_iso.stat().st_size != recipe['previous_size'] or hashlib.file_digest(previous,'sha256').hexdigest() != recipe['previous_sha256']:
                    raise ValueError('Нужен оригинальный ISO WinterOS 0.1.2.')
        if args.stock_iso and args.stock_iso.stat().st_size != recipe['base_size']:
            raise ValueError('Нужен оригинальный CachyOS Desktop 261122')
        print(f'Сохраняю {out}. При обрыве повтори ту же команду.',flush=True)
        with part.open('r+b' if part.exists() else 'x+b') as target:
            target.truncate(size)
            with bundle.open('literal.bin') as source:
                for offset,length in recipe['literals']:
                    target.seek(offset)
                    while length:
                        data = source.read(min(CHUNK, length))
                        if not data: raise OSError('Повреждён комплект сборки')
                        target.write(data)
                        length -= len(data)
                if source.read(1): raise OSError('Повреждён комплект сборки')
    jobs = recipe['stock'] + recipe['downloads']
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        futures = {pool.submit(load_job, part, recipe, job, args.stock_iso,args.previous_iso):job for job in jobs}
        done = 0
        for future in concurrent.futures.as_completed(futures):
            future.result()
            done += futures[future]['size']
            if done // (256*CHUNK) != (done-futures[future]['size']) // (256*CHUNK):
                print(f'Проверено {done/1e9:.2f} ГБ из {size/1e9:.2f} ГБ',flush=True)
    with part.open('rb') as f:
        if fingerprint(f,0,size) != recipe['sha256']:
            raise OSError('Итоговая сумма не совпала. Повтори команду для проверки частей.')
    if out.exists():raise FileExistsError(out)
    part.rename(out)
    print(f'Готово: {out}\nSHA-256: {recipe["sha256"]}')
if __name__ == '__main__':
    try: main()
    except (OSError, ValueError, RuntimeError, zipfile.BadZipFile) as e:
        sys.exit(str(e))
