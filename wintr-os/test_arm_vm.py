"""Tests for ARM64 disk boot. The optional firmware checks use our own EFI app."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest
from unittest.mock import patch

import lsa_vm as vm

# A tiny freestanding EFI application. It announces successful execution on
# the firmware console and shuts the VM down via EFI_RESET_SHUTDOWN.
EFI_SOURCE = r"""
typedef unsigned long long Status;
typedef struct Console {
    void *reset;
    Status (*OutputString)(struct Console *,const unsigned short *);
} Console;
typedef struct Runtime {
    unsigned char header[24];
    void *before_reset[10];
    void (*ResetSystem)(unsigned int,Status,Status,void *);
} Runtime;
typedef struct Table {
    unsigned char header[24];
    void *vendor;
    unsigned int revision;
    void *in_handle, *input, *out_handle;
    Console *output;
    void *err_handle, *error;
    Runtime *runtime;
} Table;
Status efi_main(void *handle,Table *table) {
    table->output->OutputString(table->output,L"LSA_ARM64_OK\r\n");
    table->runtime->ResetSystem(2,0,0,(void *)0);
    return 0;
}
"""


class ArmConfiguration(unittest.TestCase):
    def test_require_uefi(self):
        for arch in ('arm','invalid','arm64'):
            with self.assertRaises(ValueError):
                vm.parameters('iso',1024,1,False,True,arch)

    def test_missing_kit(self):
        with patch.object(vm,'ARM_PREFIXES',()):
            self.assertFalse(vm.arm_available())
            with self.assertRaises(RuntimeError):
                vm.parameters('disk',1024,1,True,True,'arm64')

    def test_kit_layout(self):
        with tempfile.TemporaryDirectory() as root:
            usr = Path(root)/'usr'
            exe = usr/'bin/qemu-system-aarch64'
            exe.parent.mkdir(parents=True)
            exe.touch(mode=0o700)
            firmware = usr/'share/edk2/aarch64'
            firmware.mkdir(parents=True)
            with patch.object(vm,'ARM_PREFIXES',(usr,)):
                self.assertFalse(vm.arm_available())
                for name in ('QEMU_EFI.fd','QEMU_VARS.fd'):
                    with (firmware/name).open('wb') as file:
                        file.truncate(64*vm.MiB)
                self.assertEqual(vm.arm_paths()[0],str(exe))
                self.assertEqual(vm.arm_paths()[1],firmware/'QEMU_EFI.fd')

    def test_emulated_devices(self):
        kit = ('qemu-system-aarch64','code','vars','/usr/share/qemu')
        for kind,device in [('iso','scsi-cd'),('disk','virtio-blk-pci'),('qcow2','virtio-blk-pci')]:
            with patch.object(vm,'arm_paths',return_value=kit):
                args = vm.command(kind,1024,2,True,False,{1:7,2:8,3:9},vm.GiB,'arm64')
            line = ' '.join(args)
            for item in (device,'tcg','virtio-gpu-pci','usb-kbd','clipboard=off',
                         'pflash0=code','-nic none','-serial none','-monitor none','-sandbox on'):
                self.assertIn(item,line)
            self.assertNotIn('kvm',line)
            self.assertNotIn('virtfs',line)
            self.assertIn('"read-only": true',line)
            if kind=='iso':
                self.assertNotIn('drive=virtual',line)
            if kind=='qcow2':
                self.assertIn('"backing": null',line)


@unittest.skipUnless(vm.arm_available() and os.geteuid()!=0,'needs Wintr ARM64 kit')
class ArmSession(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.image = self.root/'arm.img'
        self.stop = threading.Event()

    def test_stop(self):
        source = b'\0' * vm.MiB
        self.image.write_bytes(source)
        timer = threading.Timer(.75,self.stop.set)
        self.addCleanup(timer.cancel)
        vm.run(self.image,'disk',self.root,self.stop,lambda message:timer.start(),
               arch='arm64',headless=True,cpus=1,ram=768)
        self.assertTrue(self.stop.is_set())
        self.assertEqual(list(self.root.iterdir()),[self.image])
        self.assertEqual(self.image.read_bytes(),source)

    def build(self, *args):
        subprocess.run(args,cwd=self.root,env=dict(os.environ,TMPDIR=str(self.root)),check=True,
                       stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,timeout=20)

    def guest(self, path, kind):
        serial = self.root/(kind+'.log')
        cmd = vm.command

        # Test-only serial output for the self-built guest. Normal LSA sessions
        # disable this interface and leave no console transcript.
        def capture(*args,**kwargs):
            result = cmd(*args,**kwargs)
            result[result.index('-serial')+1] = 'file:'+str(serial).replace(',',',,')
            return result
        before = hashlib.sha256(path.read_bytes()).digest()
        stop = threading.Event()
        timer = threading.Timer(30,stop.set)
        timer.start()
        try:
            with patch.object(vm,'command',capture):
                vm.run(path,kind,self.root,stop,lambda *_:None,arch='arm64',
                       headless=True,ram=768,cpus=1)
        finally:
            timer.cancel()
        self.assertFalse(stop.is_set())
        self.assertIn(b'LSA_ARM64_OK',serial.read_bytes())
        self.assertEqual(hashlib.sha256(path.read_bytes()).digest(),before)

    @unittest.skipUnless(all(shutil.which(x) for x in ('clang','lld-link','mkfs.fat','mmd','mcopy')),
                         'needs LLVM and FAT utilities')
    def test_efi_application(self):
        (self.root/'boot.c').write_text(EFI_SOURCE)
        self.build('clang','--target=aarch64-pc-windows-msvc','-fno-stack-protector',
                   '-fshort-wchar','-ffreestanding','-c','boot.c','-o','boot.obj')
        self.build('lld-link','/machine:arm64','/subsystem:efi_application','/entry:efi_main',
                   '/nodefaultlib','/out:BOOTAA64.EFI','boot.obj')
        with self.image.open('wb') as disk:
            disk.truncate(16*vm.MiB)
        self.build('mkfs.fat','-F16','arm.img')
        self.build('mmd','-i','arm.img','::/EFI','::/EFI/BOOT')
        self.build('mcopy','-i','arm.img','BOOTAA64.EFI','::/EFI/BOOT/BOOTAA64.EFI')
        self.guest(self.image,'disk')
        self.build(vm.IMAGE,'convert','-f','raw','-O','qcow2','arm.img','arm.qcow2')
        self.guest(self.root/'arm.qcow2','qcow2')
        if shutil.which('xorriso'):
            (self.root/'iso').mkdir()
            self.image.rename(self.root/'iso/arm.img')
            self.build('xorriso','-as','mkisofs','-e','arm.img','-no-emul-boot','-o','arm.iso','iso')
            self.guest(self.root/'arm.iso','iso')
