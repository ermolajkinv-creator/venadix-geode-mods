"""Compose the gallery's eye openings and fangs in the source level's coordinates."""
import math

from gallery_finish import ORBS, PROFILES, TEETH, shade


# Spacing is measured from the caption to one socket, in GD world units.
EYES = {
    "slaughterhouse":        (30, 135, 31, 1333, 1333, "slash"),
    "slaughterhouse 2":      (30, 135, 30, 1333, 36, "crooked"),
    "bloodbath":             (30, 135, 29, 1333, 1333, "slash"),
    "exasperation":          (30, 135, 29, 36, 36, "slash"),
    "my style 2":            (33, 139, 31, 84, 36, "crooked"),
}

def face_parts(title, drawing, caption, channels):
    source_eyes = [o for o in drawing if int(o[1]) in ORBS]
    if len(source_eyes) != (0 if title in EYES else 2):
        raise ValueError(f"Review eye placement in {title}")
    material = channels.get(PROFILES[title][1], {})
    accent = (181, 215, 237) if title=="my style 2" else tuple(int(material.get(k, 255)) for k in (1, 2, 3))
    # The enamel can be very dark while the outlines still carry the source hue.
    cx = caption-5.6 if title=="my style 2" else caption
    parts = []
    sizes = {3638: (40, 40), 3628: (30, 30), 693: (30, 30), 3828: (16, 16)}

    def shape(oid, x, y, width, height, angle, light, z):
        w, h = sizes[oid]
        parts.append({1: str(oid), 2: f"{cx+x:.4f}", 3: f"{y:.4f}", 6: f"{angle:.4f}",
                      24: "11", 25: str(z), 128: f"{width/w:.5f}", 129: f"{height/h:.5f}",
                      21: "1011", 41: "1", 43: shade(accent, light), 96: "1", 64: "1", 67: "1"})

    def line(x, y, u, v, thick, light, z):
        shape(3638, (x+u)/2, (y+v)/2, math.hypot(u-x, v-y), thick,
              math.degrees(math.atan2(y-v, u-x)), light, z)

    def tooth(x, base, width, depth, down, light):
        sign = -1 if down else 1
        rot = 180 if down else 0
        shape(3628, x, base+sign*depth/2, width, depth, rot, light, 94)
        shape(3628, x, base+sign*depth*.42, width*.71, depth*.84, rot, .12, 95)
        line(x-width*.31, base+sign*.7, x-width*.055, base+sign*depth*.65, .8, .89, 96)

    if title=="my style 2":
        eye_y, radius, ceiling, depth, count = 139, 65, 119, 23, 5
        top = eye_y + 19
        base = ceiling-depth
        # A broad central brow and a stepped cheek at either end of the mouth.
        shape(3638, 0, (base+top)/2, radius*2-16, top-base, 0, .10, 77)
        for side in (-1, 1):
            shape(3638, side*(radius-6), (top+ceiling)/2, 12, top-ceiling, 0, .14, 78)
            line(side*(radius-2), top-2, side*(radius-2), ceiling+4, 1.45, .60, 80)
            line(side*(radius-2), ceiling+4, side*(radius-12), ceiling-5, 2.0, .73, 80)
            line(side*radius, top, side*14, eye_y+9, 2.3, .72, 80)
        mouth_w = radius*1.62
        shape(3638, 0, (base+ceiling)/2, mouth_w, depth, 0, .018, 81)
        line(-mouth_w/2, ceiling, mouth_w/2, ceiling, 1.8, .71, 92)
        line(-mouth_w/2+3, base, mouth_w/2-3, base, 1, .50, 92)
        step = mouth_w/count
        for i in range(count):
            x = (i-(count-1)/2)*step
            fang_depth = depth*(.82 if i in (0, count-1) else .42 if i%2 else .60)
            tooth(x, ceiling, step*.83, fang_depth, True, .95)
        for x in (-mouth_w*.30, mouth_w*.30):
            tooth(x, base, step*.54, depth*.29, False, .64)

    def lid(x, y, width, side, expression):
        if expression == "crooked" and side > 0:
            return
        if expression == "crooked":
            shape(3638, x, y+width*.29, width, width*.42, 0, .105, 107)
            line(x-width*.49, y+width*.08, x+width*.49, y+width*.08, 1, .62, 108)
        else:
            outer, inner = .31*width, -.20*width
            shape(3638, x, y+(width*.5+outer)/2, width, width*.5-outer, 0, .10, 107)
            if side < 0:
                shape(693, x, y+(outer+inner)/2, outer-inner, width, -90, .10, 107)
            else:
                shape(693, x, y+(outer+inner)/2, width, outer-inner, 180, .10, 107)
            line(x+side*width*.5, y+outer, x-side*width*.5, y+inner, 1.45, .65, 108)

    def socket(x, y, width, side, expression, orb):
        shape(3828, x, y, width*1.48, width*1.48, 0, .72, 99)
        shape(3638, x, y, width, width, 0, .74, 100)
        shape(3638, x, y, width-2.3, width-2.3, 0, .045, 101)
        diameter = width*.87
        scale = diameter/(32 if orb == 1333 else 30)
        parts.append({1: str(orb), 2: f"{cx+x:.4f}", 3: f"{y:.4f}",
                      24: "11", 25: "105", 128: f"{scale:.5f}", 129: f"{scale:.5f}"})
        lid(x, y, width, side, expression)

    if title in EYES:
        gap, y, width, left, right, expression = EYES[title]
        for side, orb in ((-1, left), (1, right)):
            socket(side*gap, y, width, side, expression, orb)

    # Trace the physical down-facing teeth once per column. Multiple meshes
    # often describe one spike. Keep the decoration strictly inside its taper.
    candidates = {}
    for o in drawing:
        oid = int(o[1])
        if oid not in TEETH:
            continue
        rotation = float(o.get(6, 0))
        if math.cos(math.radians(rotation))*(-1 if o.get(5) == "1" else 1) > -.999:
            continue
        x, y = float(o[2])-cx, float(o[3])
        if y > (193 if title=="cataclysm" else 90):
            continue
        w, h = TEETH[oid]
        w *= float(o.get(128, o.get(32, 1)))
        h *= float(o.get(129, o.get(32, 1)))
        col = min((u for u in candidates if abs(x-u)<4), default=x, key=lambda u: abs(x-u))
        if col not in candidates or h > candidates[col][3]:
            candidates[col] = (x, y, w, h)
    for x, y, w, h in candidates.values():
        tooth(x, y+h*.40, w*.76, h*.81, True, .74)
    if not candidates and title!="my style 2":
        raise ValueError(f"Missing jaw in {title}")
    return parts
