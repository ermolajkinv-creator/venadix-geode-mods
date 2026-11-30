"""Material Winter tonal colors and shapes for compiled Android resources."""

from resources import StringPool, Table, chunks, put32, u16, u32

# Keep opaque white available for button labels. Darker primary fills support white text.
TONES = {
    0xFE2C55: 0x536BA6,
    0xFF3B5C: 0x586FAA,
    0xF1204A: 0x465B91,
    0x20D5EC: 0x8DDCEC,
    0x25F4EE: 0x9AE6DD,
    0x121212: 0x10141D,
    0x161823: 0x192132,
    0x1E1E1E: 0x1C2432,
    0x252525: 0x263041,
    0x2C2C2C: 0x2D394A,
    0x3A3A3A: 0x414C61,
    0xF8F8F8: 0xF2F5FC,
    0xF5F5F5: 0xECF1F9,
}
DIM = {
    0x0A0A0A: 0x0E1420,
    0x141414: 0x192231,
    0x1A1A1A: 0x1C2839,
    0x1F1F1F: 0x232E40,
    0x202020: 0x29354A,
    0x0D0F18: 0x0F1726,
}
LABEL = 0x7F11432D
LAUNCHER = 0x7F0E0002
VECTOR_IDS = {
    0x7F040C90: "winter_back",
    0x7F040C91: "winter_front",
    0x30010001: "winter_mono",
}


def surface_color(argb, palette):
    rgb = argb & 0xFFFFFF
    return (argb & 0xFF000000) | palette[rgb] if rgb in palette and argb >> 24 else argb


def recolor_table(source, name):
    t = Table(source)
    palette = TONES | (DIM if name.endswith("amoled-dim.arsc") else {})
    changed = 0
    labels = 0
    paths = {}
    themed_ids = set()
    attribute_refs = []
    for rid, typ, p, attribute in t.entries():
        v = u32(t.b, p)
        if 28 <= typ <= 31:
            new = surface_color(v, palette)
            if new != v:
                put32(t.b, p, new)
                changed += 1
                themed_ids.add(attribute if attribute is not None else rid)
        elif typ == 1 and attribute is not None:
            attribute_refs.append((attribute, v))
        elif typ == 3 and name == "resources.arsc":
            if rid == LABEL:
                if t.pool.text(v) != "TikTok":
                    raise ValueError("Unexpected launcher label")
                put32(t.b, p, t.pool.count)
                labels += 1
            if rid == LAUNCHER or rid in VECTOR_IDS:
                path = t.pool.text(v)
                paths[path] = VECTOR_IDS.get(rid, "launcher")
    if name == "resources.arsc":
        if not labels or not paths:
            raise ValueError("Base launcher resources do not match")
        t.append_label("WinterT")
    themed_ids.update(attr for attr, ref in attribute_refs if ref in themed_ids)
    return bytes(t.b), changed, paths, themed_ids


def dimension(value):
    multipliers = (1, 1 / 128, 1 / 32768, 1 / 8388608)
    mantissa = value >> 8
    if mantissa & (1 << 23):
        mantissa -= 1 << 24
    return mantissa * multipliers[(value >> 4) & 3]


# AAPT may strip attribute names from XML. The framework IDs remain stable.
ANDROID_ATTRS = {
    16843275: "centerColor",
    16843173: "color",
    16843166: "endColor",
    16843176: "radius",
    16843165: "startColor",
    16843041: "tint",
}
COLOR_ATTRS = {"color", "tint", "startColor", "endColor", "centerColor"}


def restyle_drawable(source, colors):
    if source[:2] != bytes((3, 0)):
        return None, False
    root = pool = None
    resource_map = []
    candidate = False
    corners, changes = [], {}
    for p, tag, header, size in chunks(source, u16(source, 2), len(source)):
        if tag == 1:
            pool = StringPool(source, p)
        elif tag == 0x180:
            resource_map = [u32(source, n) for n in range(p + header, p + size, 4)]
        if tag != 0x102:
            continue
        node = pool.text(u32(source, p + 20))
        if root is None:
            root = node
            if root not in ("shape", "selector", "ripple"):
                return None, False
        start = p + 16 + u16(source, p + 24)
        stride = u16(source, p + 26)
        for i in range(u16(source, p + 28)):
            a = start + i * stride
            index = u32(source, a + 4)
            attr_id = resource_map[index] if index < len(resource_map) else None
            name = ANDROID_ATTRS.get(attr_id) or pool.text(index)
            typ = source[a + 15]
            value = u32(source, a + 16)
            if node == "solid" and name == "color":
                candidate |= typ in (1, 2) and value in colors
                candidate |= 28 <= typ <= 31 and (value & 0xFFFFFF) in TONES
            elif (
                node == "corners"
                and name == "radius"
                and typ == 5
                and (value & 15) == 1
            ):
                radius = dimension(value)
                if 2 <= radius <= 12:
                    corners.append((a + 16, 12 if radius <= 6 else 16))
            if 28 <= typ <= 31 and name in COLOR_ATTRS:
                new = surface_color(value, TONES)
                if new != value:
                    changes[a + 16] = new
    rounded = root == "shape" and candidate and bool(corners)
    if rounded:
        for pos, dp in corners:
            changes[pos] = (dp << 8) | 1
    if not changes:
        return None, False
    result = bytearray(source)
    for pos, val in changes.items():
        put32(result, pos, val)
    return bytes(result), rounded
