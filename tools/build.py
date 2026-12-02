"""Build rootless packages and a flat APT repository; requires Python, Pillow, numpy, dpkg."""
import bz2
import gzip
import hashlib
import os
import plistlib
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from email.utils import format_datetime
from pathlib import Path

from PIL import Image, ImageDraw

from art import PALETTES, icons, wallpapers
from settings import plist, write_settings

ROOT=Path(__file__).resolve().parents[1]
BUILD=Path(os.environ.get("WINTER_BUILD",ROOT/"build")).resolve()
OUTPUT=ROOT/"repo"
VERSION="1.1.0"
THEME_VERSION="1.0.0"
ARCH="iphoneos-arm64"


def run(*args, **kwargs):
    return subprocess.run([str(x) for x in args],check=True,**kwargs)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def native(bundle, inject):
    sdk=os.environ["IOS_SDK"]
    substrate=os.environ["SUBSTRATE_TBD"]
    headers=os.environ.get("IOS_CC","clang")
    linker=os.environ.get("IOS_LINK_CC",headers)
    lipo=os.environ.get("LIPO","lipo")
    ldid=os.environ.get("LDID","ldid")
    for name,src,dest in [("WinterHome","Appearance.m",inject/"WinterHome.dylib"),
                          ("WinterHomePrefs","Preferences.m",bundle/"WinterHomePrefs")]:
        parts=[]
        for arch in ("arm64","arm64e"):
            sources=[src,"QuickTools.m","LockInfo.m"] if src=="Appearance.m" else [src]
            part=BUILD/(name+"."+arch)
            flags=["-target",arch+"-apple-ios16.0","-isysroot",sdk]
            objects=[]
            for unit in sources:
                obj=BUILD/(Path(unit).stem+"."+arch+".o")
                run(headers,*flags,"-fobjc-arc","-fblocks","-Os","-Wall","-Wextra","-Werror",
                    "-Wno-unused-parameter","-c",ROOT/"native"/unit,"-o",obj)
                objects.append(obj)
            args=["-framework","UIKit","-framework","Foundation","-framework","QuartzCore","-framework","CoreGraphics"]
            if src=="Appearance.m":
                args+=["-dynamiclib","-Wl,-install_name,@rpath/WinterHome.dylib",substrate,
                       "-Wl,-rpath,/var/jb/Library/Frameworks","-Wl,-rpath,@loader_path/.jbroot/Library/Frameworks"]
            else:
                args+=["-bundle","-F"+str(Path(sdk)/"System/Library/PrivateFrameworks"),"-framework","Preferences"]
            run(linker,*flags,*objects,*args,"-o",part)
            parts.append(part)
        run(lipo,"-create",*parts,"-output",dest)
        run(ldid,"-S",dest)
        dest.chmod(0o755)


def mark(path):
    im=Image.new("RGB",(240,240),"#17233b"); d=ImageDraw.Draw(im)
    d.rounded_rectangle((14,14,225,225),radius=56,fill="#283c61",outline="#5284a5",width=4)
    for dx,dy in ((52,0),(26,45),(-26,45)):
        d.line((120-dx,120-dy,120+dx,120+dy),fill="#acf4f7",width=13)
    for x,y in ((68,120),(172,120),(94,75),(146,165),(94,165),(146,75)):
        d.ellipse((x-8,y-8,x+8,y+8),fill="#e1fffc")
    im.resize((120,120),Image.Resampling.LANCZOS).save(path)


def pack(stage,identifier,title,section,depends,description,version=VERSION):
    control=stage/"DEBIAN/control"
    control.parent.mkdir(exist_ok=True)
    metadata={"Package":identifier,"Name":title,"Version":version,"Architecture":ARCH,
              "Maintainer":"WinterRepo","Author":"WinterRepo","Section":section,"Depends":depends,
              "Description":description}
    if identifier=="dev.winter.home":
        metadata["Tag"]="role::enduser"
    control.write_text("".join(f"{key}: {value}\n" for key,value in metadata.items()))
    for path in [stage,*stage.rglob("*")]:
        if path.is_dir(): path.chmod(0o755)
        elif path.name not in {"WinterHome.dylib","WinterHomePrefs"}: path.chmod(0o644)
    name=identifier+"_"+version+"_"+ARCH+".deb"
    run("dpkg-deb","--root-owner-group","-Zxz","-z6","--build",stage,OUTPUT/"debs"/name)


