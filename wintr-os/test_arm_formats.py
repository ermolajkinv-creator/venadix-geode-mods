"""Small synthetic disk images for PE/ELF architecture detection, with no mounting."""
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import tempfile
import threading
import unittest
from unittest.mock import patch

import lsa_formats as f


def elf(machine):
    data = bytearray(64)
    data[:7] = b'\x7fELF\x02\x01\x01'
    struct.pack_into('<HH',data,16,3,machine)
    return bytes(data)


def pe(machine):
    data = bytearray(512)
    data[:2] = b'MZ'
    struct.pack_into('<I',data,60,128)
    struct.pack_into('<4sH',data,128,b'PE\0\0',machine)
    struct.pack_into('<H',data,128+24,0x20b)
    struct.pack_into('<H',data,128+92,10)
    return bytes(data)


ARM = (b'BOOTAA64EFI',0xaa64)
X64 = (b'BOOTX64 EFI',0x8664)


def fat(*targets):
    raw = bytearray(512*64)
    struct.pack_into('<HBHBHHBH',raw,11,512,1,1,1,16,64,248,1)
    raw[510:512] = b'\x55\xaa'
    raw[512:536] = b'\xf8'+b'\xff'*23
    for sector, name in ((2,b'EFI        '),(3,b'BOOT       ')):
        struct.pack_into('<11sB14xH',raw,512*sector,name,16,sector)
    for i,(name,machine) in enumerate(targets):
        struct.pack_into('<11sB14xHI',raw,4*512+32*i,name,32,4+i,512)
        raw[(5+i)*512:(6+i)*512] = pe(machine)
    return bytes(raw)


def image(fmt,*targets):
    volume = fat(*targets)
    data = bytearray(65536)
    if fmt in ('mbr','gpt','sdk'):
        data[510:512] = b'\x55\xaa'
        struct.pack_into('<B3xII',data,450,0xef if fmt=='mbr' else 0xee,128,64)
        if fmt != 'mbr':
            data[512:520] = b'EFI PART'
            struct.pack_into('<QII',data,512+72,2,2,128)
            names = ['EFI'] if fmt=='gpt' else ['super','vbmeta_a']
            for i,name in enumerate(names):
                guid = bytes.fromhex('28732ac11ff8d211ba4b00a0c93ec93b') if name=='EFI' else bytes(range(16))
                struct.pack_into('<16s16xQQ8x72s',data,1024+i*128,guid,128+32*i,191,name.encode('utf-16le'))
    if fmt == 'iso':
        data[16*2048:16*2048+7] = b'\x01CD001\x01'
        data[17*2048:17*2048+30] = b'\x00CD001\x01EL TORITO SPECIFICATION'
        struct.pack_into('<I',data,17*2048+71,20)
        struct.pack_into('<BB28x2s',data,20*2048,1,0,b'\x55\xaa')
        struct.pack_into('<BBH',data,20*2048+64,0x91,0xef,1)
        struct.pack_into('<BB4xHI',data,20*2048+96,0x88,0,64,32)
    return data+volume


def erofs_linker():
    raw = bytearray(16384)
    struct.pack_into('<I8xBxH',raw,1024,0xe0f5e1e2,12,1)
    struct.pack_into('<II',raw,1060,4,1)
    for i,name in enumerate((b'system',b'bin',b'linker64')):
        at = 4096+32*(1+i*4)
        struct.pack_into('<HHH2xI',raw,at,4,0,stat.S_IFDIR,12+len(name))
        struct.pack_into('<QHBB',raw,at+32,5+i*4,12,1,0)
        raw[at+44:at+44+len(name)] = name
    at = 4096+32*13
    struct.pack_into('<HHH2xI',raw,at,4,0,stat.S_IFREG,64)
    raw[at+32:at+96] = elf(183)
    return raw


class ArmImages(unittest.TestCase):
    def setUp(self):
        self.home = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.work = self.home/'stage'
        self.work.mkdir(mode=0o700)
        self.source = self.home/'unrelated.name'
        self.stop = threading.Event()

    def inspect(self,data):
        self.source.write_bytes(data)
        return f.prepare(self.source,self.work,self.stop,lambda *_:None)

    def test_efi_disks(self):
        for fmt in ('mbr','gpt','iso'):
            for arch,target in (('arm64',ARM),('x86_64',X64)):
                with self.subTest(fmt=fmt,arch=arch):
                    result = self.inspect(image(fmt,target))
                    self.assertEqual(result.arch,arch)
                    self.assertEqual(result.fs,'iso9660' if fmt=='iso' else fmt)

    def test_ambiguous_mismatch_and_absent(self):
        for targets in ((ARM,X64), ((ARM[0],X64[1]),), (), ((X64[0],0x1234),)):
            self.assertEqual(self.inspect(image('mbr',*targets)).arch,'unknown')

    def test_invalid_fat_or_pe(self):
        for offset in (11,13,14,15,510,5*512,5*512+128,5*512+152,5*512+220):
            data = image('iso',ARM)
            data[65536+offset:65536+offset+2] = b'\0\0'
            self.assertEqual(self.inspect(data).arch,'unknown',offset)

    def test_emulator_disk(self):
        sdk = self.inspect(image('sdk'))
        self.assertEqual((sdk.kind,sdk.fs,sdk.arch),('disk','gpt','unknown'))
        self.assertIn('Android Emulator',sdk.note)

    def test_abilist64(self):
        for key in ('ro.product.cpu.abilist64','ro.product.system.cpu.abilist64','ro.system.product.cpu.abilist64'):
            result = f.properties((key+'=arm64-v8a\n').encode(),'/build.prop')
            self.assertEqual(result[:2],('system','arm64'))

    def test_erofs_linker(self):
        img = self.inspect(erofs_linker())
        self.assertEqual((img.kind,img.fs,img.arch),('system','erofs','arm64'))

    @unittest.skipUnless(f.zstd is not None, 'Requires Zstandard')
    def test_zstd(self):
        data = image('mbr',ARM)
        packed = f.zstd.compress(data)
        img = self.inspect(packed)
        self.assertEqual(img.arch,'arm64')
        self.assertEqual(img.path.read_bytes(),data)
        self.assertEqual(self.source.read_bytes(),packed)

    @unittest.skipUnless(f.zstd is not None, 'Requires Zstandard')
    def test_zstd_limits(self):
        packed = f.zstd.compress(image('mbr',ARM))
        for bad in (packed[:-3],packed+packed, f.ZST+b'bad data'):
            with self.assertRaises(ValueError):
                self.inspect(bad)
            self.assertFalse(any(self.work.iterdir()))
        with patch.object(f,'LIMIT',1024),self.assertRaises(ValueError):
            self.inspect(packed)
        self.assertFalse(any(self.work.iterdir()))

    @unittest.skipUnless(all(shutil.which(x) for x in ('mkfs.ext4','prlimit','bwrap','debugfs')),'ext4 tools')
    def test_ext_linker(self):
        bins = self.home/'root/system/bin'
        bins.mkdir(parents=True)
        (bins/'linker64').write_bytes(elf(183)+bytes(512*1024))
        with self.source.open('wb') as out:
            out.truncate(20*f.MIB)
        subprocess.run(['/usr/bin/mkfs.ext4','-q','-d',str(self.home/'root'),str(self.source)],check=True)
        img = f.prepare(self.source,self.work,self.stop,lambda *_:None)
        self.assertEqual((img.kind,img.fs,img.arch),('system','ext4','arm64'))


if __name__ == '__main__':
    unittest.main()
