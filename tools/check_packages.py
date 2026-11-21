"""Verify the installer catalog and, optionally, a built Venadix Installer."""

import argparse
import hashlib
import json
from pathlib import Path
import re
from zipfile import ZipFile


def manifest(path):
    return json.loads(path.read_bytes())


def check():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("installer", nargs="?", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    installer_dir = root / "venadix-installer"
    installer_meta = manifest(installer_dir / "mod.json")
    catalog_source = (installer_dir / "src/main.cpp").read_text()
    expected_hashes = set(re.findall(r'"([0-9a-f]{64})"', catalog_source))
    source = {mod["id"]: mod for mod in map(manifest, root.glob("*/mod.json"))}
    expected_ids = (set(source) - {installer_meta["id"]}) | {"offline.editor-collab"}
    packages = {}
    actual_hashes = set()
    for path in sorted((installer_dir / "packages").glob("*.bundle")):
        mod_id = path.stem
        with ZipFile(path) as archive:
            if bad := archive.testzip():
                raise ValueError(f"{mod_id}: corrupt member {bad}")
            meta = json.loads(archive.read("mod.json"))
            if meta["id"] != mod_id or (mod_id in source and meta != source[mod_id]):
                raise ValueError(f"{mod_id}: unexpected package manifest")
        packages[mod_id] = path.read_bytes()
        actual_hashes.add(hashlib.sha256(packages[mod_id]).hexdigest())
        print(mod_id, meta["version"])
    if packages.keys() != expected_ids or actual_hashes != expected_hashes:
        raise ValueError("Bundled packages differ from the installer catalog")

    if args.installer:
        with ZipFile(args.installer) as archive:
            if bad := archive.testzip():
                raise ValueError(f"Installer: corrupt member {bad}")
            if json.loads(archive.read("mod.json")) != installer_meta:
                raise ValueError("Installer manifest differs from source")
            prefix = f"resources/{installer_meta['id']}/"
            nested = {path for path in archive.namelist() if path.endswith(".bundle")}
            if nested != {f"{prefix}{mod_id}.bundle" for mod_id in packages}:
                raise ValueError("Installer contains an unexpected set of packages")
            for mod_id, data in packages.items():
                if archive.read(f"{prefix}{mod_id}.bundle") != data:
                    raise ValueError(f"Installer contains different bytes for {mod_id}")
        print(installer_meta["id"], installer_meta["version"])


if __name__ == "__main__":
    check()
