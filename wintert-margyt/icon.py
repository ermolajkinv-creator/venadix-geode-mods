import io
from PIL import Image, ImageDraw

def legacy_icon(size):
    # The legacy launcher bitmap uses the same ribbon and glint as the adaptive vector.
    scale = 5
    im = Image.new("RGBA", (size * scale, size * scale))
    d = ImageDraw.Draw(im)
    side = size * scale
    d.rounded_rectangle((1, 1, side - 2, side - 2), radius=side * 0.26, fill="#172237")

    def coords(points):
        return [((x - 23) * side / 65, (y - 19) * side / 65) for x, y in points]

    d.polygon(
        coords([(31, 42), (41, 42), (47, 62), (52, 47), (60, 47), (51, 72), (42, 72)]),
        fill="#AFA1F0",
    )
    d.polygon(
        coords(
            [
                (45, 35),
                (48, 32),
                (77, 32),
                (73, 41),
                (65, 41),
                (58, 65),
                (55, 70),
                (51, 72),
                (47, 72),
                (55, 41),
                (43, 41),
            ]
        ),
        fill="#B3E5FF",
    )
    d.polygon(
        coords(
            [
                (74, 48),
                (76, 54),
                (82, 56),
                (76, 58),
                (74, 64),
                (72, 58),
                (66, 56),
                (72, 54),
            ]
        ),
        fill="#E1FAF8",
    )
    result = io.BytesIO()
    im.resize((size, size), Image.Resampling.LANCZOS).save(result, "PNG")
    return result.getvalue()


