"""Verify the native resource names, size tiers and sprite rectangles in a Winter texture pack."""

import argparse
import csv
import json
from itertools import combinations
from pathlib import Path
import plistlib
import re
import struct
from zipfile import ZipFile

ROOT = Path(__file__).parent
TIERS = [(1, ""), (2, "-hd"), (4, "-uhd")]
SHEETS = {
    "03": "GJ_GameSheet03",
    "04": "GJ_GameSheet04",
    "Launch": "GJ_LaunchSheet",
}
COVERAGE = {
    "03": (
        "GJ_garageBtn_001.png",
        "edit_editBtn_001.png",
        "PBtn_Jump_001.png",
        "GJ_pauseBtn_001.png",
        "GJ_checkpointBtn_001.png",
        "secretCoinUI2_001.png",
        "GJ_levelComplete_001.png",
        "gj_iconBtn_off_001.png",
    ),
    "04": ("GJ_playBtn_001.png", "GJ_creatorBtn_001.png", "GJ_dailyBtn_001.png"),
    "Launch": ("GJ_logo_001.png",),
}
FORMS = {"player_01", "ship_01", "dart_01", "player_ball_01", "bird_01", "swing_01"}
SURFACES = {
    "GJ_gradientBG": (30, 320),
    "GJ_squareB_01": (86, 86),
    "GJ_progressBar_001": (340, 20),
    "sliderBar": (32, 8),
    "slidergroove": (210, 16),
    "sliderthumb": (38, 38),
    "sliderthumbsel": (38, 38),
    "loadingCircle": (32, 32),
    **{f"GJ_square0{i}": (80, 80) for i in range(1, 8)},
    **{f"GJ_button_0{i}": (40, 40) for i in range(1, 7)},
}


def integers(value):
    return tuple(map(int, re.findall(r"-?\d+", value)))


def png_size(data):
    assert data[:8] == b"\x89PNG\r\n\x1a\n" and data[12:16] == b"IHDR"
    return struct.unpack_from(">II", data, 16)


def table(name):
    with (ROOT / name).open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def read_sheet(archive, expected, name, texture):
    sheet = plistlib.loads(archive.read(name))
    metadata = sheet["metadata"]
    assert metadata["format"] == 3
    assert metadata["textureFileName"] == metadata["realTextureFileName"] == texture, name
    size = png_size(archive.read(texture))
    assert integers(metadata["size"]) == size, texture
    expected.update((name, texture))
    boxes = {}
    for key, frame in sheet["frames"].items():
        x, y, w, h = integers(frame["textureRect"])
        assert integers(frame["spriteSize"]) == (w, h), key
        if frame["textureRotated"]:
            w, h = h, w
        assert x >= 0 and y >= 0 and w > 0 and h > 0, key
        assert x + w <= size[0] and y + h <= size[1], key
        boxes[key] = (x, y, x + w, y + h)
    for a, b in combinations(boxes, 2):
        left, top, right, bottom = boxes[a]
        x, y, x_end, y_end = boxes[b]
        assert right <= x or bottom <= y or x_end <= left or y_end <= top, (name, a, b)
    return size, sheet["frames"]


def check(path, material=False):
    manifest = json.loads((ROOT / ("material.json" if material else "pack.json")).read_text())
    texture_prefix = "MaterialWinterUI" if material else "WinterUI"
    catalog = table("frames.tsv")
    icons = table("player-frames.tsv")
    expected = {"pack.json", "pack.png"}
    with ZipFile(path) as archive:
        assert archive.testzip() is None
        assert len(archive.namelist()) == len(set(archive.namelist()))
        assert json.loads(archive.read("pack.json")) == manifest
        assert png_size(archive.read("pack.png")) == (256, 256)
        notices = list((ROOT / "fonts").glob("*.txt"))
        if material:
            notices.append(ROOT.parent / "winter-type/resources/RussoOne-OFL.txt")
        for notice in notices:
            name = "licenses/" + notice.name
            assert archive.read(name) == notice.read_bytes()
            expected.add(name)
        for scale, tag in TIERS:
            for base, (width, height) in SURFACES.items():
                png = base + tag + ".png"
                assert png_size(archive.read(png)) == (scale * width, scale * height), png
                expected.add(png)
            for code, native in SHEETS.items():
                rows = [r for r in catalog if r["sheet"] == code]
                size, frames = read_sheet(
                    archive, expected, native + tag + ".plist", texture_prefix + code + tag + ".png"
                )
                assert max(size) <= 1024 * scale
                assert len(rows) == len(frames)
                assert set(frames) == {r["frame"] for r in rows}
                assert set(COVERAGE[code]) <= frames.keys()
                for row in rows:
                    prefix = "uhd" if scale == 4 else "hd"
                    dimensions = tuple(int(row[prefix + "_" + axis]) for axis in ("width", "height"))
                    if scale == 1:
                        dimensions = tuple((value + 1) // 2 for value in dimensions)
                    frame = frames[row["frame"]]
                    assert (
                        integers(frame["spriteSourceSize"])
                        == integers(frame["spriteSize"])
                        == dimensions
                    )
                    assert integers(frame["spriteOffset"]) == (0, 0) and not frame["textureRotated"]
                    assert not row["frame"].lower().startswith(("game_bg_", "game_mg_", "groundsquare"))
            for form in FORMS:
                file = form + tag
                rows = [r for r in icons if r["file"] == file]
                size, frames = read_sheet(
                    archive, expected, "icons/" + file + ".plist", "icons/" + file + ".png"
                )
                assert len(frames) == len(rows) and set(frames) == {r["frame"] for r in rows}
                assert {
                    form + suffix for suffix in ("_001.png", "_2_001.png", "_glow_001.png")
                } <= frames.keys()
                for row in rows:
                    frame = frames[row["frame"]]
                    assert size == (int(row["width"]), int(row["height"]))
                    assert integers(frame["spriteSourceSize"]) == (
                        int(row["source_w"]),
                        int(row["source_h"]),
                    )
                    assert integers(frame["spriteOffset"]) == (
                        int(row["offset_x"]),
                        int(row["offset_y"]),
                    )
                    assert integers(frame["textureRect"]) == tuple(
                        int(row[k]) for k in ("x", "y", "width_px", "height_px")
                    )
                    assert frame["textureRotated"] == bool(int(row["rotated"]))
        # Only the listed resources may enter the pack, including no native background or ground images.
        assert set(archive.namelist()) == expected, set(archive.namelist()) ^ expected
    print(
        f"{manifest['name']} verified: {len(catalog)} sprite names, {len(FORMS)} default player forms, 3 texture qualities"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path')
    parser.add_argument('--material', action='store_true')
    args = parser.parse_args()
    check(args.path, args.material)
