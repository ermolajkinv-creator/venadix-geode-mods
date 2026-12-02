"""Generate original Winter pictograms and winter landscapes from vector geometry."""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from settings import plist

PALETTES = {
    "Glacier": ("142e62","4386be","bfefff","f0fbff"),
    "Aurora": ("112e43","306e65","90f6c6","e3ffef"),
    "Amethyst": ("33204d","80578e","dfb5ff","fff0ff"),
    "Graphite": ("202431","535a6b","b4bdcc","fcfbf7"),
}
# Separate IDs can share an image when they serve the same purpose.
APPS = {
    "phone":"com.apple.mobilephone", "chat":"com.apple.MobileSMS", "mail":"com.apple.mobilemail",
    "compass":"com.apple.mobilesafari", "photo":"com.apple.mobileslideshow", "camera":"com.apple.camera",
    "gear":"com.apple.Preferences", "clock":"com.apple.mobiletimer", "store":"com.apple.AppStore",
    "files":"com.apple.DocumentsApp", "note":"com.apple.mobilenotes", "check":"com.apple.reminders",
    "weather":"com.apple.weather", "map":"com.apple.Maps", "music":"com.apple.Music",
    "podcast":"com.apple.podcasts", "home":"com.apple.Home", "heart":"com.apple.Health",
    "wallet":"com.apple.Passbook", "book":"com.apple.iBooks", "video":"com.apple.facetime",
    "tv":"com.apple.tv", "calc":"com.apple.calculator", "plane":"ph.telegra.Telegraph",
    "play":"com.google.ios.youtube", "stack":"org.coolstar.SileoStore", "code":"com.github.ios",
    "pin":"com.apple.findmy", "weatherline":"com.apple.stocks", "film":"com.apple.clips",
    "shortcuts":"com.apple.shortcuts", "mic":"com.apple.VoiceMemos",
}

def color(s):
    return tuple(bytes.fromhex(s))