def main():
    BUILD.mkdir(parents=True,exist_ok=True)
    # This directory and the repository output are reserved for this generator.
    stages=BUILD/"staging"
    if stages.exists(): shutil.rmtree(stages)
    stages.mkdir()
    OUTPUT.mkdir(exist_ok=True)
    (OUTPUT/"debs").mkdir(exist_ok=True)
    stage=stages/"home"
    lib=stage/"var/jb/Library"
    bundle=lib/"PreferenceBundles/WinterHomePrefs.bundle"
    inject=lib/"MobileSubstrate/DynamicLibraries"
    bundle.mkdir(parents=True); inject.mkdir(parents=True)
    native(bundle,inject)
    plist(inject/"WinterHome.plist",dict(Filter=dict(Bundles=["com.apple.springboard"])))
    plist(bundle/"Info.plist",dict(CFBundleName="WinterHomePrefs",CFBundleDisplayName="Winter Home",
          CFBundleIdentifier="dev.winter.home.prefs",CFBundleExecutable="WinterHomePrefs",
          CFBundlePackageType="BNDL",CFBundleVersion="2",CFBundleShortVersionString=VERSION,
          NSPrincipalClass="WinterHomePrefs"))
    plist(lib/"PreferenceLoader/Preferences/WinterHome.plist",dict(entry=dict(
          cell="PSLinkCell",bundle="WinterHomePrefs",detail="WinterHomePrefs",label="Winter Home",
          icon="icon.png",isController=True)))
    write_settings(bundle)
    mark(bundle/"icon.png"); shutil.copyfile(bundle/"icon.png",OUTPUT/"CydiaIcon.png")
    wallpapers(bundle)
    pack(stage,"dev.winter.home","Winter Home","Tweaks",
         "firmware (>= 16.0), firmware (<< 17.0), preferenceloader, mobilesubstrate | ellekit",
         "Home and lock screen, folders, badges, dock gestures, notification cards, Control Center and profiles.")
    theme_output=stages/"art"
    icons(theme_output)
    for name in PALETTES:
        theme=stages/name
        where=theme/"var/jb/Library/Themes"
        where.mkdir(parents=True)
        shutil.move(theme_output/f"Winter {name}.theme",where)
        # Versioned icon packages are immutable. Reuse earlier builds when updating only the tweak.
        if (OUTPUT/"debs"/f"dev.winter.icons.{name.lower()}_{THEME_VERSION}_{ARCH}.deb").is_file():
            continue
        pack(theme,"dev.winter.icons."+name.lower(),"Winter "+name+" Icons","Themes (SpringBoard)",
             "firmware (>= 16.0), com.spark.snowboard","32 original "+name+" icon designs for SnowBoard.", THEME_VERSION)
    packages=OUTPUT/"Packages"
    with packages.open("wb") as fd:
        run("dpkg-scanpackages","debs","/dev/null",cwd=OUTPUT,stdout=fd)
    index=packages.read_bytes()
    (OUTPUT/"Packages.gz").write_bytes(gzip.compress(index,mtime=0))
    (OUTPUT/"Packages.bz2").write_bytes(bz2.compress(index))
    date=format_datetime(datetime.now(timezone.utc),usegmt=True)
    lines=["Origin: WinterRepo","Label: WinterRepo","Suite: stable","Codename: winter",
           "Version: 1.0","Architectures: "+ARCH,"Components: main","Description: Winter Home and Winter themes for Sileo.",
           "Date: "+date,"SHA256:"]
    for path in sorted(OUTPUT.glob("Packages*")):
        lines.append(f" {digest(path)} {path.stat().st_size:16d} {path.name}")
    (OUTPUT/"Release").write_text("\n".join(lines)+"\n")
    (OUTPUT/".nojekyll").touch()

if __name__=="__main__":
    main()
