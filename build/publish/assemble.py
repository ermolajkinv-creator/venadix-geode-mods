"""Reassemble the verified user distribution files in a GitHub Actions runner."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time


def fetch_blob(repo, entry):
    endpoint = f"repos/{repo}/git/blobs/{entry['sha']}"
    for attempt in range(3):
        result = subprocess.run(
            ["gh", "api", "-H", "Accept: application/vnd.github.raw+json", endpoint],
            stdout=subprocess.PIPE,
        )
        data = result.stdout
        header = f"blob {len(data)}\0".encode()
        if (result.returncode == 0 and len(data) == entry["size"]
                and hashlib.sha1(header + data).hexdigest() == entry["sha"]):
            return data
        time.sleep(2 ** attempt)
    raise RuntimeError(f"Could not retrieve {entry['sha']}")


def main():
    repo = os.environ["GITHUB_REPOSITORY"]
    dest = Path(sys.argv[1])
    dest.mkdir(exist_ok=True, parents=True)
    records = json.loads(Path(__file__).with_name("files.json").read_text())
    for record in records:
        name = record["name"]
        if Path(name).name != name or not name.startswith("WinterOS-0.1.3-"):
            raise ValueError(f"Unexpected asset name {name}")
        out = dest / name
        digest = hashlib.sha256()
        with out.open("wb") as stream:
            for entry in record["chunks"]:
                data = fetch_blob(repo, entry)
                digest.update(data)
                stream.write(data)
        if out.stat().st_size != record["size"] or digest.hexdigest() != record["sha256"]:
            raise ValueError(f"Checksum mismatch: {name}")
        print(f"{digest.hexdigest()}  {name}", flush=True)


if __name__ == "__main__":
    main()
