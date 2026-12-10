"""Verify the original payload, hash the remastered image and pack the release."""
import hashlib
import json
from pathlib import Path
import re
import sys
import zipfile

def layout(path):
    pattern=r"^File data lba:\s*\d+ ,\s*(\d+) ,\s*\d+ ,\s*(\d+) , '(.*)'$"
    return {name:(int(lba)*2048,int(sz)) for lba,sz,name in re.findall(pattern,path.read_text(),re.M)}

def transfer(src,offset,size,callbacks):
    src.seek(offset)
    while size:
        b=src.read(min(size,1024*1024))
        if not b:raise EOFError(src.name)
        for callback in callbacks:callback(b)
        size-=len(b)

def main(project, work, previous_kit, previous_iso, latest_kit, dest):
    stage=work/"master"
    before,after=layout(stage/"previous.layout"),layout(stage/"new.layout")
    with zipfile.ZipFile(previous_kit) as z: previous=json.loads(z.read("manifest.json"))
    name="WinterOS-0.1.3-x86_64.iso"
    sparse=stage/"winter-sparse.iso"
    recipe=dict(previous,name=name,size=sparse.stat().st_size,previous_sha256=previous["sha256"],previous_size=previous["size"])
    with zipfile.ZipFile(latest_kit) as kit: latest=json.loads(kit.read("manifest.json"))
    if latest["previous_sha256"]!=previous["sha256"]:raise ValueError("Wrong 0.1.2 kit")
    prior={j["previous"]:j for cat in ("stock","downloads") for j in latest[cat]}
    recipe.update(previous_size=latest["size"],previous_sha256=latest["sha256"])
    jobs=[]
    for category in ("stock","downloads"):
        recipe[category]=[]
        for item in previous[category]:
            n=item["name"]
            path=n if category=="stock" else "/winter/"+("pkgs/" if n.endswith(".pkg.tar.zst") else "media/")+n
            prev,sz=before[path];cur,size=after[path]
            delta=item["offset"]-prev
            if not (size==sz and 0<=delta<=size-item["size"]):raise ValueError(n)
            job=dict(item,offset=cur+delta,previous=item["offset"])
            jobs.append(job)
            recipe[category].append(job)
    jobs.sort(key=lambda i:i["offset"])
    kit=dest/"WinterOS-0.1.3-download.pyz"
    tmp=kit.with_suffix(".partial")
    recipe["literals"]=[]
    h=hashlib.sha256()
    with zipfile.ZipFile(tmp,"w",zipfile.ZIP_DEFLATED,compresslevel=2) as z, previous_iso.open("rb") as original,sparse.open("rb") as gaps:
        if hashlib.file_digest(original,"sha256").hexdigest()!=previous["sha256"]:
            raise ValueError("Invalid 0.1.1 ISO")
        with z.open("literal.bin","w",force_zip64=True) as literal:
            pos=0
            for job in jobs+[{"offset":recipe["size"],"size":0}]:
                n=job["offset"]-pos
                if n<0:raise ValueError("Overlapping ISO extents")
                if n:
                    recipe["literals"].append([pos,n])
                    transfer(gaps,pos,n,[literal.write,h.update])
                if job["size"]:
                    digest=hashlib.sha256()
                    old_offset=job["previous"]
                    transfer(original,job["previous"],job["size"],[h.update,digest.update])
                    if digest.hexdigest()!=job["sha"]:raise ValueError(job["name"])
                    item=prior[old_offset]
                    if (item["size"],item["sha"])!=(job["size"],job["sha"]):raise ValueError("Wrong source extent")
                    job["previous"]=item["offset"]
                pos=job["offset"]+job["size"]
        recipe["sha256"]=h.hexdigest()
        z.writestr("manifest.json",json.dumps(recipe,ensure_ascii=False))
        z.write(project/"build/rebuild.py","__main__.py")
        z.write(project/"README.md","README.md")
    tmp.replace(kit)
    (dest/(name+".sha256")).write_text(h.hexdigest()+"  "+name+"\n")
    print(name,recipe["size"],h.hexdigest(),flush=True)
if __name__=="__main__":main(*(Path(x).resolve() for x in sys.argv[1:]))
