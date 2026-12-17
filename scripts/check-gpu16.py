#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Validate a thin Metal bundle for iPhone14,7 / iOS 16.6.1 before APK packaging."""
from pathlib import Path
import plistlib
import struct
import sys


def require(ok, msg):
    if not ok:
        raise SystemExit("iOS 16 GPU: " + msg)


def check(folder):
    require((folder / "wire-version-3").is_file(), "wire v3 marker missing")
    info = plistlib.loads((folder / "Info.plist").read_bytes())
    require(info.get("CFBundleExecutable") == "reims-graphics", "invalid bundle executable")
    data = (folder / "reims-graphics").read_bytes()
    # Mach-O mach_header_64, load_command and nlist_64 layout from the platform ABI.
    magic, cpu, subtype, kind, ncmds, size = struct.unpack_from("<6I", data)
    require((magic, cpu, subtype & 0xffffff, kind) == (0xfeedfacf, 0x100000c, 2, 8),
            "expected an arm64e MH_BUNDLE")
    offset, end = 32, 32 + size
    require(end <= len(data), "truncated load commands")
    version = signed = symbols = False
    for _ in range(ncmds):
        cmd, step = struct.unpack_from("<II", data, offset)
        require(8 <= step <= end - offset, "invalid load command")
        if cmd == 0x32:  # LC_BUILD_VERSION
            platform, minimum = struct.unpack_from("<II", data, offset + 8)
            require(platform == 2 and minimum == 0x100000, "expected iOS 16.0 minimum")
            version = True
        if cmd == 0x1d:  # LC_CODE_SIGNATURE, signature verified by codesign at build time
            pos, length = struct.unpack_from("<II", data, offset + 8)
            signed = length > 0 and pos + length <= len(data)
        if cmd == 2:  # LC_SYMTAB
            pos, count, strings, length = struct.unpack_from("<4I", data, offset + 8)
            require(pos + count * 16 <= len(data) and strings + length <= len(data), "short symbol table")
            for i in range(count):
                key, flags = struct.unpack_from("<IB", data, pos + i * 16)
                if flags & 0x0e or not flags & 1:
                    continue
                require(key < length, "symbol outside string table")
                start = strings + key
                name = data[start:data.index(b"\0", start, strings + length)]
                require(name not in (b"_MTLLogStateErrorDomain", b"_MTLTensorDomain"),
                        "unresolved Metal domain " + repr(name))
            symbols = True
        offset += step
    require(offset == end and version and signed and symbols, "missing Mach-O metadata")
    print("iOS 16 Metal driver: arm64e, iOS 16.0, wire v3")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
