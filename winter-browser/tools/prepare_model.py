"""Bundle the pinned upstream instruct model as an Android asset."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MODEL = "qwen2.5-0.5b-instruct-q4_k_m.gguf"
REVISION = "9217f5db79a29953eb74d5343926648285ec7e67"
DIGEST = "74a4da8c9fdbcd15bd1f6d01d621410d31c6fc00986f5eb687824e7b93d7a9db"
URL = f"https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF/resolve/{REVISION}/{MODEL}"


def digest(path):
    checksum = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def prepare(directory):
    directory.mkdir(parents=True, exist_ok=True)
    target = directory / MODEL
    if target.exists() and digest(target) == DIGEST:
        return
    with tempfile.TemporaryDirectory(dir=directory.parent) as temp:
        path = Path(temp) / MODEL
        local = os.environ.get("WINTER_CHAT_MODEL")
        if local:
            shutil.copyfile(local, path)
        else:
            subprocess.run(["curl", "--fail", "--location", "--retry", "4", "--silent",
                            "--show-error", URL, "--output", str(path)], check=True)
        if digest(path) != DIGEST:
            raise ValueError(f"Unexpected SHA-256 for {MODEL}")
        path.replace(target)


if __name__ == "__main__":
    prepare(Path(sys.argv[1]))
