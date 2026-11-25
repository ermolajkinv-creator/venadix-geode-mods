"""Fetch the pinned sources and the two SDK header packages into sources/."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import shutil
import subprocess

ROOT = Path(__file__).resolve().parent
DEST = ROOT / "sources"
UPSTREAM = (
    ("betteredit", "HJfod/BetterEdit", "9035dc03d53e70a79bfcd5afd35156b7ebc8bfe4"),
    ("gmd", "HJfod/GMD-API", "7d2d49655b6f95dd860fe1903ac2efc5c6c9068b"),
    ("wolfssl", "wolfSSL/wolfssl", "b077c81eb635392e694ccedbab8b644297ec0285"),
)
PACKAGES = (
    ("cvolton.level-id-api", "2.1.0", "318ef7a4cd2b8edcf11d8679b0f99ebc1587e24d3b3cce6a46bcf5ef198184e3"),
    ("alphalaneous.editortab_api", "3.0.0-beta.5", "9520fb76671fd91a8aa2db98c4df3f2e04761183fcfd7f2cd3096c923d4fab61"),
)


def fetch_repo(stage, name, repo, revision):
    folder = stage / name
    subprocess.run(["git", "init", "-q", folder], check=True)
    subprocess.run(["git", "fetch", "-q", "--depth=1", f"https://github.com/{repo}.git", revision], cwd=folder, check=True)
    subprocess.run(["git", "checkout", "-q", "--detach", "FETCH_HEAD"], cwd=folder, check=True)
    patch = ROOT / f"{name}.patch"
    if patch.exists():
        subprocess.run(["git", "apply", "--whitespace=nowarn", patch], cwd=folder, check=True)


def fetch_headers(stage, mod_id, version, digest):
    with TemporaryDirectory(dir=stage) as tmp:
        work = Path(tmp)
        archive = work / "download.geode"
        url = f"https://api.geode-sdk.org/v1/mods/{mod_id}/versions/{version}/download"
        subprocess.run(["curl", "-fsSL", "--retry", "3", url, "-o", archive], check=True)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Unexpected download for {mod_id} {version}")
        name = f"{mod_id}.android64.so"
        subprocess.run(["cmake", "-E", "tar", "xf", archive, "--", "*.hpp", name], cwd=work, check=True)
        dest = stage / "deps" / mod_id
        for source in work.rglob("*.hpp"):
            target = dest / "include" / source.relative_to(work)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
        shutil.copyfile(work / name, dest / name)


def main():
    if DEST.exists():
        raise SystemExit("sources/ already exists. For the source archive, continue with the CMake build.")
    with TemporaryDirectory(dir=ROOT) as tmp:
        stage = Path(tmp) / "sources"
        stage.mkdir()
        for item in UPSTREAM:
            fetch_repo(stage, *item)
        for item in PACKAGES:
            fetch_headers(stage, *item)
        stage.rename(DEST)


if __name__ == "__main__":
    main()