def glyph(target, key, ink, accent):
    d=ImageDraw.Draw(target)
    scale=target.width/100
    def coords(points):
        return [(round(x*scale),round(y*scale)) for x,y in points]
    def path(*points,w=4,c=ink):
        ps=coords(points); width=max(1,round(w*scale))
        d.line(ps,fill=c,width=width,joint="curve")
        r=width/2
        for x,y in (ps[0],ps[-1]):
            d.ellipse((x-r,y-r,x+r,y+r),fill=c)
    def ring(x,y,r,c=ink,w=4):
        d.ellipse(((x-r)*scale,(y-r)*scale,(x+r)*scale,(y+r)*scale),outline=c,width=round(w*scale))
    def dot(x,y,r,c=ink):
        d.ellipse(((x-r)*scale,(y-r)*scale,(x+r)*scale,(y+r)*scale),fill=c)
    def box(x,y,X,Y,r=5,c=ink,w=4):
        d.rounded_rectangle((x*scale,y*scale,X*scale,Y*scale),radius=r*scale,outline=c,width=round(w*scale))
    def poly(*points,c=ink):
        d.polygon(coords(points),fill=c)
    if key=="phone":
        path((35,30),(30,38),(33,48),(42,59),(53,67),(63,70),(70,62),(61,55),(55,60),(44,52),(39,45),(44,40),(35,30))
    elif key=="chat":
        box(26,31,74,63,12); path((40,62),(36,72),(51,63)); [dot(x,47,2,accent) for x in (38,50,62)]
    elif key=="mail":
        box(24,33,76,68); path((27,37),(50,54),(73,37),c=accent)
    elif key=="compass":
        ring(50,50,25); poly((60,34),(54,54),(40,66),(46,46),c=accent); path((50,28),(50,32),w=2)
    elif key=="photo":
        for i in range(8):
            a=i*math.pi/4; ring(50+13*math.cos(a),50+13*math.sin(a),9,ink if i%2 else accent,3)
        dot(50,50,4)
    elif key=="camera":
        box(23,36,77,68); path((36,36),(40,30),(55,30),(59,36)); ring(50,52,10,accent); dot(68,42,2)
    elif key=="gear":
        ring(50,50,18); ring(50,50,8,accent)
        for i in range(8):
            a=i*math.pi/4; path((50+17*math.cos(a),50+17*math.sin(a)),(50+23*math.cos(a),50+23*math.sin(a)),w=5)
    elif key=="clock":
        ring(50,50,24); path((50,34),(50,51),(62,57),c=accent)
    elif key=="store":
        path((32,66),(54,30)); path((49,32),(69,66)); path((28,56),(72,56),c=accent)
    elif key=="files":
        path((27,64),(27,35),(42,35),(48,41),(73,41),(73,64),(27,64)); path((33,48),(65,48),c=accent)
    elif key=="note":
        box(32,26,68,74); path((40,38),(60,38),c=accent); path((40,48),(61,48)); path((40,58),(54,58))
    elif key=="check":
        for y in (35,49,63):
            path((28,y),(31,y+3),(36,y-4),c=accent,w=3); path((43,y),(69,y))
    elif key=="weather":
        ring(58,41,12,accent); path((32,63),(26,58),(28,51),(35,48),(40,41),(49,40),(56,48),(64,49),(69,54),(67,62),(32,63))
    elif key=="map":
        path((28,38),(43,31),(57,38),(72,31),(72,65),(57,72),(43,65),(28,72),(28,38)); path((43,32),(43,64),c=accent,w=3); path((57,40),(57,70),w=2)
    elif key=="music":
        path((41,62),(41,35),(67,29),(67,57)); path((42,43),(66,37),w=3,c=accent); dot(36,63,7); dot(61,58,7)
    elif key=="podcast":
        ring(50,46,21); ring(50,46,13,accent); dot(50,46,4); path((47,56),(49,71),(52,71),(54,56),w=4)
    elif key=="home":
        path((24,48),(50,27),(76,48)); path((31,48),(31,69),(46,69),(46,55),(56,55),(56,69),(69,69),(69,48))
    elif key=="heart":
        path((50,69),(29,48),(29,38),(34,33),(42,32),(50,40),(58,32),(66,33),(71,38),(71,47),(50,69))
    elif key=="wallet":
        box(26,33,74,68); path((30,41),(68,41),c=accent); box(56,47,75,59,r=3,w=3)
    elif key=="book":
        path((50,39),(40,34),(27,33),(27,62),(40,63),(50,68),(60,63),(73,62),(73,33),(60,34),(50,39),(50,67))
    elif key=="video":
        box(26,35,58,65,6); path((59,45),(73,37),(73,64),(59,56),c=accent)
    elif key=="tv":
        box(24,31,76,64); path((41,70),(59,70)); poly((46,40),(46,55),(58,48),c=accent)
    elif key=="calc":
        box(32,25,68,75); box(38,32,62,43,2,c=accent,w=2)
        for x in (41,50,59):
            for y in (52,62): dot(x,y,2)
    elif key=="plane":
        path((24,47),(76,28),(63,72),(46,57),(40,65),(40,52),(24,47)); path((41,52),(65,36),(47,56),w=2,c=accent)
    elif key=="play":
        box(23,33,77,67,10); poly((45,40),(45,60),(61,50),c=accent)
    elif key=="stack":
        path((26,41),(50,28),(74,41),(50,55),(26,41)); path((27,51),(50,64),(73,51),c=accent); path((30,61),(50,73),(70,61),w=3)
    elif key=="code":
        path((36,39),(26,50),(36,61)); path((64,39),(74,50),(64,61)); path((54,34),(46,66),c=accent)
    elif key=="pin":
        path((50,73),(33,52),(32,41),(39,31),(50,28),(61,31),(68,41),(67,52),(50,73)); ring(50,44,7,accent)
    elif key=="weatherline":
        path((26,62),(39,49),(48,55),(67,33),c=accent); path((27,31),(27,69),(73,69),w=3)
    elif key=="film":
        box(27,30,73,70); path((37,31),(37,68),w=2); path((63,31),(63,68),w=2); poly((46,42),(46,58),(57,50),c=accent)
    elif key=="shortcuts":
        path((25,45),(50,30),(75,45),(50,60),(25,45)); path((26,56),(50,70),(74,56),c=accent)
    elif key=="mic":
        box(42,27,58,58,8); path((35,48),(36,56),(42,63),(50,65),(58,63),(64,56),(65,48),c=accent); path((50,65),(50,71)); path((42,72),(58,72))
    else:
        raise KeyError(key)

