"""Read Android resource entries without decoding or rebuilding TikTok's resource IDs."""

import struct


def u16(b, p):
    return struct.unpack_from("<H", b, p)[0]


def u32(b, p):
    return struct.unpack_from("<I", b, p)[0]


def put32(b, p, x):
    struct.pack_into("<I", b, p, x)


def chunks(b, start, end):
    p = start
    while p < end:
        tag, header, size = struct.unpack_from("<HHI", b, p)
        if header < 8 or size < header or p + size > end:
            raise ValueError(f"Bad resource chunk at {p}")
        yield p, tag, header, size
        p += size
    if p != end:
        raise ValueError("Unaligned resource chunk list")


class StringPool:
    def __init__(self, b, p):
        self.b, self.p = b, p
        self.header = u16(b, p + 2)
        self.count = u32(b, p + 8)
        self.styles = u32(b, p + 12)
        self.utf8 = bool(u32(b, p + 16) & 256)
        self.base = u32(b, p + 20) + p

    def text(self, i):
        if i >= self.count:
            raise ValueError("Invalid string index")
        p = self.base + u32(self.b, self.p + self.header + 4 * i)
        if self.utf8:
            p += 2 if self.b[p] & 128 else 1
            n = self.b[p]
            p += 1
            if n & 128:
                n = ((n & 127) << 8) + self.b[p]
                p += 1
            return bytes(self.b[p : p + n]).decode("utf-8", "replace")
        n = u16(self.b, p)
        p += 2
        if n & 32768:
            n = ((n & 32767) << 16) + u16(self.b, p)
            p += 2
        return bytes(self.b[p : p + 2 * n]).decode("utf-16le", "replace")

    def append(self, text):
        # Keep all old indices and offsets stable. Insert a new entry before style offsets.
        p = self.p
        b = self.b
        size = u32(b, p + 4)
        old = bytearray(b[p : p + size])
        styles_off = u32(old, 24)
        end = styles_off or size
        n = len(text.encode("utf-16le")) // 2
        if not text.isascii() or n >= 32768:
            raise ValueError("Expected an ASCII resource string below 32768 characters")
        if self.utf8:
            length = bytes([n]) if n < 128 else bytes([128 | (n >> 8), n & 255])
            data = length * 2 + text.encode() + b"\0"
        else:
            data = struct.pack("<H", n) + text.encode("utf-16le") + b"\0\0"
        data += b"\0" * (-len(data) % 4)
        offsets = self.header + 4 * self.count
        new = (
            old[:offsets]
            + struct.pack("<I", end - (self.base - p))
            + old[offsets:end]
            + data
            + old[end:]
        )
        put32(new, 4, len(new))
        put32(new, 8, self.count + 1)
        put32(new, 16, u32(old, 16) & ~1)
        put32(new, 20, self.base - p + 4)
        if styles_off:
            put32(new, 24, styles_off + 4 + len(data))
        return new


class Table:
    def __init__(self, data):
        self.b = bytearray(data)
        self.pool = None
        for p, t, h, size in chunks(self.b, u16(self.b, 2), len(self.b)):
            if t == 1:
                self.pool = StringPool(self.b, p)
                break
        if not self.pool:
            raise ValueError("Missing global string pool")

    def entries(self):
        b = self.b
        for package, t, ph, ps in chunks(b, u16(b, 2), len(b)):
            if t != 0x200:
                continue
            pid = u32(b, package + 8)
            offset = u32(b, package + 284) if ph >= 288 else 0
            for p, k, h, size in chunks(b, package + ph, package + ps):
                if k != 0x201:
                    continue
                tid = b[p + 8] + offset
                flag = b[p + 9]
                count = u32(b, p + 12)
                start = p + u32(b, p + 16)
                for i in range(count):
                    if flag & 1:
                        idx = u16(b, p + h + i * 4)
                        off = u16(b, p + h + i * 4 + 2) * 4
                    elif flag & 2:
                        idx = i
                        off = u16(b, p + h + i * 2)
                        if off == 0xFFFF:
                            continue
                        off *= 4
                    else:
                        idx = i
                        off = u32(b, p + h + i * 4)
                        if off == 0xFFFFFFFF:
                            continue
                    pos = start + off
                    ef = u16(b, pos + 2)
                    rid = (pid << 24) | (tid << 16) | idx
                    if ef & 8:
                        yield rid, ef >> 8, pos + 4, None
                    elif ef & 1:
                        first = pos + u16(b, pos)
                        amount = u32(b, pos + 12)
                        for j in range(amount):
                            item = first + 12 * j + 4
                            yield rid, b[item + 3], item + 4, u32(b, item - 4)
                    else:
                        val = pos + u16(b, pos)
                        yield rid, b[val + 3], val + 4, None

    def append_label(self, label):
        p = self.pool.p
        self.b[p : p + u32(self.b, p + 4)] = self.pool.append(label)
        put32(self.b, 4, len(self.b))
