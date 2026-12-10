"""Read the unqualified package attribute from an APK's compiled XML manifest."""
import re
import struct
import xml.etree.ElementTree as ET
import zipfile


NO_INDEX = 0xffffffff


def string_at(pool, index):
    count, _, flags, start, styles = struct.unpack_from('<5I', pool, 8)
    header = struct.unpack_from('<H', pool, 2)[0]
    end = styles or len(pool)
    if index >= count or not header + count * 4 <= start <= end <= len(pool):
        raise ValueError('Некорректная таблица строк AndroidManifest.xml.')
    offset = start + struct.unpack_from('<I', pool, header + index * 4)[0]
    utf8 = bool(flags & 0x100)

    def length(pos):
        if utf8:
            value = pool[pos]
            if value & 0x80:
                return (value & 0x7f) << 8 | pool[pos + 1], pos + 2
            return value, pos + 1
        value, = struct.unpack_from('<H', pool, pos)
        if value & 0x8000:
            rest, = struct.unpack_from('<H', pool, pos+2)
            return ((value & 0x7fff) << 16 | rest), pos+4
        return value, pos+2

    size, offset = length(offset)
    if utf8:
        # UTF-8 pool strings have both the UTF-16 character count and the byte count.
        size, offset = length(offset)
    else:
        size *= 2
    if offset + size > end:
        raise ValueError('Строка выходит за границу AndroidManifest.xml.')
    return bytes(pool[offset:offset+size]).decode('utf-8' if utf8 else 'utf-16le')


def binary_package(data):
    kind, pos, end = struct.unpack_from('<HHI', data)
    if kind != 3 or not 8 <= pos <= end <= len(data):
        raise ValueError('Неизвестный формат AndroidManifest.xml.')
    data = memoryview(data)
    pool = None
    while pos < end:
        kind, header, size = struct.unpack_from('<HHI', data, pos)
        if not 8 <= header <= size <= end - pos:
            raise ValueError('Повреждён заголовок AndroidManifest.xml.')
        chunk = data[pos:pos+size]
        pos += size
        if kind == 1:  # ResStringPool
            pool = chunk
        elif kind == 0x0102:  # ResXMLTree_startElement
            ns, name, first, stride, count = struct.unpack_from('<IIHHH', chunk, header)
            if pool is None or ns != NO_INDEX or string_at(pool, name) != 'manifest':
                break
            if first < 20 or stride < 20 or header + first + count * stride > size:
                raise ValueError('Некорректный атрибут AndroidManifest.xml.')
            for attr in range(header+first, header+first+count*stride, stride):
                ns, name, raw, _, _, typ, value = struct.unpack_from('<IIIHBBI', chunk, attr)
                if ns == NO_INDEX and string_at(pool, name) == 'package':
                    if raw != NO_INDEX or typ == 3:  # TYPE_STRING
                        return string_at(pool, raw if raw != NO_INDEX else value)
            break
    raise ValueError('В AndroidManifest.xml нет имени пакета.')


def package_id(stream):
    try:
        with zipfile.ZipFile(stream) as archive:
            document = archive.getinfo('AndroidManifest.xml')
            if not 0 < document.file_size <= 16 * 1024 * 1024:
                raise ValueError('Недопустимый размер AndroidManifest.xml.')
            data = archive.read(document)
        if data.startswith(b'\x03\x00'):
            name = binary_package(data)
        else:
            element = ET.fromstring(data)
            name = element.get('package') if element.tag == 'manifest' else None
        if not name or not re.fullmatch(r'[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)*', name):
            raise ValueError('В AndroidManifest.xml нет допустимого имени пакета.')
        return name
    except (zipfile.BadZipFile, KeyError, ET.ParseError, IndexError, struct.error, UnicodeError) as exc:
        raise ValueError('Не удалось прочитать AndroidManifest.xml из APK.') from exc
