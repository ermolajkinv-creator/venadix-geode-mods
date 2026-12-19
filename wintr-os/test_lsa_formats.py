"""Synthetic image fixtures only. Does not mount filesystems or boot guests."""
import bz2
import gzip
import lzma
import os
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import tempfile
import threading
import unittest
from unittest.mock import patch
import zipfile
import zlib

import lsa_formats as f


def sparse():
    raw = b'ANDROID!' + bytes(4088)
    fill = b'abcd'
    result = raw+fill*1024+bytes(4096)
    crc = zlib.crc32(result)
    header = struct.pack('<I4H4I',0xED26FF3A,1,0,28,12,4096,3,4,crc)

    def chunk(tag,n,data=b''):
        return struct.pack('<HHII',tag,0,n,len(data)+12)+data

    return (header+chunk(0xCAC1,1,raw)+chunk(0xCAC2,1,fill)+chunk(0xCAC3,1)
            +chunk(0xCAC4,0,struct.pack('<I',crc))), result


def erofs_image():
    image = bytearray(16384)
    struct.pack_into('<I8xBxH',image,1024,0xE0F5E1E2,12,1)
    struct.pack_into('<II',image,1060,4,1)

    def inode(index,mode,data):
        at = 4096+32*index
        struct.pack_into('<HHH2xI',image,at,4,0,mode,len(data))
        image[at+32:at+32+len(data)] = data

    inode(1,stat.S_IFDIR,struct.pack('<QHBB',4,12,1,0)+b'build.prop')
    inode(4,stat.S_IFREG,b'ro.build.version.release=16\nro.product.cpu.abi=arm64-v8a\n')
    return bytes(image)


