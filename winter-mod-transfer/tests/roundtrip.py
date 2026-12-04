"""Run native archive tests with the path to the archive.cpp test driver."""
import io
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

driver = Path(sys.argv[1]).resolve()
source = Path(__file__).resolve().parents[2] / "venadix-installer/packages"
packages = sorted(source.glob("*.bundle"))
assert len(packages) >= 2

def run(*args, expected=True):
    completed = subprocess.run([driver, *args], capture_output=True)
    assert (completed.returncode == 0) == expected, (args, completed.stderr)

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    inputs, restored = root / "источник", root / "устройство"
    inputs.mkdir()
    restored.mkdir()
    files = []
    for package in packages:
        target = inputs / package.with_suffix(".geode").name
        target.write_bytes(package.read_bytes())
        files.append(target)
    export = root / "backup.zip"
    run("export", export, *files)
    with zipfile.ZipFile(export) as z:
        assert len(z.namelist()) == 1 + len(files)
        assert not z.testzip()
        assert z.read("disabled/" + files[1].name) == files[1].read_bytes()
    run("import", export, restored)
    assert all((restored / f.name).read_bytes() == f.read_bytes() for f in files)
    (restored / files[0].name).write_bytes(b"existing installation")
    run("import", export, restored)
    assert (restored / files[0].name).read_bytes() == b"existing installation"
    assert not list(restored.glob(".winter-transfer-*"))
    marker = ("winter-mod-transfer-v1.txt", b"Winter Mod Transfer 1\n")

    def fixture(name, entries):
        path = root / name
        with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as z:
            for key, value in entries:
                z.writestr(key, value)
        return path

    for name in ("mods/../outside.geode", "mods/x/y.geode", "/bad.geode", "mods/c:\\bad.geode"):
        run("import", fixture("bad.zip", [marker, (name, b"junk")]), restored, expected=False)
    for entries in [[marker], [("mods/x.geode", b"x")], [marker, ("mods/x.geode", b"bad")],
                    [marker, ("mods/a.geode", b"a"), ("mods/a.geode", b"b")]]:
        run("import", fixture("bad.zip", entries), restored, expected=False)
    run("import", fixture("deflated.zip", [marker, ("mods/a.geode", files[0].read_bytes())]), restored)
    assert (restored / "a.geode").read_bytes() == files[0].read_bytes()
    # Reproduce export verification for an Android-sized collection. Hard links
    # keep the fixture small while every source has a unique archive entry.
    small = min(files, key=lambda p: p.stat().st_size)
    collection = root / "collection"
    collection.mkdir()
    many = []
    for i in range(133):
        item = collection / f"demo-{i}.geode"
        os.link(small, item)
        many.append(item)
    large = root / "133.zip"
    run("export", large, *many)
    run("verify", large, "133")
    with zipfile.ZipFile(large) as zip64:
        assert len(zip64.namelist()) == 134 and zip64.testzip() is None
    run("verify", large, "132", expected=False)
    run("export", root / "missing-dir/test.zip", small, expected=False)
    run("export", root / "missing-file.zip", root / "absent.geode", expected=False)
    run("import", root / "absent.zip", restored, expected=False)
    corrupted = bytearray(export.read_bytes())
    # Overwrite local data (not the directory) of the stored first package.
    with zipfile.ZipFile(io.BytesIO(corrupted)) as z:
        item = z.infolist()[1]
        h = item.header_offset
        offset = h + 30 + int.from_bytes(corrupted[h+26:h+28], "little") + int.from_bytes(corrupted[h+28:h+30], "little")
        corrupted[offset + item.file_size // 2] ^= 0x40
    bad = root / "checksum.zip"
    bad.write_bytes(corrupted)
    run("verify", bad, str(len(files)), expected=False)
    run("import", bad, restored, expected=False)
    assert not list(restored.glob(".winter-transfer-*"))
    print(f"Verified round trip with {len(files)} real mod packages, disabled flag, collision, CRC and malformed archives.")
