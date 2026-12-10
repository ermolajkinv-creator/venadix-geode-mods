#!/usr/bin/python3
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

def run(*cmd):
    subprocess.run(cmd, check=True)

def copy(bundle, item, root):
    dest = root/item["path"]
    dest.parent.mkdir(parents=True,exist_ok=True,mode=0o755)
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as out:
        tmp=Path(out.name)
        try:
            with bundle.open("files/"+item["path"]) as src:
                shutil.copyfileobj(src,out,1024*1024)
            os.fchmod(out.fileno(),item["mode"])
            out.flush()
            os.fsync(out.fileno())
            out.close()
            os.replace(tmp,dest)
        finally:
            tmp.unlink(missing_ok=True)

def check(bundle):
    entries=json.loads(bundle.read("files.json"))
    for entry in entries:
        with bundle.open("files/"+entry["path"]) as stream:
            if hashlib.file_digest(stream,"sha256").hexdigest()!=entry["sha256"]:
                raise ValueError(f"Файл повреждён: {entry['path']}")
    return entries

def main():
    parser=argparse.ArgumentParser(description="Обновление установленной WinterOS 0.1.1 до 0.1.2")
    parser.add_argument("--check",action="store_true",help="проверить файлы без установки")
    args=parser.parse_args()
    archive=Path(sys.argv[0]).resolve()
    with zipfile.ZipFile(archive) as bundle:
        entries=check(bundle)
        if args.check:
            print(f"Проверено файлов: {len(entries)}")
            return
        release=Path("/etc/winteros-release")
        if not release.is_file() or "NAME=WinterOS" not in release.read_text().splitlines() or not ({"VERSION=0.1.1","VERSION=0.1.2"} & set(release.read_text().splitlines())):
            sys.exit("Установите WinterOS 0.1.1 либо используйте новый образ для чистой установки.")
        if Path("/run/archiso/bootmnt/winter").exists():
            sys.exit("Это Live-сеанс. Запустите обновление в установленной WinterOS.")
        if os.geteuid():
            sys.exit("В терминале запустите: sudo python3 "+__import__("shlex").quote(str(archive)))
        root=Path("/")
        version="etc/winteros-release"
        bootstrap={"usr/local/share/winteros/trinity.asc","usr/local/lib/winteros/enable-trinity"}
        with open("/run/winter-apps-update.lock","a") as lock:
            fcntl.flock(lock,fcntl.LOCK_EX)
            for entry in entries:
                if entry["path"] in bootstrap: copy(bundle,entry,root)
            run("/usr/local/lib/winteros/enable-trinity")
            # Leave pacman's download size, transaction summary and confirmations visible.
            run("pacman","-Syu","--needed",*json.loads(bundle.read("packages.json")))
            for entry in entries:
                if entry["path"] not in bootstrap | {version}: copy(bundle,entry,root)
            run("systemctl","daemon-reload")
            run("systemctl","enable","--now","opt-winter-core.automount","opt-winter-miracle.automount")
            if shutil.which("update-desktop-database"):
                run("update-desktop-database","/usr/share/applications")
            copy(bundle,next(it for it in entries if it["path"]==version),root)
            print("Готово. Откройте «Центр WinterOS» в меню приложений.")
if __name__=="__main__":
    try: main()
    except (OSError,ValueError,zipfile.BadZipFile,subprocess.CalledProcessError) as err:
        sys.exit(str(err))