class Formats(unittest.TestCase):
    def setUp(self):
        self.home = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.work = self.home/'stage'
        self.work.mkdir(mode=0o700)
        self.source = self.home/'-new, $(echo test) system.img'
        self.stop = threading.Event()

    def inspect(self,path=None,progress=lambda *_:None):
        return f.prepare(path or self.source,self.work,self.stop,progress)

    def test_device_links_and_nonempty_scratch(self):
        with self.assertRaises(ValueError):
            self.inspect(Path('/dev/null'))
        fifo = self.home/'pipe'
        os.mkfifo(fifo)
        with self.assertRaises(ValueError):
            self.inspect(fifo)
        self.source.write_bytes(b'ANDROID!')
        symlink = self.home/'alias'
        symlink.symlink_to(self.source)
        with self.assertRaises(ValueError):
            self.inspect(symlink)
        (self.work/'extracted.img').write_bytes(b'keep')
        with self.assertRaises(ValueError):
            self.inspect()
        self.assertEqual((self.work/'extracted.img').read_bytes(),b'keep')

    def test_disk_signatures(self):
        for data, kind in [(b'ANDROID!', 'boot'), (b'VNDRBOOT', 'boot'),
                           (bytes(4096)+b'gDla','super'),(bytes(512)+b'EFI PART','disk'),
                           (b'\xeb'+bytes(509)+b'\x55\xaa','disk'),(b'not an image','unknown'),
                           (bytes(32769)+b'CD001'+bytes(1000),'iso')]:
            self.source.write_bytes(data)
            media = self.inspect()
            self.assertEqual(media.kind,kind)
            self.assertEqual(media.path,self.source)
            self.assertEqual(media.size,len(data))
            self.assertFalse(any(self.work.iterdir()))

    def test_erofs(self):
        self.source.write_bytes(erofs_image())
        img = self.inspect()
        self.assertEqual((img.kind,img.fs,img.arch,img.label),('system','erofs','arm64','Android 16'))

    def test_xz_sparse(self):
        packed, original = sparse()
        self.source.write_bytes(lzma.compress(packed))
        before = self.source.read_bytes()
        img = self.inspect()
        self.assertEqual(img.path.read_bytes(),original)
        self.assertEqual(self.source.read_bytes(),before)
        self.assertEqual(img.path.stat().st_mode & 0o777,0o600)
        self.assertEqual(list(self.work.iterdir()),[img.path])

    def test_zip_single_and_multiple(self):
        for names in (('../system.img',), ('system.img','vendor.img'), ('other.txt',)):
            with zipfile.ZipFile(self.source,'w') as archive:
                for name in names:
                    archive.writestr(name,b'ANDROID!')
            with self.assertRaises(ValueError):
                self.inspect()
            self.assertFalse(any(self.work.iterdir()))
        self.assertFalse((self.home/'system.img').exists())
        with zipfile.ZipFile(self.source,'w',zipfile.ZIP_DEFLATED) as archive:
            archive.writestr('folder/a.gsi',erofs_image())
            archive.writestr('README.md',b'text')
        self.assertEqual(self.inspect().arch,'arm64')

    def test_gzip_and_cancel(self):
        self.source.write_bytes(gzip.compress(b'VNDRBOOT'+bytes(3*f.MIB)))
        with self.assertRaises(f.Cancelled):
            self.inspect(progress=lambda *_:self.stop.set())
        self.assertFalse(any(self.work.iterdir()))
        self.stop.clear()
        self.assertEqual(self.inspect().size,3*f.MIB+8)

    def test_bz2_bounds_and_trailing_data(self):
        body = b'ANDROID!' + bytes(3*f.MIB)
        archive = bz2.compress(body)
        for data in (archive[:-7],b'BZh9bad',archive+archive):
            self.source.write_bytes(data)
            with self.assertRaises(ValueError):
                self.inspect()
            self.assertFalse(any(self.work.iterdir()))
        self.source.write_bytes(archive)
        with patch.object(f,'LIMIT',f.MIB), self.assertRaises(ValueError):
            self.inspect()
        self.assertEqual(self.inspect().path.read_bytes(),body)
        self.assertEqual(self.source.read_bytes(),archive)

    def test_zip_disk_selection(self):
        for name in ('x.iso','guest.qcow2','disk.RAW','other.simg'):
            with zipfile.ZipFile(self.source,'w') as archive:
                archive.writestr('folder/'+name,b'ANDROID!')
                archive.writestr('system.img',b'ANDROID!')
            with self.assertRaises(ValueError):
                self.inspect()
            self.assertFalse(any(self.work.iterdir()))
        with zipfile.ZipFile(self.source,'w',zipfile.ZIP_DEFLATED) as archive:
            archive.writestr('test/live.ISO',bytes(32769)+b'CD001'+bytes(1000))
            archive.writestr('README.md',b'text')
        self.assertEqual(self.inspect().kind,'iso')

    def test_corruption(self):
        packed,_ = sparse()
        for data in (packed[:-1], packed[:30], packed[:-4]+b'BAD!', packed+b'trailing',
                     gzip.compress(b'VNDRBOOT')[:-2], lzma.compress(b'test')[:-5],
                     f.ZIP+bytes(32),f.SPARSE,f.XZ):
            self.source.write_bytes(data)
            with self.assertRaises(ValueError):
                self.inspect()
            self.assertFalse(any(self.work.iterdir()))

    def test_limits(self):
        self.source.write_bytes(gzip.compress(bytes(f.MIB)))
        with patch.object(f,'LIMIT',10), self.assertRaises(ValueError):
            self.inspect()
        with patch.object(f,'RESERVE',2**59), self.assertRaises(ValueError):
            self.inspect()
        self.assertFalse(any(self.work.iterdir()))

    def test_qcow_external_refusal(self):
        data = bytearray(65536)
        struct.pack_into('>4sIQIIQI',data,0,b'QFI\xfb',3,0,0,16,2**20,0)
        struct.pack_into('>I',data,100,104)
        for offset,mark in [(8,1),(16,1),(32,1),(79,4),(104,0x44)]:
            copy = bytearray(data)
            copy[offset] = mark
            self.source.write_bytes(copy)
            with self.assertRaises(ValueError):
                self.inspect()

    @unittest.skipUnless(shutil.which('qemu-img'),'requires qemu-img')
    def test_real_qcow(self):
        subprocess.run(['/usr/bin/qemu-img','create','-q','-f','qcow2',str(self.source),'8M'],check=True)
        self.assertEqual(self.inspect().kind,'qcow2')
        nextfile = self.home/'child.qcow2'
        subprocess.run(['/usr/bin/qemu-img','create','-q','-f','qcow2','-F','qcow2',
                        '-b',str(self.source),str(nextfile)],check=True)
        with self.assertRaises(ValueError):
            self.inspect(nextfile)

    @unittest.skipUnless(all(shutil.which(cmd) for cmd in ('mkfs.ext4','img2simg','bwrap','debugfs','prlimit')),
                         'requires ext4 and Android tools')
    def test_real_sparse_system(self):
        directory = self.home/'root/system'
        directory.mkdir(parents=True)
        (directory/'build.prop').write_text('ro.system.product.cpu.abilist=x86_64,x86\n'
                                             'ro.build.version.release=15\n')
        raw = self.home/'system.img'
        with raw.open('wb') as out:
            out.truncate(20*f.MIB)
        subprocess.run(['/usr/bin/mkfs.ext4','-q','-d',str(directory.parent),str(raw)],check=True)
        subprocess.run(['/usr/bin/img2simg',str(raw),str(self.source)],check=True)
        img = self.inspect()
        self.assertEqual((img.kind,img.arch,img.label),('system','x86_64','Android 15'))
        self.assertEqual(img.path.read_bytes(),raw.read_bytes())


if __name__ == '__main__':
    unittest.main()
