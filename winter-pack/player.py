"""Render tintable player-one shapes into the game's icon atlas layout."""

import csv
from functools import lru_cache
from itertools import groupby
import math

from PIL import Image, ImageDraw

from interface import ROOT, SMOOTH


def outline(kind):
    if kind == "ufo":
        return [
            (0.02, 0.18),
            (0.14, 0.04),
            (0.86, 0.04),
            (0.98, 0.18),
            (0.94, 0.55),
            (0.69, 0.95),
            (0.31, 0.95),
            (0.06, 0.55),
        ]
    if kind == "swing":
        return [
            (0.03, 0.38),
            (0.23, 0.12),
            (0.51, 0.03),
            (0.77, 0.08),
            (0.94, 0.31),
            (0.98, 0.64),
            (0.84, 0.82),
            (0.55, 0.97),
            (0.27, 0.89),
            (0.10, 0.72),
        ]
    if kind == "dart":
        return [(0.03, 0.02), (0.98, 0.50), (0.03, 0.98), (0.22, 0.50)]
    if kind == "ship":
        return [
            (0.025, 0.14),
            (0.24, 0.24),
            (0.29, 0.44),
            (0.77, 0.41),
            (0.97, 0.34),
            (0.91, 0.64),
            (0.67, 0.89),
            (0.34, 0.97),
            (0.105, 0.82),
            (0.04, 0.64),
            (0.14, 0.62),
        ]
    if kind == "ball":
        result = []
        for i in range(36):
            a = i * math.tau / 36
            r = (0.49, 0.405, 0.435)[i % 3]
            result.append((0.5 + r * math.cos(a), 0.5 + r * math.sin(a)))
        return result
    return [
        (0.014, 0.07),
        (0.07, 0.014),
        (0.93, 0.014),
        (0.986, 0.07),
        (0.986, 0.93),
        (0.93, 0.986),
        (0.07, 0.986),
        (0.014, 0.93),
    ]


