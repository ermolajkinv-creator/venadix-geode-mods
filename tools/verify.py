"""Verify distributable files independently of staging directories."""
import bz2
import gzip
import hashlib
import io
import plistlib
import struct
import subprocess
import tarfile
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
repo=ROOT/"repo"

def check(condition,message):
    if not condition: raise ValueError(message)

def sha(data):
    return hashlib.sha256(data).hexdigest()

def validate_binary(data,expected_type):
    magic,count=struct.unpack_from(">II",data)
    check(magic==0xcafebabe and count==2,"two architectures required")
    subtypes=set()
    for i in range(count):
        cpu,sub,offset,size,_=struct.unpack_from(">5I",data,8+i*20)
        image=data[offset:offset+size]
        head=struct.unpack_from("<8I",image)
        check(head[:4]==(0xfeedfacf,cpu,sub,expected_type),"invalid slice header")
        check(cpu==0x100000c,"unexpected CPU")
        subtypes.add(sub)
        pos=32
        sign=None
        target=None
        for _ in range(head[4]):
            cmd,n=struct.unpack_from("<II",image,pos)
            if cmd==0x1d: sign=struct.unpack_from("<II",image,pos+8)
            if cmd==0x32: target=struct.unpack_from("<II",image,pos+8)
            pos+=n
        check(target==(2,0x100000),"iOS 16 target")
        check(sign is not None,"missing code signature")
        start,length=sign
        signature=image[start:start+length]
        magic,total,slots=struct.unpack_from(">III",signature)
        check(magic==0xfade0cc0 and total<=len(signature),"code signature format")
        verified=False
        for s in range(slots):
            slot,cd_offset=struct.unpack_from(">II",signature,12+8*s)
            cd=signature[cd_offset:]
            if int.from_bytes(cd[:4],"big")!=0xfade0c02 or cd[37]!=2: continue
            hash_offset,_,_,n_code,code_limit=struct.unpack_from(">5I",cd,16)
            hash_size,shift=cd[36],cd[39]
            page=1<<shift
            check(hash_size==32 and code_limit==start and n_code==(code_limit+page-1)//page,"code directory mismatch")
            for n in range(n_code):
                d=image[n*page:min((n+1)*page,code_limit)]
                check(hashlib.sha256(d).digest()==cd[hash_offset+n*32:hash_offset+(n+1)*32],"bad signed page")
            verified=True
        check(verified,"missing SHA256 code directory")
    check(subtypes=={0,0x80000002},"arm64e must use the modern iOS ABI")

def main():
    raw=(repo/"Packages").read_bytes()
    check(gzip.decompress((repo/"Packages.gz").read_bytes())==raw,"gzip index")
    check(bz2.decompress((repo/"Packages.bz2").read_bytes())==raw,"bzip2 index")
    sums=(repo/"Release").read_text().split("SHA256:\n",1)[1].splitlines()
    for line in sums:
        digest,size,name=line.split()
        asset=(repo/name).read_bytes()
        check(sha(asset)==digest and len(asset)==int(size),name)
    packages=raw.decode().strip().split("\n\n")
    check(len(packages)==5,"five packages expected")
    for entry in packages:
        fields=dict(line.split(": ",1) for line in entry.splitlines() if not line.startswith(" "))
        path=repo/fields["Filename"]
        check(fields["Architecture"]=="iphoneos-arm64" and fields["SHA256"]==sha(path.read_bytes()),str(path))
        check(int(fields["Size"])==path.stat().st_size,"package size")
        stream=subprocess.check_output(["dpkg-deb","--fsys-tarfile",path])
        with tarfile.open(fileobj=io.BytesIO(stream)) as tar:
            files={p.name.removeprefix("./"):p for p in tar if p.isfile()}
            check(all(p.startswith("var/jb/Library/") for p in files),"rootless layout")
            def contents(name): return tar.extractfile(files[name]).read()
            if fields["Package"]=="dev.winter.home":
                b="var/jb/Library/PreferenceBundles/WinterHomePrefs.bundle/"
                t="var/jb/Library/MobileSubstrate/DynamicLibraries/WinterHome"
                check(plistlib.loads(contents(t+".plist"))["Filter"]["Bundles"]==["com.apple.springboard"],"filter")
                for name,kind in [(b+"WinterHomePrefs",8),(t+".dylib",6)]: validate_binary(contents(name),kind)
                for name in files:
                    if name.endswith(".plist"): plistlib.loads(contents(name))
                root=plistlib.loads(contents(b+"Root.plist"))["items"]
                pages={"General":root}
                for c in root:
                    if c.get("detail")=="WHSectionPrefs":
                        page=c["winterPage"]
                        check(page not in pages,"duplicate page")
                        pages[page]=plistlib.loads(contents(b+page+".plist"))["items"]
                settings={c["key"]:c for items in pages.values() for c in items if "key" in c}
                search=plistlib.loads(contents(b+"Search.plist"))
                check(len(pages)==11 and len(settings)==len(search)==58,"settings and search")
                for e in search:
                    cell=next(c for c in pages[e["page"]] if c.get("id")==e["key"])
                    check((cell["key"],cell["label"],cell["default"])==(e["key"],e["label"],e["default"]),"search target")
                presets=plistlib.loads(contents(b+"Presets.plist"))
                check(len(presets)==6,"presets")
                for preset in presets:
                    check(len(preset["settings"])==16 and "dockGesture" not in preset["settings"],"visual preset scope")
                    for key,v in preset["settings"].items():
                        if "validValues" in settings[key]: check(v in settings[key]["validValues"],key)
                check(fields["Version"]=="1.2.0","upgrade version")
                payload=contents(t+".dylib")
                for key in settings: check(key.encode()+b"\0" in payload, "no native implementation for "+key)
                gallery=plistlib.loads(contents(b+"Wallpapers.plist"))
                check(len(gallery)==8,"wallpaper count")
                for p in gallery:
                    im=Image.open(io.BytesIO(contents(b+"Walls/"+p["file"]+".jpg")))
                    check(im.size==(1170,2532),"wallpaper size"); im.verify()
                    Image.open(io.BytesIO(contents(b+"Thumbs/"+p["file"]+".png"))).verify()
            else:
                check(len(files)==32,"icon count")
                for name in files:
                    img=Image.open(io.BytesIO(contents(name)))
                    check(img.size==(180,180) and name.endswith("-large.png"),name)
                    img.verify()
    print("Verified 5 packages, 4 × 32 icons, 8 wallpapers, 58 controls in 11 sections, 6 presets and both signed Mach-O slices.")

if __name__=="__main__": main()
