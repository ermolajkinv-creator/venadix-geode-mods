"""Original Winter Glow UI artwork. Sizes passed to this module are native pixels."""

import csv
from dataclasses import dataclass
from functools import lru_cache
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

ROOT = Path(__file__).parent
FONTS = ROOT / "fonts"
CODES = json.loads((FONTS / "lucide-codepoints.json").read_text())
SMOOTH = Image.Resampling.LANCZOS
NAVY = (10, 27, 53)
ICE = (149, 221, 248)
WHITE = (235, 253, 255)


@dataclass(frozen=True)
class Frame:
    sheet: str
    name: str
    hd: tuple[int, int]
    uhd: tuple[int, int]
    style: str
    symbol: str
    caption: str

    def size(self, scale):
        if scale == 4:
            return self.uhd
        if scale == 2:
            return self.hd
        return tuple((n + 1) // 2 for n in self.hd)


def frames():
    with (ROOT / "frames.tsv").open() as file:
        return [
            Frame(
                r["sheet"],
                r["frame"],
                (int(r["hd_width"]), int(r["hd_height"])),
                (int(r["uhd_width"]), int(r["uhd_height"])),
                r["style"],
                r["symbol"] or "",
                r["caption"] or "",
            )
            for r in csv.DictReader(file, delimiter="\t")
        ]


@lru_cache(maxsize=32)
def font(name, size):
    return ImageFont.truetype(str(FONTS / name), size)


@lru_cache(maxsize=512)
def mark(text, icon, width, height, typeface="BarlowCondensed-ExtraBold.ttf"):
    face = font("Lucide-UI.ttf" if icon else typeface, 160)
    left, top, right, bottom = face.getbbox(text)
    mask = Image.new("L", (max(1, right - left), max(1, bottom - top)))
    ImageDraw.Draw(mask).text((-left, -top), text, font=face, fill=255)
    factor = min(width / mask.width, height / mask.height)
    return mask.resize(
        (max(1, round(mask.width * factor)), max(1, round(mask.height * factor))), SMOOTH
    )


def place_mark(im, mask, cx, cy, tint=WHITE):
    x, y = round(cx - mask.width / 2), round(cy - mask.height / 2)
    shadow = max(1, round(min(im.size) * 0.018))
    im.paste(NAVY, (x, y + shadow), mask)
    im.paste(tint, (x, y), mask)


def symbol(im, key, cx, cy, w, h, ink=WHITE):
    name, _, mode = key.partition(":")
    w, h = max(1, round(w)), max(1, round(h))
    if name.startswith("triangle-"):
        mask = Image.new("L", (w, h))
        triangle = (
            [(0, h // 2), (w - 1, 0), (w - 1, h - 1)]
            if name == "triangle-left"
            else (
                [(0, 0), (w - 1, h // 2), (0, h - 1)]
                if name == "triangle-right"
                else [(0, 0), (w - 1, 0), (w // 2, h - 1)]
            )
        )
        ImageDraw.Draw(mask).polygon(triangle, fill=255)
    else:
        mask = mark(chr(CODES[name]), True, w, h)
    place_mark(im, mask, cx, cy, ink)
    if mode == "off":
        ImageDraw.Draw(im).line(
            (cx - w * 0.54, cy + h * 0.52, cx + w * 0.54, cy - h * 0.52),
            fill=(255, 158, 181),
            width=max(1, round(w * 0.11)),
        )


def lettering(im, text, cx, cy, w, h, color=WHITE):
    mask = mark(text, False, max(1, round(w)), max(1, round(h)))
    place_mark(im, mask, cx, cy, color)


def bevel(draw, w, h, inset, cut, color):
    x, y = inset, inset
    r, b = w - 1 - inset, h - 1 - inset
    cut = min(cut, (r - x) / 2, (b - y) / 2)
    draw.polygon(
        [
            (x + cut, y),
            (r - cut, y),
            (r, y + cut),
            (r, b - cut),
            (r - cut, b),
            (x + cut, b),
            (x, b - cut),
            (x, y + cut),
        ],
        fill=color,
    )


def plate(size, style):
    w, h = size
    u = min(size)
    im = Image.new("RGBA", size)
    d = ImageDraw.Draw(im)
    tile = style in ("tile", "tab-on", "tab-off", "check-on", "check-off")
    dim = style in ("inactive", "check-off", "tab-off")
    danger = style == "alert"
    rim = (123, 160, 186) if dim else (254, 166, 188) if danger else ICE
    body = (40, 61, 82) if dim else (77, 42, 66) if danger else (27, 75, 110)
    lit = (51, 77, 95) if dim else (119, 59, 81) if danger else (48, 107, 143)
    if style in ("active", "check-on", "tab-on"):
        body, lit, rim = (22, 111, 141), (47, 152, 174), (200, 255, 251)
    cut = u * (0.12 if tile else 0.26)
    for fraction, color in [
        (0, NAVY),
        (0.032, rim),
        (0.058, (37, 71, 97)),
        (0.089, lit),
        (0.106, body),
    ]:
        bevel(d, w, h, fraction * u, max(1, cut - fraction * u * 0.45), color)
    d.line(
        [(w * 0.18, h * 0.24), (w * 0.30, h * 0.12), (w * 0.58, h * 0.12)],
        fill=rim,
        width=max(1, round(u * 0.013)),
    )
    d.line(
        [(w * 0.68, h * 0.88), (w * 0.78, h * 0.88), (w * 0.88, h * 0.78)],
        fill=lit,
        width=max(1, round(u * 0.018)),
    )
    return im


def facet_tile(im, seed):
    w, h = im.size
    d = ImageDraw.Draw(im)
    peaks = [0.43, 0.36, 0.49, 0.32, 0.40]
    tip = peaks[seed % len(peaks)]
    d.polygon(
        [
            (w * 0.115, h * 0.59),
            (w * 0.32, h * 0.45),
            (w * 0.47, h * 0.60),
            (w * 0.68, h * tip),
            (w * 0.89, h * 0.54),
            (w * 0.89, h * 0.80),
            (w * 0.11, h * 0.80),
        ],
        fill=(36, 92, 124),
    )
    d.polygon([(w * 0.47, h * 0.60), (w * 0.68, h * tip), (w * 0.60, h * 0.58)], fill=(71, 130, 157))
    d.line(
        [(w * 0.17, h * 0.68), (w * 0.82, h * 0.68)],
        fill=(94, 165, 187),
        width=max(1, round(h * 0.008)),
    )
    for x, y in [(0.23, 0.27), (0.79, 0.34), (0.70, 0.18)]:
        cx, cy = w * x, h * y
        r = max(1, h * 0.012)
        d.polygon(
            [(cx - r, cy), (cx, cy - r * 1.5), (cx + r, cy), (cx, cy + r * 1.5)], fill=(157, 220, 235)
        )


def arrows(size, direction, variant):
    # Draw along the horizontal axis first. Each speed and half-step gets its own silhouette.
    w, h = size if direction in ("left", "right") else size[::-1]
    im = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(im)
    count = int(variant) if variant != "split" else 1
    left = w * 0.07
    step = w * 0.86 / (1 + (count - 1) * 0.58)
    for i in range(count):
        x = left + i * 0.58 * step
        pts = [(x, h * 0.10), (x + step, h * 0.50), (x, h * 0.90)]
        d.polygon(pts, fill=NAVY)
        d.polygon(
            [(x + 0.07 * step, h * 0.19), (x + step * 0.85, h * 0.50), (x + 0.07 * step, h * 0.80)],
            fill=ICE if i == 0 else WHITE,
        )
    if variant == "split":
        d.line(
            (w * 0.13, h * 0.50, w * 0.83, h * 0.50), fill=(31, 75, 106), width=max(1, round(h * 0.08))
        )
    if direction == "left":
        return ImageOps.mirror(im)
    if direction == "up":
        return im.transpose(Image.Transpose.ROTATE_90)
    if direction == "down":
        return im.transpose(Image.Transpose.ROTATE_270)
    return im


def coin(frame):
    w, h = frame.uhd
    im = Image.new("RGBA", (w, h))
    draw = ImageDraw.Draw(im)
    user = frame.symbol.startswith("user")

    def bounds(inset):
        return (w * inset, h * inset, (w - 1) * (1 - inset), (h - 1) * (1 - inset))

    def emblem(color):
        if user:
            # The user coin remains identifiable by the C even with its colour disabled.
            box = (w * 0.25, h * 0.245, w * 0.75, h * 0.755)
            draw.arc(box, 43, 317, fill=color, width=max(2, round(w * 0.100)))
        else:
            pts = []
            for i in range(10):
                angle = i * math.pi / 5 - math.pi / 2
                radius = 0.29 if i % 2 == 0 else 0.135
                pts.append((w * (0.5 + radius * math.cos(angle)), h * (0.5 + radius * math.sin(angle))))
            draw.polygon(pts, fill=color)

    for inset, color in [
        (0, NAVY),
        (0.038, (228, 251, 255)),
        (0.082, (73, 118, 149)),
        (0.125, (176, 225, 245) if user else (255, 218, 132)),
        (0.18, (111, 172, 207) if user else (233, 177, 87)),
    ]:
        draw.ellipse(bounds(inset), fill=color)
    draw.arc(bounds(0.06), 185, 280, fill=WHITE, width=max(1, round(w * 0.027)))
    emblem((32, 75, 115) if user else (113, 73, 40))
    if frame.symbol == "gray":
        gray = ImageOps.grayscale(im).point(lambda value: value * 2 // 3)
        return Image.merge("RGBA", (gray, gray, gray, im.getchannel("A")))
    return im


def checkpoint(frame):
    im = plate(frame.uhd, "button")
    draw = ImageDraw.Draw(im)
    cx, cy = im.width / 2, im.height / 2
    width, height = im.height * 0.18, im.height * 0.34
    for factor, color in [(1.06, NAVY), (1, WHITE), (0.84, (118, 239, 217))]:
        dx, dy = width * factor, height * factor
        draw.polygon([(cx, cy - dy), (cx + dx, cy), (cx, cy + dy), (cx - dx, cy)], fill=color)
    draw.polygon(
        [
            (cx, cy - height * 0.84),
            (cx + width * 0.84, cy),
            (cx, cy + height * 0.84),
            (cx + width * 0.25, cy),
        ],
        fill=(48, 167, 182),
    )
    return im


def render(frame):
    size = frame.uhd
    w, h = size
    style = frame.style
    if style == "coin":
        return coin(frame)
    if style == "checkpoint":
        return checkpoint(frame)
    if style == "arrows":
        return arrows(size, frame.symbol, frame.caption)
    if style == "title":
        im = Image.new("RGBA", size)
        d = ImageDraw.Draw(im)
        for inset, color in [(0, NAVY), (0.035, ICE), (0.064, (51, 107, 146)), (0.095, (22, 53, 83))]:
            bevel(d, w, h, inset * h, h * 0.44 - inset * h, color)
        for side in (0.055, 0.945):
            x, y = side * w, h * 0.5
            d.polygon(
                [(x - h * 0.10, y), (x, y - h * 0.17), (x + h * 0.10, y), (x, y + h * 0.17)], fill=ICE
            )
        lettering(im, frame.caption, w * 0.5, h * 0.48, w * 0.79, h * 0.59)
        return im
    if style == "banner":
        im = Image.new("RGBA", size)
        mask = mark(frame.caption, False, round(w * 0.91), round(h * 0.78))
        pos = ((w - mask.width) // 2, (h - mask.height) // 2)
        border = Image.new("L", size)
        border.paste(mask, pos)
        outline = border.filter(ImageFilter.MaxFilter(max(3, 2 * round(h * 0.034) + 1)))
        glow = outline.filter(ImageFilter.GaussianBlur(h * 0.042)).point(lambda p: p * 3 // 5)
        im.paste((91, 188, 235), (0, 0), glow)
        im.paste(NAVY, (0, 0), outline)
        text_fill = Image.new("RGB", size)
        draw = ImageDraw.Draw(text_fill)
        for y in range(h):
            t = y / max(1, h - 1)
            c = tuple(round(a + (b - a) * t) for a, b in zip(WHITE, (111, 205, 245)))
            draw.line((0, y, w, y), fill=c)
        im.paste(text_fill, (0, 0), border)
        return im
    if style in ("bare", "tool-tab"):
        im = Image.new("RGBA", size)
        if style == "bare":
            arrow_tints = {
                "GJ_arrow_01_001.png": (174, 239, 250),
                "GJ_arrow_02_001.png": (176, 250, 212),
                "GJ_arrow_03_001.png": (203, 187, 250),
            }
            symbol(
                im,
                frame.symbol,
                w * 0.5,
                h * 0.48,
                w * 0.85,
                h * 0.86,
                arrow_tints.get(frame.name, WHITE),
            )
        else:
            symbol(im, frame.symbol, w * 0.5, h * 0.29, w * 0.58, h * 0.47, ICE)
            lettering(im, frame.caption, w * 0.5, h * 0.77, w * 0.92, h * 0.34)
        return im
    if style == "touch":
        im = plate(size, "tab-off")
        im.putalpha(im.getchannel("A").point(lambda a: a * 2 // 3))
        symbol(im, frame.symbol, w * 0.50, h * 0.49, w * 0.48, h * 0.47, (215, 241, 250))
        return im
    im = plate(size, style)
    if style == "tile":
        facet_tile(im, sum(frame.name.encode()))
        symbol(im, frame.symbol, w * 0.50, h * 0.411, w * 0.44, h * 0.43)
        lettering(im, frame.caption, w * 0.5, h * 0.765, w * 0.77, h * 0.136)
    elif style == "check-on":
        symbol(im, "check", w * 0.5, h * 0.49, w * 0.76, h * 0.68)
    elif style not in ("check-off", "tab-off", "tab-on"):
        tint = (135, 174, 192) if style == "inactive" else WHITE
        symbol(im, frame.symbol, w * 0.50, h * 0.485, w * 0.55, h * 0.53, tint)
    return im


# Source canvases use the same logical dimensions as GD's nine-slice resources.
# The center and the middle of each edge stay uniform when stretched over a large popup.
PANEL_COLORS = [
    (30, 62, 91),
    (33, 63, 111),
    (30, 83, 85),
    (58, 56, 99),
    (43, 51, 68),
    (173, 202, 214),
    (0, 0, 0, 0),
]
BUTTON_COLORS = [
    (33, 121, 124),
    (42, 127, 165),
    (100, 86, 153),
    (77, 89, 105),
    (63, 91, 119),
    (153, 65, 88),
]


def surface(side, scale, body, panel):
    w = side * 4
    im = Image.new("RGBA", (w, w))
    d = ImageDraw.Draw(im)
    for inset, cut, ink in [
        (0, 7, NAVY),
        (0.95, 6.4, ICE),
        (1.8, 5.8, (42, 82, 111)),
        (2.6, 5, (116, 175, 198)),
        (3.5, 4.2, body),
    ]:
        bevel(d, w, w, inset * 4, cut * 4, ink)
    if body[-1] and not panel:
        d.line((8 * 4, 4 * 4, w - 8 * 4, 4 * 4), fill=(163, 222, 234), width=4)
    return im.resize((side * scale, side * scale), SMOOTH)


def progress(scale):
    w, h = 1360, 80
    im = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(im)
    # GD tints this mask and crops it at the player's percentage.
    d.rounded_rectangle((0, 0, w - 1, h - 1), radius=h // 2, fill=(160, 196, 217))
    d.rounded_rectangle((4, 4, w - 5, h - 5), radius=(h - 8) // 2, fill=(234, 249, 255))
    d.line((h * 0.53, 6, w - h * 0.53, 6), fill=WHITE, width=3)
    return im.resize((340 * scale, 20 * scale), SMOOTH)


def slider(name, w, h, scale):
    im = Image.new("RGBA", (w * 4, h * 4))
    d = ImageDraw.Draw(im)
    x, y = im.size
    if name == "loadingCircle":
        # Asymmetric crystal spokes let the built-in rotation communicate progress.
        import math

        for i in range(12):
            a = i * math.tau / 12
            v = i / 11
            ink = tuple(round(c + (b - c) * v) for c, b in zip((58, 96, 128), WHITE)) + (
                round(95 + 160 * v),
            )

            def point(r):
                return (x * (0.5 + r * math.cos(a)), y * (0.5 + r * math.sin(a)))

            d.line((point(0.32), point(0.46)), fill=ink, width=round(x * 0.053))
    elif name in ("sliderthumb", "sliderthumbsel"):
        im = plate(im.size, "active" if name.endswith("sel") else "button")
        d = ImageDraw.Draw(im)
        d.polygon(
            [(x * 0.5, y * 0.27), (x * 0.68, y * 0.50), (x * 0.5, y * 0.73), (x * 0.32, y * 0.5)],
            fill=WHITE,
        )
    elif name == "slidergroove":
        d.rounded_rectangle((0, 0, x - 1, y - 1), radius=y * 0.48, fill=NAVY)
        d.rounded_rectangle((2, 2, x - 3, y - 3), radius=y * 0.44, outline=ICE, width=3)
    else:
        d.rounded_rectangle((0, 0, x - 1, y - 1), radius=y * 0.43, fill=(140, 225, 243))
        d.line((y / 2, 2, x - y / 2, 2), fill=WHITE, width=2)
    return im.resize((w * scale, h * scale), SMOOTH)


SLIDERS = {
    "sliderBar": (32, 8),
    "slidergroove": (210, 16),
    "sliderthumb": (38, 38),
    "sliderthumbsel": (38, 38),
    "loadingCircle": (32, 32),
}
