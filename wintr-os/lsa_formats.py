"""Read-only image inspection and bounded decompression for Wintr LSA."""
from contextlib import contextmanager
from dataclasses import dataclass
import lzma
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import tempfile
import time
import zipfile
import zlib

MIB = 1024**2
LIMIT = 32 * 1024 * MIB
RESERVE = 1024 * MIB
SPARSE = b':\xff\x26\xed'
XZ = b'\xfd7zXZ\x00'
ZIP = b'PK\x03\x04'
GZ = b'\x1f\x8b'


@dataclass(frozen=True)
class Image:
    path: Path
    kind: str
    arch: str
    label: str
    size: int
    note: str
    fs: str = ''


class Cancelled(ValueError):
    pass


def require(condition, msg='Повреждённый или неполный образ.'):
    if not condition:
        raise ValueError(msg)


def exact(src, count):
    data = src.read(count)
    require(len(data) == count)
    return data


def space(directory, count):
    require(count <= LIMIT, 'Распакованный образ превышает 32 ГиБ.')
    require(shutil.disk_usage(directory).free >= count + RESERVE,
            'Мало места для распаковки. Требуется оставить свободным 1 ГиБ.')


def clean(text):
    return ' '.join(''.join(c for c in text[:256] if c.isprintable()).split())[:100]


def stamp(info):
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns


@contextmanager
def regular(path):
    before = path.lstat()
    require(stat.S_ISREG(before.st_mode), 'Выбери обычный файл без символических ссылок и устройств.')
    require(0 < before.st_size <= 1024**4, 'Файл пуст или больше 1 ТиБ.')
    with os.fdopen(os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW), 'rb') as src:
        require(stamp(before) == stamp(os.fstat(src.fileno())))
        yield src
        require(stamp(before) == stamp(path.lstat()), 'Исходный файл изменился во время проверки.')


class ZipReader:
    """Bound the central directory read before ZipFile builds its member list."""
    def __init__(self, src):
        self.src = src
        self.seek = src.seek
        self.tell = src.tell
        self.seekable = src.seekable

    def read(self, size=-1):
        if size < 0:
            size = os.fstat(self.src.fileno()).st_size - self.tell()
        require(0 <= size <= 2*MIB, 'Слишком большой каталог ZIP.')
        return self.src.read(size)


def unpack_zip(src, scratch, tick):
    with zipfile.ZipFile(ZipReader(src)) as archive:
        require(len(archive.infolist()) <= 1024, 'Слишком много записей в ZIP.')
        files = [m for m in archive.infolist()
                 if not m.is_dir() and m.filename.lower().endswith(('.img', '.gsi'))]
        # A GSI release may include device-specific vbmeta for manual flashing.
        # The virtual device always uses its own SDK metadata.
        if len(files)==2 and {Path(m.filename).name.lower() for m in files}=={'system.img','vbmeta.img'}:
            files = [m for m in files if Path(m.filename).name.lower()=='system.img']
        require(len(files) == 1, 'Нужен ZIP с одним файлом IMG или GSI. Выбери образ отдельно.')
        m, = files
        require(not (m.flag_bits & 1) and m.compress_type in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED),
                'Поддерживаются ZIP без пароля с методами Store и Deflate.')
        require(stat.S_IFMT(m.external_attr >> 16) in (0, stat.S_IFREG)
                and '\\' not in m.filename and not m.filename.startswith('/')
                and '..' not in m.filename.split('/') and m.orig_filename == m.filename,
                'Недопустимое имя файла или ссылка в ZIP.')
        space(scratch, m.file_size)
        with archive.open(m) as member:
            while True:
                tick()
                block = member.read(MIB)
                if not block:
                    break
                yield block


def unpack_stream(src, magic, tick):
    """Single gzip or xz stream. Limit both the dictionary and each output buffer."""
    xz = magic == XZ
    dec = lzma.LZMADecompressor(lzma.FORMAT_XZ, memlimit=256*MIB) if xz else zlib.decompressobj(31)
    while not dec.eof:
        tick()
        if xz and not dec.needs_input:
            data = b''
        elif not xz and dec.unconsumed_tail:
            data = dec.unconsumed_tail
        else:
            data = src.read(65536)
            require(data, 'Архив обрывается до конца потока.')
        yield dec.decompress(data, MIB)
    require(not dec.unused_data and not src.read(1), 'Нужен один поток XZ или GZ без дополнительных данных.')