def icons(themes):
    for name,palette in PALETTES.items():
        lo,hi,accent,ink=map(color,palette)
        size=360
        y,x=np.mgrid[0:size,0:size]/(size-1)
        mix=np.clip(0.11+0.57*y+0.30*x+0.12*np.sin(4*x-3*y),0,1)[...,None]
        base=Image.fromarray(((1-mix)*lo+mix*hi).astype("uint8"))
        draw=ImageDraw.Draw(base)
        draw.rounded_rectangle((12,12,347,347),radius=72,width=3,outline=tuple((a+b)//2 for a,b in zip(hi,accent)))
        dest=themes/f"Winter {name}.theme"/"IconBundles"
        dest.mkdir(parents=True,exist_ok=True)
        for key,bundle_id in APPS.items():
            img=base.copy()
            glyph(img,key,ink,accent)
            img.resize((180,180),Image.Resampling.LANCZOS).save(dest/(bundle_id+"-large.png"),optimize=True)

PAPERS = [
    ("glacier","Ледниковое озеро","142448","688eac","cbecec",0),
    ("aurora","Северное сияние","081831","193f53","86efd7",1),
    ("amethyst","Аметистовое небо","221839","724a80","dab3ed",1),
    ("polar-rose","Полярная роза","322038","a7687b","f7cada",0),
    ("graphite","Графитовые вершины","171b28","535c70","c7d7e2",0),
    ("amber","Янтарный вечер","342339","aa6858","ffcb99",0),
    ("tundra","Зимняя тундра","182b29","496759","d0e8bc",0),
    ("night","Полярная ночь","0b1230","32476e","859ee2",1),
]

def wallpapers(bundle):
    width,height=1170,2532
    x=np.linspace(0,1,width,dtype="float32")[None,:]
    y=np.linspace(0,1,height,dtype="float32")[:,None]
    manifest=[]
    (bundle/"Walls").mkdir(parents=True,exist_ok=True)
    (bundle/"Thumbs").mkdir(parents=True,exist_ok=True)
    for i,(ident,title,lower,upper,highlight,aurora) in enumerate(PAPERS):
        low,high,light=[np.asarray(color(c),dtype="float32") for c in (lower,upper,highlight)]
        t=np.clip(.15+.80*y+.11*np.sin(x*3+i),0,1)[...,None]
        pixels=low*(1-t)+high*t
        if aurora:
            for j in range(3):
                center=.30+.10*j+.075*np.sin(6*x+i+j*.74)+.05*np.cos(2*x+i)
                a=(np.exp(-abs(y-center)/(.021+.012*j))*.41)[...,None]
                pixels=pixels*(1-a)+light*a
        else:
            sun=np.clip(1-np.sqrt(((x-.64+.035*i)*.48)**2+(y-.40)**2)/.14,0,1)[...,None]**2
            pixels=pixels*(1-.65*sun)+light*.65*sun
        for j in range(3):
            ridge=.63+.09*j+.062*np.sin((4+j)*x+i*.67+j)+.024*np.cos(x*13+j*.6+i)
            shade=np.clip(.72-.22*j+.13*np.maximum(0,(y-ridge)*5),0,1)[...,None]
            mountain=low*(1-shade)+high*shade
            snow=np.maximum(0,1-abs(y-ridge)/(.003+.007*(1+np.cos(x*21+j))))[...,None]*.56
            mountain=mountain*(1-snow)+light*snow
            pixels=np.where((y>=ridge)[...,None],mountain,pixels)
        rng=np.random.default_rng(i+105)
        pixels+=rng.normal(0,.8,(height,width,1)).astype("float32")
        image=Image.fromarray(np.uint8(np.clip(pixels,0,255)))
        d=ImageDraw.Draw(image)
        if aurora:
            for j in range(100):
                xx,yy=rng.integers(10,width-10),rng.integers(15,int(height*.48))
                d.ellipse((xx,yy,xx+2,yy+2),fill=tuple(int(v*.65) for v in light))
        image.save(bundle/"Walls"/(ident+".jpg"),quality=87,optimize=True)
        image.resize((64,94),Image.Resampling.LANCZOS).save(bundle/"Thumbs"/(ident+".png"))
        manifest.append(dict(file=ident,title=title))
    plist(bundle/"Wallpapers.plist",manifest)