@lru_cache(maxsize=16)
def art(kind, layer):
    unit = 384
    image = Image.new("RGBA", (unit, unit))
    draw = ImageDraw.Draw(image)

    def polygon(points, color):
        draw.polygon([(x * (unit - 1), y * (unit - 1)) for x, y in points], fill=color)

    def ring(points, factor):
        return [(0.5 + (x - 0.5) * factor, 0.5 + (y - 0.5) * factor) for x, y in points]

    def star(cx, cy, r, color):
        polygon(
            [
                (cx, cy - r),
                (cx + 0.18 * r, cy - 0.19 * r),
                (cx + r, cy),
                (cx + 0.18 * r, cy + 0.19 * r),
                (cx, cy + r),
                (cx - 0.18 * r, cy + 0.19 * r),
                (cx - r, cy),
                (cx - 0.18 * r, cy - 0.19 * r),
            ],
            color,
        )

    silhouette = outline(kind)
    if layer == "dome":
        draw.pieslice(
            (3, 4, unit - 4, unit * 1.8),
            180,
            360,
            fill=(148, 212, 241, 150),
            outline=(226, 249, 255),
            width=11,
        )
        draw.line((unit * 0.16, unit * 0.54, unit * 0.32, unit * 0.25), fill=(227, 250, 255), width=12)
        return image
    if layer == "extra":
        star(0.58, 0.44, 0.24, (241, 252, 255))
        return image
    if layer == "glow":
        polygon(silhouette, (255, 255, 255))
        polygon(ring(silhouette, 0.87), (0, 0, 0, 0))
        return image
    if layer == "secondary":
        if kind == "ship":
            polygon(
                [
                    (0.03, 0.48),
                    (0.22, 0.40),
                    (0.39, 0.73),
                    (0.70, 0.65),
                    (0.97, 0.20),
                    (0.87, 0.70),
                    (0.56, 0.95),
                    (0.24, 0.92),
                ],
                (219, 238, 245),
            )
        elif kind == "ufo":
            polygon([(0.04, 0.19), (0.96, 0.19), (0.84, 0.45), (0.16, 0.45)], (232, 247, 255))
            for x in (0.27, 0.5, 0.73):
                star(x, 0.63, 0.12, (251, 255, 255))
        elif kind == "dart":
            polygon([(0.03, 0.06), (0.96, 0.5), (0.03, 0.94), (0.27, 0.50)], (239, 250, 255))
        else:
            polygon([(0.50, 0.015), (0.98, 0.50), (0.50, 0.985), (0.02, 0.5)], (169, 210, 232))
            star(0.5, 0.5, 0.48, (255, 255, 255))
        return image
    polygon(silhouette, (17, 28, 43))
    polygon(ring(silhouette, 0.88), (224, 247, 255))
    polygon(ring(silhouette, 0.78), (107, 141, 159))
    if kind == "cube":
        polygon([(0.18, 0.21), (0.78, 0.17), (0.55, 0.50), (0.26, 0.72)], (192, 218, 228))
        polygon([(0.24, 0.75), (0.52, 0.49), (0.82, 0.31), (0.79, 0.77)], (124, 162, 186))
        for x, y in [(0.23, 0.24), (0.74, 0.73)]:
            star(x, y, 0.07, (247, 253, 255))
    elif kind == "ball":
        for i in range(6):
            a = i * math.pi / 3

            def pt(r, b):
                return (0.5 + r * math.cos(a + b), 0.5 + r * math.sin(a + b))

            polygon([pt(0.20, -0.10), pt(0.37, -0.22), pt(0.25, 0.13)], (218, 240, 250))
    elif kind == "ship":
        polygon([(0.18, 0.62), (0.67, 0.54), (0.80, 0.52), (0.64, 0.70), (0.30, 0.88)], (203, 229, 242))
        star(0.64, 0.64, 0.08, (255, 255, 255))
    elif kind == "ufo":
        polygon([(0.10, 0.25), (0.90, 0.25), (0.79, 0.45), (0.21, 0.45)], (161, 202, 220))
        polygon([(0.26, 0.56), (0.72, 0.56), (0.59, 0.82), (0.39, 0.82)], (91, 127, 155))
    elif kind == "swing":
        polygon([(0.13, 0.47), (0.38, 0.18), (0.68, 0.14), (0.46, 0.50)], (194, 220, 236))
        polygon([(0.20, 0.65), (0.58, 0.52), (0.83, 0.64), (0.49, 0.86)], (130, 171, 196))
        star(0.32, 0.43, 0.10, (245, 252, 255))
    else:
        polygon([(0.15, 0.15), (0.87, 0.5), (0.37, 0.42)], (243, 252, 255))
    return image


def atlases(artwork=art):
    with (ROOT / "player-frames.tsv").open() as f:
        rows = csv.DictReader(f, delimiter="\t")
        for file, parts in groupby(rows, lambda r: r["file"]):
            parts = list(parts)
            atlas = Image.new("RGBA", (int(parts[0]["width"]), int(parts[0]["height"])))
            frames = {}
            native = file.split("-")[0]
            kind = {
                "player_01": "cube",
                "player_ball_01": "ball",
                "ship_01": "ship",
                "dart_01": "dart",
                "bird_01": "ufo",
                "swing_01": "swing",
            }[native]
            for row in parts:
                frame = row["frame"]
                suffix = frame.removeprefix(native).removesuffix("_001.png")
                layer = {
                    "": "primary",
                    "_2": "secondary",
                    "_glow": "glow",
                    "_3": "dome",
                    "_extra": "extra",
                }[suffix]
                x, y, w, h, rot, sw, sh, ox, oy = [
                    int(row[k])
                    for k in (
                        "x",
                        "y",
                        "width_px",
                        "height_px",
                        "rotated",
                        "source_w",
                        "source_h",
                        "offset_x",
                        "offset_y",
                    )
                ]
                sprite = artwork(kind, layer).resize((w, h), SMOOTH)
                if rot:
                    sprite = sprite.transpose(Image.Transpose.ROTATE_270)
                atlas.paste(sprite, (x, y))
                frames[frame] = dict(
                    aliases=[],
                    spriteOffset=f"{{{ox},{oy}}}",
                    spriteSize=f"{{{w},{h}}}",
                    spriteSourceSize=f"{{{sw},{sh}}}",
                    textureRect=f"{{{{{x},{y}}},{{{w},{h}}}}}",
                    textureRotated=bool(rot),
                )
            yield "icons/" + file, atlas, frames
