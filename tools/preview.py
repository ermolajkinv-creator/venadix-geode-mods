from pathlib import Path
import subprocess
import io
import tarfile
from PIL import Image,ImageDraw
from art import PALETTES, APPS
root=Path(__file__).resolve().parents[1]
def main():
    pic=Image.new("RGB",(600,302),"#1b283b")
    mask=Image.new("L",(64,64))
    ImageDraw.Draw(mask).rounded_rectangle((0,0,63,63),radius=15,fill=255)
    for row,palette in enumerate(PALETTES):
        deb=next((root/"repo/debs").glob("dev.winter.icons."+palette.lower()+"_*.deb"))
        with tarfile.open(fileobj=io.BytesIO(subprocess.check_output(["dpkg-deb","--fsys-tarfile",deb]))) as tar:
            for i,app in enumerate(("phone","chat","mail","compass","photo","camera","gear","music")):
                icon=tar.extractfile("./var/jb/Library/Themes/Winter "+palette+".theme/IconBundles/"+APPS[app]+"-large.png")
                img=Image.open(io.BytesIO(icon.read())).resize(mask.size,Image.Resampling.LANCZOS)
                pic.paste(img,(12+i*73,10+row*73),mask)
    pic.save(root/"repo/themes.jpg",quality=92,optimize=True)
if __name__=="__main__": main()
