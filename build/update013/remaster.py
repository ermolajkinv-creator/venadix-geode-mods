"""Make a sparse remaster from a WinterOS 0.1.1 release kit and verified local media."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import zipfile

def main(project,work,previous_kit):
    def run(*cmd,**kwargs): return subprocess.run(cmd,check=True,**kwargs)
    stage=work/"master"
    stage.mkdir(exist_ok=True)
    old=stage/"base.iso"
    with zipfile.ZipFile(previous_kit) as kit,old.open("wb") as target,kit.open("literal.bin") as literal:
        recipe=json.loads(kit.read("manifest.json"))
        target.truncate(recipe["size"])
        for offset,n in recipe["literals"]:
            target.seek(offset)
            while n:
                b=literal.read(min(n,1024*1024))
                if not b: raise EOFError("literal.bin")
                target.write(b)
                n-=len(b)
    def layout(image,file):
        with file.open("w") as out:
            run("xorriso","-indev","stdio:"+str(image),"-pvd_info","-report_el_torito","plain","-report_system_area","plain","-find","/","-type","f","-exec","report_lba","--",stdout=out,stderr=subprocess.DEVNULL)
    layout(old,stage/"previous.layout")
    mapping=[]
    def add(src,dest): mapping.extend(["-map",str(src),dest])
    for name in ("root","live"):
        tree=project/name
        for file in [tree,*tree.rglob("*")]:
            file.chmod(0o755 if file.is_dir() or file.stat().st_mode & 0o111 else 0o644)
        add(tree,"/winter/"+name)
    for name in ("grub.cfg","loopback.cfg"):
        f=stage/name
        run("xorriso","-osirrox","on","-overwrite","on","-indev","stdio:"+str(old),"-extract","/boot/grub/"+name,f,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        f.write_text(f.read_text().replace("WinterOS 0.1.1","WinterOS 0.1.3"))
        f.chmod(0o644)
        add(f,"/boot/grub/"+name)
    lock=json.loads((project/"build/update012/media-lock.json").read_text())
    lock += json.loads((project/"build/update013/media-lock.json").read_text())
    for item in lock:
        file=(work/item["file"]).resolve(strict=True)
        with file.open("rb") as stream:
            if hashlib.file_digest(stream,"sha256").hexdigest()!=item["sha256"]: raise ValueError(file)
        file.chmod(0o644)
        add(file,item["iso"])
    master=stage/"winter-sparse.iso"
    with (stage/"master.log").open("w") as log:
        proc=subprocess.Popen(["xorriso","-indev","stdio:"+str(old),"-outdev","stdio:/dev/fd/1","-uid","0","-gid","0",*mapping,"-boot_image","any","replay","-volume_date","uuid","2026112210413100","-commit","-end"],stdout=subprocess.PIPE,stderr=log)
        with proc.stdout as pipe:
            run("dd","bs=64K","iflag=fullblock","conv=sparse","of="+str(master),"status=none",stdin=pipe)
        if proc.wait(): raise RuntimeError("xorriso failed; see master.log")
    layout(master,stage/"new.layout")
if __name__=="__main__":
    main(*(Path(x).resolve() for x in sys.argv[1:]))