def extract(src, magic, scratch, dest, tick, progress):
    progress('Распаковка образа…')
    chunks = unpack_zip(src, scratch, tick) if magic == ZIP else unpack_stream(src, magic, tick)
    due = 0
    try:
        for block in chunks:
            require(dest.tell() + len(block) <= LIMIT, 'Размер после распаковки превышает 32 ГиБ.')
            if dest.tell() >= due:
                space(scratch, len(block))
                due = dest.tell() + 16*MIB
                progress(f'Распаковано {dest.tell()//MIB} МиБ')
            dest.write(block)
    except (zipfile.BadZipFile, lzma.LZMAError, zlib.error, NotImplementedError, EOFError) as exc:
        raise ValueError('Не удалось прочитать архив. Проверь формат, размер словаря и целостность.') from exc
    require(dest.tell(), 'Распакованный файл пуст.')


def unsparse(src, scratch, dest, tick, progress):
    # AOSP libsparse v1. Validate both the consumed input and the expanded length.
    _, major, _, hlen, clen, block, blocks, count, checksum = struct.unpack('<I4H4I', exact(src, 28))
    require(major == 1 and 28 <= hlen <= 4096 and 12 <= clen <= 4096
            and 4 <= block <= MIB and not block % 4 and 0 < count <= 2_000_000 and blocks,
            'Недопустимый заголовок Android sparse.')
    total = block*blocks
    space(scratch, total)
    exact(src, hlen-28)
    crc = 0
    zeros = bytes(MIB)
    due = 0
    for _ in range(count):
        tick()
        kind, _, length, size = struct.unpack_from('<HHII', exact(src, clen))
        length *= block
        require(dest.tell()+length <= total)
        if kind == 0xCAC4:
            require(not length and size == clen+4 and int.from_bytes(exact(src, 4), 'little') == crc,
                    'Не совпадает CRC32 блока Android sparse.')
            continue
        required = {0xCAC1:length, 0xCAC2:4, 0xCAC3:0}
        require(kind in required and size == clen + required[kind] and length,
                'Неизвестный или повреждённый блок Android sparse.')
        fill = None
        if kind == 0xCAC2:
            fill = exact(src, 4)*(min(MIB,length)//4)
        while length:
            tick()
            n = min(MIB, length)
            if dest.tell() >= due:
                space(scratch, n)
                due = dest.tell() + 16*MIB
                progress(f'Android sparse · {100*dest.tell()//total} %')
            if kind == 0xCAC3:
                data = zeros[:n]
                dest.seek(n, 1)
            else:
                data = fill[:n] if fill is not None else exact(src, n)
                dest.write(data)
            crc = zlib.crc32(data, crc)
            length -= n
    require(dest.tell() == total and not src.read(1), 'Не совпадает размер Android sparse.')
    require(not checksum or crc == checksum, 'Не совпадает CRC32 Android sparse.')
    dest.truncate(total)


def qcow(src, head, size):
    require(size >= 72)
    version, backing, length, bits, virtual, crypt = struct.unpack_from('>IQIIQI', head, 4)
    require(version in (2,3) and 9 <= bits <= 21 and size >= 1 << bits and 0 < virtual <= 1024**4,
            'Нужен автономный QCOW2 v2/v3 размером до 1 ТиБ.')
    require(not (backing or length or crypt), 'QCOW2 с базовым файлом или шифрованием не поддерживается.')
    offset = 72
    if version == 3:
        flags = struct.unpack_from('>Q', head, 72)[0]
        require(not flags & ~0x18, 'QCOW2 требует внешних данных, повреждён или использует неизвестные функции.')
        offset = struct.unpack_from('>I', head, 100)[0]
        require(offset >= 104 and offset%8 == 0)
    cluster = os.pread(src.fileno(),1 << bits,0)
    while offset+8 <= len(cluster):
        tag, n = struct.unpack_from('>II',cluster,offset)
        if not tag:
            require(n == 0)
            return virtual
        require(tag in (0x6803F857, 0x23852875), 'В QCOW2 есть внешняя ссылка или неподдерживаемое расширение.')
        offset += 8 + ((n+7)//8)*8
    raise ValueError('Повреждён заголовок QCOW2.')


def ext_prop(src, path, scratch, tick):
    # Fixed read-only command. The process sees only debugfs, libraries and one image fd.
    fd = src.fileno()
    cmd = ['/usr/bin/prlimit','--cpu=2','--as=536870912','--fsize=262144','--core=0','--',
           '/usr/bin/bwrap','--unshare-all','--die-with-parent','--new-session',
           '--ro-bind','/usr/lib','/usr/lib','--ro-bind','/usr/bin/debugfs','/debugfs',
           '--symlink','usr/lib','/lib','--symlink','usr/lib','/lib64','--proc','/proc','--dev','/dev',
           '--ro-bind',f'/proc/self/fd/{fd}','/image','/debugfs','-R','cat '+path,'/image']
    with tempfile.TemporaryFile(dir=scratch) as out:
        try:
            proc = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.DEVNULL,
                                    pass_fds=(fd,), env={'PATH':'/usr/bin','LC_ALL':'C'})
        except FileNotFoundError:
            return b''
        until = time.monotonic()+3
        with proc:
            try:
                while proc.poll() is None:
                    tick()
                    if time.monotonic() >= until:
                        return b''
                    time.sleep(.02)
            finally:
                if proc.poll() is None:
                    proc.kill()
            if proc.returncode:
                return b''
        out.seek(0)
        return out.read(262144)


def erofs_prop(src, path, head):
    """Read bounded plain/inline EROFS inodes. Never follow links or extra devices."""
    sb = head[1024:1152]
    block = 1 << sb[12]
    if not 512 <= block <= 65536 or struct.unpack_from('<I',sb,80)[0] & 0x180:
        return b''
    meta = struct.unpack_from('<I',sb,40)[0]*block
    nid = struct.unpack_from('<H',sb,14)[0]

    def read(offset,n):
        if not (0 <= offset < 1<<42 and 0 <= n <= 262144):
            return b''
        return os.pread(src.fileno(),n,offset)

    def contents(number, directory):
        pos = meta + number*32
        inode = read(pos,64)
        if len(inode) != 64:
            return b''
        fmt, attrs, mode = struct.unpack_from('<HHH',inode)
        layout = (fmt>>1)&7
        check_mode = stat.S_ISDIR if directory else stat.S_ISREG
        if not check_mode(mode) or layout not in (0,2):
            return b''
        n = struct.unpack_from('<Q' if fmt&1 else '<I',inode,8)[0]
        if n > 262144:
            return b''
        inline = n % block if layout == 2 else 0
        addr = struct.unpack_from('<I',inode,16)[0]*block
        data = read(addr,n-inline)
        if inline:
            tail = pos+(64 if fmt&1 else 32)+(attrs*4+8 if attrs else 0)
            data += read(tail,inline)
        return data if len(data) == n else b''

    def lookup(folder, name):
        for offset in range(0,len(folder),block):
            chunk = folder[offset:offset+block]
            if len(chunk) < 12:
                return None
            first = int.from_bytes(chunk[8:10], 'little')
            if first%12 or not 12 <= first <= len(chunk):
                return None
            for i in range(0,first,12):
                number, start = struct.unpack_from('<QH',chunk,i)
                end = struct.unpack_from('<H',chunk,i+20)[0] if i+12 < first else len(chunk)
                if first <= start < end <= len(chunk) and end-start <= 255+block:
                    if chunk[start:min(end,start+256)].split(b'\0',1)[0] == name:
                        return number
        return None

    for component in path.strip('/').encode().split(b'/'):
        nid = lookup(contents(nid,True),component)
        if nid is None:
            return b''
    return contents(nid,False)


def properties(data, path):
    props = {}
    for line in data.decode('utf-8','replace').splitlines():
        key, sep, value = line.partition('=')
        if sep and key.startswith('ro.') and len(key) <= 100:
            props[key] = clean(value)

    def get(*keys):
        return next((props[key] for key in keys if props.get(key)), '')

    if not props:
        return None
    if path == '/system/build.prop':
        role = 'system'
    elif path == '/vendor/build.prop' or any(k.startswith(('ro.vendor.build.', 'ro.product.vendor.')) for k in props):
        role = 'vendor'
    elif any(k.startswith(('ro.system.build.', 'ro.build.', 'ro.product.system.')) for k in props):
        role = 'system'
    else:
        return None
    abi = get(f'ro.{role}.product.cpu.abilist',f'ro.product.{role}.cpu.abilist',
              'ro.product.cpu.abilist','ro.product.cpu.abi','ro.bionic.arch',
              f'ro.{role}.product.cpu.abilist64').split(',')[0].strip().lower()
    arch = {'x86_64':'x86_64','x86':'x86','arm64-v8a':'arm64','aarch64':'arm64',
            'arm64':'arm64','armeabi-v7a':'arm','armeabi':'arm','arm':'arm'}.get(abi,'unknown')
    release = get(f'ro.{role}.build.version.release','ro.build.version.release')
    name = get('ro.lineage.version',f'ro.product.{role}.name','ro.product.name','ro.build.display.id')
    label = ' · '.join(x for x in ('Android '+release if release else 'Android',name) if x)
    return role, arch, label[:120]


def partition(src, head, size, path, fs, scratch, tick):
    if fs == 'ext4':
        shift, = struct.unpack_from('<I',head,1024+24)
        blocks, = struct.unpack_from('<I',head,1024+4)
        require(shift <= 6 and 0 < (blocks << (10+shift)) <= size, 'Неверный размер файловой системы ext4.')
        volume = head[1144:1160]
    else:
        shift = head[1036]
        blocks, = struct.unpack_from('<I',head,1060)
        require(9 <= shift <= 16 and 0 < (blocks << shift) <= size, 'Неверный размер файловой системы EROFS.')
        volume = head[1088:1104]
    label = clean(volume.split(b'\0',1)[0].decode('utf-8','replace'))
    for prop in ('/system/build.prop','/build.prop','/vendor/build.prop'):
        tick()
        data = ext_prop(src,prop,scratch,tick) if fs == 'ext4' else erofs_prop(src,prop,head)
        result = properties(data,prop)
        if result:
            kind, arch, build = result
            note = ('Для запуска system требуется совместимая среда Android.'
                    if kind == 'system' else 'Образ vendor подключается вместе с system.')
            return Image(path,kind,arch,build,size,note,fs)
    role = label.lower().removesuffix('_a').removesuffix('_b')
    if role in ('system','vendor'):
        return Image(path,role,'unknown',label,size,'Роль определена по метке. Архитектуру проверить не удалось.',fs)
    return Image(path,'filesystem','unknown',label,size,'Отдельная файловая система. Не удалось опознать раздел Android.',fs)


def identify(src, path, scratch, tick):
    size = os.fstat(src.fileno()).st_size
    head = os.pread(src.fileno(),65536,0)

    def make(kind,note,label='',fs=''):
        return Image(path,kind,'unknown',label,size,note,fs)

    if head.startswith(b'QFI\xfb'):
        virtual = qcow(src,head,size)
        return make('qcow2',f'Виртуальный диск · {virtual/(1024*MIB):.2f} ГиБ',fs='qcow2')
    if head.startswith((b'ANDROID!',b'VNDRBOOT')):
        return make('boot','Отдельный boot.img или vendor_boot.img. Нужны остальные разделы Android.')
    if head[4096:4100] == b'gDla' or head.startswith(b'gDla'):
        return make('super','Динамические разделы Android. Сначала извлеки system и vendor из super.img.')
    if head[32769:32774] == b'CD001':
        require(len(head) >= 32840)
        label = clean(head[32808:32840].decode('ascii','replace').strip('\x00 '))
        return make('iso','Образ оптического диска. Для запуска нужен загрузочный ISO.',label,'iso9660')
    if head[1080:1082] == b'\x53\xef' or head[1024:1028] == b'\xe2\xe1\xf5\xe0':
        require(len(head) >= 2048)
        fs = 'ext4' if head[1080:1082] == b'\x53\xef' else 'erofs'
        return partition(src,head,size,path,fs,scratch,tick)
    if head[512:520] == b'EFI PART' or head[4096:4104] == b'EFI PART':
        return make('disk','Таблица разделов GPT. Для запуска может понадобиться UEFI.',fs='gpt')
    if head[510:512] == b'\x55\xaa':
        entries = [head[i:i+16] for i in range(446,510,16)]
        if any(e[4] and e[0] in (0,128) and any(e[12:16]) for e in entries) or any(head[:446]):
            return make('disk','Загрузочный сектор с сигнатурой MBR. Загрузка зависит от содержимого.',fs='mbr')
    return make('unknown','Формат не распознан. Выбери GSI, раздел Android или загрузочный диск.')


def prepare(source, scratch, stop, progress):
    """Inspect one regular file. The caller owns scratch and keeps it until the VM stops."""
    deadline = time.monotonic()+900
    source, scratch = Path(source).absolute(), Path(scratch).absolute()

    def tick():
        if stop.is_set():
            raise Cancelled('Подготовка отменена.')
        require(time.monotonic() < deadline, 'Подготовка заняла больше 15 минут.')

    tick()
    require(not scratch.is_symlink() and scratch.is_dir() and not any(scratch.iterdir()),
            'Для образа нужна отдельная пустая временная папка.')
    owned = []

    def output(name):
        target = scratch/name
        fd = os.open(target,os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_NOFOLLOW,0o600)
        owned.append(target)
        return os.fdopen(fd,'wb')

    try:
        path = source
        with regular(path) as src:
            start = os.pread(src.fileno(),6,0)
            wrapper = next((w for w in (XZ,GZ,ZIP) if start.startswith(w)),None)
            if wrapper:
                with output('extracted.img') as out:
                    extract(src,wrapper,scratch,out,tick,progress)
                path = owned[-1]
        tick()
        with regular(path) as src:
            if os.pread(src.fileno(),4,0) == SPARSE:
                with output('expanded.img') as out:
                    unsparse(src,scratch,out,tick,progress)
                path = owned[-1]
        tick()
        progress('Определение формата и архитектуры…')
        with regular(path) as src:
            result = identify(src,path,scratch,tick)
        tick()
        if path in owned:
            owned.remove(path)
        return result
    finally:
        for tmp in owned:
            tmp.unlink(missing_ok=True)
