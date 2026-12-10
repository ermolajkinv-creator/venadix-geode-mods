"""Build the installed-system updater from two WinterOS source trees and verified media."""
import hashlib
import json
import os
from pathlib import Path
import sys
import zipfile

def package(root, previous, media, dest):
    files={}
    for file in sorted(root.rglob("*")):
        if not file.is_file() or "__pycache__" in file.parts: continue
        rel=file.relative_to(root)
        old=previous/rel
        if not old.is_file() or old.read_bytes()!=file.read_bytes():
            files[rel.as_posix()]=file
    for name in ("core26.snap","miracle.snap"):
        files["usr/local/share/winteros/media/"+name]=media/name
    metadata=[]
    tmp=dest.with_suffix(".partial")
    with zipfile.ZipFile(tmp,"w",zipfile.ZIP_DEFLATED) as z:
        for path,file in files.items():
            with file.open("rb") as f: digest=hashlib.file_digest(f,"sha256").hexdigest()
            metadata.append({"path":path,"mode":0o755 if os.access(file,os.X_OK) else 0o644,"sha256":digest})
            z.write(file,"files/"+path,zipfile.ZIP_STORED if path.endswith(".snap") else zipfile.ZIP_DEFLATED)
        z.writestr("files.json",json.dumps(metadata))
        def names(tree):return (tree/"usr/local/share/winteros/packages.txt").read_text().splitlines()
        z.writestr("packages.json",json.dumps(sorted(set(names(root))-set(names(previous)))))
        z.write(Path(__file__).with_name("update-main.py"),"__main__.py")
    tmp.replace(dest)
if __name__=="__main__":
    package(*map(Path,sys.argv[1:]))
