"""Render the WinterOS mark and derive its terminal silhouette from the SVG."""
from pathlib import Path
import subprocess
import sys
import tempfile
from PIL import Image

def draw(root, png):
    svg=root/"usr/share/icons/hicolor/scalable/apps/winteros.svg"
    subprocess.run(["inkscape",str(svg),f"--export-filename={png.resolve()}","-w","512","-h","512"],check=True)
    mask=Image.open(png).getchannel("A")
    bounds=mask.getbbox()
    width=32
    height=round(width*(bounds[3]-bounds[1])/(bounds[2]-bounds[0]))
    grid=mask.crop(bounds).resize((width,height),Image.Resampling.LANCZOS)
    lines=[]
    for y in range(0,height,2):
        row=""
        for x in range(width):
            top=grid.getpixel((x,y))>=115
            bottom=y+1<height and grid.getpixel((x,y+1))>=115
            row+=("█" if top and bottom else "▀" if top else "▄" if bottom else " ")
        lines.append(row.rstrip())
    brand=root/"usr/local/share/winteros/brand"
    brand.mkdir(parents=True,exist_ok=True)
    for name,color in [("fastfetch.txt","$1"),("neofetch.txt","${c1}")]:
        (brand/name).write_text(color+"\n".join(lines)+"\n")
if __name__=="__main__":draw(Path(sys.argv[1]),Path(sys.argv[2]))
