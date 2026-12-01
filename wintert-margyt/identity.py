"""Assign WinterT a separate Android app, resource and provider namespace."""

import struct

from resources import StringPool, chunks, put32, u16, u32

ORIGINAL = "com.zhiliaoapp.musically"
PACKAGE = "com.wintersnowgd.wintert"


def owned_name(value):
    if value == ORIGINAL or value.startswith(ORIGINAL + "."):
        return PACKAGE + value[len(ORIGINAL) :]
    return value


def new_attribute(parent, element, key, value):
    if element in {"application", "activity", "activity-alias"} and key == "label" and value == "MargyT":
        return "WinterT"
    if element == "manifest" and key == "package":
        return owned_name(value)
    if parent == "application" and element == "provider" and key == "authorities":
        # The base also declares two authorities that do not start with the app ID.
        authorities = []
        for authority in value.split(";"):
            renamed = owned_name(authority)
            authorities.append(
                renamed if renamed != authority else PACKAGE + "." + authority
            )
        return ";".join(authorities)
    if (
        element in {"permission", "uses-permission", "action", "category"}
        and key == "name"
    ):
        return owned_name(value)
    if key in {"permission", "readPermission", "writePermission", "taskAffinity"}:
        return owned_name(value)
    if element == "data" and key in {"host", "scheme"}:
        if value == "cct." + ORIGINAL:
            return "cct." + PACKAGE
        return owned_name(value)
    return value


def separate_manifest(data):
    header = u16(data, 2)
    result = []
    stack = []
    new_ids = {}
    shared_uid_removed = renamed_package = False
    for p, tag, _, size in chunks(data, header, len(data)):
        node = bytearray(data[p : p + size])
        if tag == 1:
            pool_slot = len(result)
            pool = StringPool(node, 0)
        elif tag == 0x103:
            stack.pop()
        elif tag == 0x102:
            element = pool.text(u32(node, 20))
            parent = stack[-1] if stack else None
            stack.append(element)
            start, stride, count = 16 + u16(node, 24), u16(node, 26), u16(node, 28)
            for i in reversed(range(count)):
                attr = start + i * stride
                key = pool.text(u32(node, attr + 4))
                if element == "manifest" and key == "sharedUserId":
                    del node[attr : attr + stride]
                    struct.pack_into("<H", node, 28, count - 1)
                    for special in (
                        30,
                        32,
                        34,
                    ):  # Android's one-based id/class/style indices.
                        index = u16(node, special)
                        if index >= i + 1:
                            struct.pack_into(
                                "<H", node, special, 0 if index == i + 1 else index - 1
                            )
                    put32(node, 4, len(node))
                    shared_uid_removed = True
                elif element == "manifest" and key == "versionCode":
                    if u32(node, attr + 16) != 2024709030:
                        raise ValueError("Unexpected upstream version")
                    put32(node, attr + 16, 2024709036)
                elif element == "activity-alias" and key in {"icon", "roundIcon"}:
                    put32(node, attr + 16, 0x7f0e0002)
                elif node[attr + 15] == 3:
                    old = pool.text(u32(node, attr + 16))
                    new = new_attribute(parent, element, key, old)
                    if new != old:
                        idx = new_ids.setdefault(new, pool.count + len(new_ids))
                        put32(node, attr + 16, idx)
                        if u32(node, attr + 8) != 0xFFFFFFFF:
                            put32(node, attr + 8, idx)
                        if element == "manifest" and key == "package":
                            renamed_package = True
        result.append(node)
    if stack or not renamed_package:
        raise ValueError("Unexpected base manifest")
    # Keep query declarations and class names intact even when they share string indices.
    for text in new_ids:
        result[pool_slot] = StringPool(result[pool_slot], 0).append(text)
    manifest = bytearray(data[:header]) + b"".join(result)
    put32(manifest, 4, len(manifest))
    return bytes(manifest)


def separate_table(data):
    result = bytearray(data)

    def replace_name(pos):
        name = bytes(result[pos : pos + 256]).decode("utf-16le").split("\0", 1)[0]
        replacement = owned_name(name)
        if name != replacement:
            result[pos : pos + 256] = replacement.encode("utf-16le").ljust(256, b"\x00")

    for pos, tag, header, size in chunks(data, u16(data, 2), len(data)):
        if tag == 0x200:
            replace_name(pos + 12)
            for entry, kind, eh, es in chunks(data, pos + header, pos + size):
                if (
                    kind == 0x203
                ):  # ResTable_lib_entry contains a package ID and a package name.
                    for name in range(entry + eh + 4, entry + es, 260):
                        replace_name(name)
    return bytes(result)
