"""Verify the files GD and Texture Loader look up at each texture quality."""
import json
from pathlib import Path
import plistlib
import re
import struct
import sys
from zipfile import ZipFile

def png_size(data):
    assert data[:8] == b'\x89PNG\r\n\x1a\n' and data[12:16] == b'IHDR'
    return struct.unpack_from('>II', data, 16)


def check(path):
    with ZipFile(path) as archive:
        assert archive.testzip() is None
        assert json.loads(archive.read('pack.json')) == json.loads(Path(__file__).with_name('pack.json').read_text())
        assert png_size(archive.read('pack.png')) == (256, 256)
        for name in archive.namelist():
            assert not Path(name).name.lower().startswith(('game_bg_', 'groundsquare_')), name
        for scale, tag in [(1, ''), (2, '-hd'), (4, '-uhd')]:
            assert png_size(archive.read('GJ_gradientBG'+tag+'.png')) == (30*scale, 320*scale)
            sheet = plistlib.loads(archive.read('GJ_GameSheet03'+tag+'.plist'))
            width, height = png_size(archive.read(sheet['metadata']['textureFileName']))
            assert set(sheet['frames']) == {'GJ_'+name+'Btn_001.png' for name in ('play','garage','creator','options','stats','ach')}
            for frame in sheet['frames'].values():
                x, y, w, h = map(int, re.findall(r'-?\d+', frame['textureRect']))
                assert min(x,y) >= 0 and min(w,h) > 0 and x+w <= width and y+h <= height
                assert frame['spriteSize'] == frame['spriteSourceSize'] == f'{{{w},{h}}}'
    print('Winter Glow: manifest, 3 texture tiers and 18 menu frames verified')


if __name__ == '__main__':
    check(sys.argv[1])
