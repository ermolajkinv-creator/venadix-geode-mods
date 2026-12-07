"""Verify the installer catalog and, optionally, a built Venadix Installer."""

import argparse
import hashlib
import json
from pathlib import Path
import re
from zipfile import ZipFile


def manifest(path):
    return json.loads(path.read_bytes())


def check_binaries(archive, meta, arm32):
    logo = archive.read("logo.png")
    if logo[:8] != bytes.fromhex("89504e470d0a1a0a") or logo[16:24] != bytes.fromhex("0000010000000100"):
        raise ValueError(f"{meta['id']}: expected a 256px mod icon")
    suffixes = {"win": ["dll"], "ios": ["ios.dylib"],
                "android": ["android64.so"] + (["android32.so"] if arm32 else [])}
    expected = {meta["id"] + "." + suffix for platform in meta["gd"] for suffix in suffixes[platform]}
    actual = {name for name in archive.namelist() if name.endswith((".dll", ".dylib", ".so"))}
    if actual != expected:
        raise ValueError(f"{meta['id']}: unexpected native targets {actual ^ expected}")
    for name in actual:
        with archive.open(name) as binary:
            header = binary.read(64)
            if name.endswith(".so"):
                bits, machine = (2, 183) if name.endswith("64.so") else (1, 40)
                valid = header[:6] == b"\x7fELF" + bytes((bits, 1)) and int.from_bytes(header[18:20], "little") == machine
            elif name.endswith(".dll"):
                binary.seek(int.from_bytes(header[60:64], "little"))
                valid = header.startswith(b"MZ") and binary.read(6) == b"PE\0\0\x64\x86"
            else:
                valid = header[:8] == bytes.fromhex("cffaedfe0c000001")
            if not valid:
                raise ValueError(f"{name}: header does not match its advertised architecture")


def check():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installer", nargs="?", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    installer_dir = root / "venadix-installer"
    installer_meta = manifest(installer_dir / "mod.json")
    catalog_source = (installer_dir / "src/main.cpp").read_text()
    entries = re.findall(
        r'Package\{"([^"]+)",[^\n]*\n\s*\{(\d+,\d+,\d+)\},\s*\{(\d+,\d+,\d+)\},\s*"([0-9a-f]{64})",\s*(true|false)',
        catalog_source)
    catalog = {key: ("v" + version.replace(",", "."), loader.replace(",", "."), digest, arm32 == "true")
               for key, version, loader, digest, arm32 in entries}
    manifests = [*root.glob("*/mod.json"), *root.glob("extensions/*/mod.json")]
    source = {mod["id"]: mod for mod in map(manifest, manifests)}
    expected_ids = set(source) - {installer_meta["id"]}
    for mod in source.values():
        if mod["geode"] != "6.0.0" or set(mod["gd"].values()) != {"2.2091"}:
            raise ValueError(f"{mod['id']}: incompatible game or loader target")
    packages = {}
    if len(entries) != len(catalog) or set(catalog) != expected_ids:
        raise ValueError("Installer catalog differs from the expected mod IDs")
    for path in sorted((installer_dir / "packages").glob("*.bundle")):
        mod_id = path.stem
        with ZipFile(path) as archive:
            if bad := archive.testzip():
                raise ValueError(f"{mod_id}: corrupt member {bad}")
            meta = json.loads(archive.read("mod.json"))
            if meta["id"] != mod_id or (mod_id in source and meta != source[mod_id]):
                raise ValueError(f"{mod_id}: unexpected package manifest")
            version, loader, digest, arm32 = catalog[mod_id]
            if (meta["version"], meta["geode"]) != (version, loader):
                raise ValueError(f"{mod_id}: installer advertises a different mod or loader version")
            check_binaries(archive, meta, arm32)
        packages[mod_id] = path.read_bytes()
        if hashlib.sha256(packages[mod_id]).hexdigest() != digest:
            raise ValueError(f"{mod_id}: hash differs from its installer catalog entry")
        print(mod_id, meta["version"])
    if packages.keys() != expected_ids:
        raise ValueError("Bundled packages differ from the installer catalog")

    if args.installer:
        with ZipFile(args.installer) as archive:
            if bad := archive.testzip():
                raise ValueError(f"Installer: corrupt member {bad}")
            if json.loads(archive.read("mod.json")) != installer_meta:
                raise ValueError("Installer manifest differs from source")
            check_binaries(archive, installer_meta, True)
            for name in archive.namelist():
                if name.endswith((".dll", ".so", ".dylib")):
                    binary = archive.read(name)
                    for mod_id, (_, _, digest, _) in catalog.items():
                        if digest.encode("ascii") not in binary:
                            raise ValueError(f"{name}: built installer is missing the checksum for {mod_id}")
            prefix = f"resources/{installer_meta['id']}/"
            nested = {path for path in archive.namelist() if path.endswith(".bundle")}
            if nested != {f"{prefix}{mod_id}.bundle" for mod_id in packages}:
                raise ValueError("Installer contains an unexpected set of packages")
            for mod_id, data in packages.items():
                icon = installer_dir / "resources/catalog" / f"{mod_id}.png"
                if archive.read(f"{prefix}{mod_id}.png") != icon.read_bytes():
                    raise ValueError(f"Wrong catalog icon for {mod_id}")
                if archive.read(f"{prefix}{mod_id}.bundle") != data:
                    raise ValueError(f"Installer contains different bytes for {mod_id}")
        print(installer_meta["id"], installer_meta["version"])


if __name__ == "__main__":
    check()
