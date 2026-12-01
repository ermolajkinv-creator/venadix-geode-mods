"""Reassemble the locally signed ARM64 release, reusing uncompressed native libraries from Mozilla."""
import gzip
import hashlib
from pathlib import Path
import shutil
import struct
import sys
import zipfile

def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').digest()

def copy_exact(src, dest, length):
    while length:
        chunk = src.read(min(length, 1024*1024))
        if not chunk:
            raise EOFError('Short release data')
        dest.write(chunk)
        length -= len(chunk)

def pack(base,apk,delta):
    with zipfile.ZipFile(base) as library, zipfile.ZipFile(apk) as installed, apk.open('rb') as raw, gzip.open(delta,'wb') as out:
        out.write(digest(base)+digest(apk))
        for item in sorted(installed.infolist(),key=lambda i:i.header_offset):
            if item.compress_type != zipfile.ZIP_STORED or not item.filename.startswith('lib/'):
                continue
            name='jni/'+item.filename[4:]
            original=library.NameToInfo.get(name)
            if original is None or original.CRC!=item.CRC or original.file_size!=item.file_size:
                continue
            previous=raw.tell()
            raw.seek(item.header_offset+26)
            namesize,extra=struct.unpack('<HH',raw.read(4))
            start=item.header_offset+30+namesize+extra
            raw.seek(previous)
            key=name.encode()
            out.write(struct.pack('>HQ',len(key),start-previous)+key)
            copy_exact(raw,out,start-previous)
            raw.seek(item.compress_size,1)
        out.write(struct.pack('>HQ',0,apk.stat().st_size-raw.tell()))
        shutil.copyfileobj(raw,out)

def restore(base,apk,delta):
    with zipfile.ZipFile(base) as library,gzip.open(delta,'rb') as source,apk.open('wb') as out:
        if source.read(32)!=digest(base):
            raise ValueError('Wrong Mozilla AAR')
        expected=source.read(32)
        while True:
            size,span=struct.unpack('>HQ',source.read(10))
            name=source.read(size).decode()
            copy_exact(source,out,span)
            if not name:break
            with library.open(name) as native:
                shutil.copyfileobj(native,out)
    if expected!=digest(apk):
        raise ValueError('Release signature bytes differ')

if __name__=='__main__':
    method={'pack':pack,'restore':restore}[sys.argv[1]]
    method(*map(Path,sys.argv[2:]))
