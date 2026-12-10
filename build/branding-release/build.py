"""Package an image-specific reconstruction map and its literal bytes."""
import argparse
import contextlib
import json
import os
from pathlib import Path
import re
import tempfile
import zipfile

SOURCE_SHA = '0353206099de2a5daad9c3845ec6d995bca803012158368d180599fcd79408f9'


def build(source_sha, target_sha, size, name, mapping, literal_path, destination):
    if not all(re.fullmatch('[a-fA-F0-9]{64}', value) for value in (source_sha, target_sha)):
        raise ValueError('Нужны SHA-256 исходного и нового образов.')
    if Path(name).name != name or not name.lower().endswith('.iso'):
        raise ValueError('Ожидается имя файла .iso.')
    rows = json.loads(mapping.read_text())
    literal_size = literal_path.stat().st_size
    total = sum(length for _, length in rows)
    if total != size or size <= 0:
        raise ValueError(f'Карта содержит {total} байт, ожидается {size}.')
    meta = dict(source_name='WinterOS-0.1.3-x86_64.iso', source_sha256=source_sha.lower(),
                name=name, sha256=target_sha.lower(), size=size)
    with contextlib.ExitStack() as stack:
        tmp = tempfile.NamedTemporaryFile(dir=destination.parent, prefix='.winter-delta-', delete=False)
        tmp.close()
        stack.callback(Path(tmp.name).unlink, missing_ok=True)
        with zipfile.ZipFile(tmp.name, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=4) as archive:
            archive.write(Path(__file__).with_name('main.py'), '__main__.py')
            archive.writestr('manifest.json', json.dumps(meta))
            offset = 0
            with literal_path.open('rb') as src, archive.open('literal.dat', 'w', force_zip64=True) as dst:
                for i, (start, length) in enumerate(rows):
                    if type(start) is not int or type(length) is not int or length <= 0:
                        raise ValueError('Повреждена карта образа.')
                    if start >= 0:
                        continue
                    absolute = -start - 1
                    if absolute + length > literal_size:
                        raise ValueError('В карте указан неверный размер литерала.')
                    src.seek(absolute)
                    rows[i] = [-offset - 1, length]
                    offset += length
                    while length:
                        block = src.read(min(length, 4 * 1024 * 1024))
                        if not block:
                            raise ValueError('Неполный файл литералов.')
                        dst.write(block)
                        length -= len(block)
            archive.writestr('map.json', json.dumps(rows, separators=(',', ':')))
        os.link(tmp.name, destination)
    print(f'{destination} ({destination.stat().st_size} байт), {len(rows)} сегментов, {offset} байт литералов.')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--map', type=Path, required=True)
    cli.add_argument('--literal', type=Path, required=True)
    cli.add_argument('--source-sha', default=SOURCE_SHA)
    cli.add_argument('--sha', required=True)
    cli.add_argument('--size', type=int, required=True)
    cli.add_argument('--name', default='WinterOS-GNOME-x86_64.iso')
    cli.add_argument('--out', type=Path, required=True)
    args = cli.parse_args()
    build(args.source_sha, args.sha, args.size, args.name, args.map, args.literal, args.out)
