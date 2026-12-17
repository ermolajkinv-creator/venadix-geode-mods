#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""End-to-end pipe and negative tests with synthetic data, no firmware required."""
import os
import pathlib
import struct
import subprocess as sp
import tempfile
import stat
from pathlib import Path

BASE=Path(__file__).resolve().parents[2]

def test_copy():
    with tempfile.TemporaryDirectory() as work:
        d=pathlib.Path(work)
        exe=d/'copy'
        sp.run(['g++','-std=c++17','-O2',BASE/'app/jni/wintercopy.cpp','-o',exe],check=True)
        a,b=d/'old',d/'new'
        root=a/'files/root'
        out=b/'files/root'
        system=root/'System/Library/CoreServices'
        system.mkdir(parents=True)
        (b/'files').mkdir(parents=True)
        plist=system/'SystemVersion.plist'
        plist.write_bytes(b'bplist00\x00AB24B156X')
        app=root/'sbin/launchd'
        app.parent.mkdir()
        app.write_bytes(os.urandom(600001))
        app.chmod(0o4755)
        os.setxattr(app,'user.idroid.owner',bytes(range(8)))
        media=root/'private/var/mobile/Media'
        media.mkdir(parents=True)
        (media/'фото 1').write_bytes(b'local photo')
        os.link(media/'фото 1',media/'фото 2')
        os.symlink('private/var',root/'var')
        os.symlink('/never/follow',root/'abs')
        os.mkfifo(media/'fifo')
        (root/'System').chmod(0o555)
        def run(mode,data=None):
            return sp.run([exe,mode],input=data,cwd=a if mode=='send' else b,capture_output=True)
        wire=run('send')
        assert wire.returncode==0,wire.stderr
        assert run('receive',wire.stdout[:-7]).returncode!=0
        assert not out.exists() and not (b/'files/.winter-part').exists()
        # A receiver must not accept even a single ../ component.
        bad=wire.stdout[:16]+struct.pack('QQ',1,2)+b'..'+struct.pack('QQQ',448,0,0)
        assert b'invalid path' in run('receive',bad).stderr
        # A killed previous transfer may have left untrusted links in staging.
        stale=b/'files/.winter-part'
        stale.mkdir()
        (stale/'old').symlink_to(root)
        r=run('receive',wire.stdout)
        assert r.returncode==0,r.stderr
        new=out/'sbin/launchd'
        assert new.read_bytes()==app.read_bytes()
        assert new.stat().st_mode==app.stat().st_mode
        assert new.stat().st_mtime_ns==app.stat().st_mtime_ns
        assert os.getxattr(new,'user.idroid.owner')==bytes(range(8))
        assert os.readlink(out/'abs')=='/never/follow'
        assert (out/'var/mobile/Media/фото 1').samefile(out/'var/mobile/Media/фото 2')
        assert stat.S_ISFIFO((out/'var/mobile/Media/fifo').stat().st_mode)
        assert run('receive',wire.stdout).returncode!=0
        assert new.read_bytes()==app.read_bytes()
        plist.write_bytes(b'wrong build')
        assert run('send').returncode!=0
        for tree in [root,out]: (tree/'System').chmod(0o755)
        print('OK: transfer, metadata, links, refusal, interruption, traversal, stale stage, build check')

if __name__=='__main__':test_copy()
