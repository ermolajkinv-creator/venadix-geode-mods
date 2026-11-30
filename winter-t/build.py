"""Build the WinterT resource edition of the publisher's Global 1.0.6 Beta Android app."""

import argparse
from collections import Counter
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile
import xml.etree.ElementTree as ET

from PIL import Image, ImageDraw
from identity import separate_manifest, separate_table
from theme import recolor_table, restyle_drawable

BASE_SHA256 = "4910d1da9803013145c2027f148172650ca902f412a00de676d408850e779768"
HERE = Path(__file__).resolve().parent
SIGNATURE = re.compile(r"^META-INF/(?:[^/]+\.(?:SF|RSA|EC|DSA)|MANIFEST\.MF)$", re.I)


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


def vector_assets(directory, build_tools, android_jar):
    compiled = directory / "vectors.zip"
    linked = directory / "icons.apk"
    tool = str(build_tools / "aapt2")
    subprocess.run(
        [tool, "compile", "--dir", str(HERE / "art"), "-o", str(compiled)], check=True
    )
    subprocess.run(
        [
            tool,
            "link",
            "-I",
            str(android_jar),
            "--manifest",
            str(HERE / "art/AndroidManifest.xml"),
            "--min-sdk-version",
            "24",
            "-o",
            str(linked),
            str(compiled),
        ],
        check=True,
    )
    with zipfile.ZipFile(linked) as z:
        return {
            Path(n).stem: z.read(n)
            for n in z.namelist()
            if n.startswith("res/drawable/")
        }


def localize(name, data):
    lang = Path(name).stem
    names = {
        "ru": "Winter · Сумерки",
        "en": "Winter · Dusk",
        "vi": "Winter · Chạng vạng",
    }
    # Label only the dim overlay whose surfaces this edition recolors.
    doc = json.loads(data)
    doc["DARK_STYLE_DIM"] = names[lang]
    return (json.dumps(doc, ensure_ascii=False, indent=1) + "\n").encode()


def stage(base, texture_pack, vectors, out):
    with zipfile.ZipFile(base) as src, zipfile.ZipFile(texture_pack) as pack:
        original = set(src.namelist())
        replacements = {}
        counts = Counter()
        for name in (
            "resources.arsc",
            "assets/ttp/amoled.arsc",
            "assets/ttp/amoled-dim.arsc",
        ):
            table, n, paths, colors = recolor_table(src.read(name), name)
            replacements[name] = separate_table(table)
            counts["tonal values"] += n
            if name == "resources.arsc":
                launcher = paths
                ui_colors = colors
        for path, role in launcher.items():
            if role != "launcher":
                replacements[path] = vectors[role]
            elif path.endswith(".png"):
                with Image.open(io.BytesIO(src.read(path))) as im:
                    replacements[path] = legacy_icon(im.width)
        for path in pack.namelist():
            if path in original and path.startswith("assets/"):
                replacements[path] = pack.read(path)
                counts["Winter textures"] += 1
        for lang in ("ru", "en", "vi"):
            n = f"assets/ttp/lang/{lang}.json"
            replacements[n] = localize(n, src.read(n))
        for path in original:
            if (
                path.startswith("res/")
                and path.endswith(".xml")
                and path not in replacements
            ):
                styled, rounded = restyle_drawable(src.read(path), ui_colors)
                if styled is not None:
                    replacements[path] = styled
                    counts["UI drawables"] += 1
                    if rounded:
                        counts["rounded surfaces"] += 1
        assert (
            counts["Winter textures"] >= 24
            and counts["rounded surfaces"] > 0
            and counts["tonal values"] > 0
        ), counts
        replacements["AndroidManifest.xml"] = separate_manifest(
            src.read("AndroidManifest.xml")
        )
        with zipfile.ZipFile(out, "w", allowZip64=False) as dest:
            for entry in src.infolist():
                if SIGNATURE.fullmatch(entry.filename):
                    continue
                dst = zipfile.ZipInfo(entry.filename, entry.date_time)
                dst.compress_type = entry.compress_type
                dst.external_attr = entry.external_attr
                if entry.filename in replacements:
                    dest.writestr(dst, replacements[entry.filename])
                else:
                    with src.open(entry) as before, dest.open(dst, "w") as after:
                        shutil.copyfileobj(before, after, 1024 * 1024)
        print(dict(counts), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path)
    parser.add_argument("texture_pack", type=Path)
    parser.add_argument("output", type=Path, help="Aligned unsigned APK")
    parser.add_argument("--build-tools", type=Path, required=True)
    parser.add_argument("--android-jar", type=Path, required=True)
    args = parser.parse_args()
    with args.base.open("rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != BASE_SHA256:
            raise ValueError(
                "Expected the Global 1.0.6 Beta build from dl.tiktokmodcloud.com"
            )
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        tmp = Path(tmp)
        vectors = vector_assets(tmp, args.build_tools, args.android_jar)
        unsigned = tmp / "resources.apk"
        stage(args.base, args.texture_pack, vectors, unsigned)
        subprocess.run(
            [
                str(args.build_tools / "zipalign"),
                "-f",
                "-P",
                "16",
                "4",
                str(unsigned),
                str(args.output),
            ],
            check=True,
        )


if __name__ == "__main__":
    main()
