"""Draw the original Winter Glow textures and package the three GD quality tiers."""
from pathlib import Path
import argparse
from io import BytesIO
import math
import plistlib
import random
import zipfile

from PIL import Image, ImageDraw, ImageFilter

import interface as ui
import player

ROOT = Path(__file__).parent
RESAMPLE = Image.Resampling.LANCZOS
SNOW = (220, 250, 255)
SKY = (117, 211, 247)


def mix(a, b, t):
    return tuple(round(v + (w-v)*t) for v, w in zip(a, b))


def sheet_sky():
    """Draw a horizontally repeating night panorama in logical background coordinates."""
    factor = 4
    w = 512
    image = Image.new('RGB', (w*factor, w*factor))
    draw = ImageDraw.Draw(image)
    stops = [(0,(38,62,103)), (.4,(76,125,166)), (.69,(151,205,222)), (1,(58,99,139))]
    for i in range(len(stops)-1):
        start, a = stops[i]
        end, b = stops[i+1]
        top, bottom = round(start*image.height), round(end*image.height)
        for y in range(top, bottom):
            draw.line((0,y,image.width,y), fill=mix(a,b,(y-top)/(bottom-top)))

    def points(seq):
        return [(round(x*factor),round(y*factor)) for x,y in seq]

    def poly(seq, color):
        draw.polygon(points(seq), fill=color)

    def line(seq, color, width):
        draw.line(points(seq), fill=color, width=max(1,round(width*factor)))

    def circle(x,y,r,col):
        draw.ellipse(points([(x-r,y-r),(x+r,y+r)]),fill=col)

    rnd = random.Random(191)
    for _ in range(95):
        x,y=rnd.uniform(3,509),rnd.uniform(8,236)
        r=rnd.choice([.36,.5,.72,1.05])
        circle(x,y,r,mix((86,147,182),SNOW,rnd.uniform(.25,.86)))
        if r==1.05:
            line([(x,y-2.4),(x,y+2.4)],(164,216,233),.43)
    # Soft light is confined to the moon and does not wash out the terrain.
    haze = Image.new('L',image.size)
    hd = ImageDraw.Draw(haze)
    hd.ellipse(points([(332,73),(398,139)]),fill=138)
    image.paste((183,234,249),(0,0,*image.size),haze.filter(ImageFilter.GaussianBlur(14*factor)))
    circle(365,106,20,(213,244,251))
    circle(365,106,18.7,(201,235,245))
    for x,y,r in [(356,109,3),(370,100,4),(368,115,2)]:
        circle(x,y,r,(193,228,242))

    # Each ridge is periodic across 512 units so adjacent background tiles join.
    def mountain(knots, base, lit, shade, cap):
        for offset in (-512,0,512):
            for i in range(1,len(knots)-1,2):
                (l,ly),(x,y),(r,ry)=knots[i-1:i+2]
                l,x,r=l+offset,x+offset,r+offset
                if r<0 or l>512: continue
                poly([(l,ly),(x,y),(r,ry),(r,512),(l,512)],base)
                foot=(x-(r-l)*.07,max(ly,ry)+28)
                p=(x+(l-x)*.34,y+(ly-y)*.34)
                q=(x+(r-x)*.34,y+(ry-y)*.34)
                poly([(l,ly),(x,y),foot,(l,512)],lit)
                poly([(x,y),(r,ry),(r,512),foot],shade)
                snowline = [(p[0]+4,p[1]-2),(p[0]+9,p[1]-8),
                            (x-5,y+18),(x-1,y+11),(x+4,y+15)]
                poly([p,(x,y),q,*reversed(snowline)],cap)
                poly([(x,y),q,(x+4,y+13)],mix(cap,shade,.37))
                line([(x-5,y+18),(x-9,y+31),(x-15,y+34)],mix(lit,cap,.28),.67)

    mountain([(-32,288),(27,231),(78,280),(133,207),(177,270),(242,234),
              (293,281),(347,213),(402,271),(454,219),(480,288)],
             (103,145,179),(134,175,198),(109,151,182),(184,218,230))
    mountain([(-37,354),(31,264),(69,303),(146,176),(201,279),(236,232),
              (294,315),(333,248),(378,287),(427,203),(475,354)],
             (62,103,143),(103,153,181),(68,116,153),(205,240,249))
    mountain([(-25,378),(46,315),(99,355),(178,295),(235,351),(277,284),
              (330,353),(398,301),(436,341),(459,316),(487,378)],
             (55,92,129),(81,130,154),(61,103,139),(145,190,204))

    def forest(seed, base, height, count, dark, light):
        rng=random.Random(seed)
        trees=[(i*512/count+rng.uniform(-3,3),rng.uniform(.42,1)*height) for i in range(count)]
        def ground(x):
            a=x/512*math.tau
            return base+7*math.sin(a*2+.8)+4*math.sin(a*3)
        for off in (-512,0,512):
            for x,h in trees:
                y=ground(x)
                if x+off+h*.3<0 or x+off-h*.3>512: continue
                x+=off
                for j in range(3):
                    a=.12+j*.24
                    half=h*(.22-.046*j)
                    top=y-h*(a+.49)
                    bottom=y-h*a
                    poly([(x,top),(x+half,bottom),(x+.18*half,bottom-2),(x-half,bottom)],dark)
                    poly([(x,top),(x-.87*half,bottom-1),(x-.3*half,bottom-4)],light)
                poly([(x-h*.035,y-h*.3),(x+h*.035,y-h*.3),(x+h*.035,y),(x-h*.035,y)],dark)
        ridge=[(x,ground(x)-4) for x in range(0,513,2)]
        poly(ridge+[(512,512),(0,512)],dark)

    forest(72,350,32,60,(59,106,137),(94,151,175))
    # Lake ice and interrupted reflections radiate out from the moon.
    poly([(0,349),(512,349),(512,512),(0,512)],(78,133,164))
    for j in range(116):
        y=rnd.uniform(350,442)
        x=rnd.uniform(5,506)
        reach=rnd.uniform(1,9)+(y-350)*.05
        shine=max(0,1-abs(x-365)/(26+(y-350)*.72))
        for o in (-512,0,512):
            line([(x-reach+o,y),(x+reach+o,y)],mix((85,143,172),(177,219,230),shine*.67+rnd.random()*.08),.55)
    forest(73,433,48,49,(40,79,112),(81,132,156))
    forest(74,480,62,36,(28,59,92),(65,113,140))
    return image


def menu_gradient(width, height):
    image = Image.new('RGB', (width, height))
    draw = ImageDraw.Draw(image)
    for y in range(height):
        color = mix((150,218,239), (34,68,107), y/(height-1))
        draw.line((0,y,width-1,y), fill=color)
    return image


def button(width,height,symbol):
    s=4
    im=Image.new('RGBA',(width*s,height*s))
    d=ImageDraw.Draw(im)
    scale=min(width,height)*s/100
    def pt(x,y):
        return (round(im.width/2+(x-50)*scale),round(im.height/2+(y-50)*scale))
    def poly(pts,color):d.polygon([pt(*p) for p in pts],fill=color)
    def line(pts,color,w):d.line([pt(*p) for p in pts],fill=color,width=max(1,round(w*scale)),joint='curve')
    def octagon(r,c):
        pts=[(50+r*math.cos(math.pi*(2*i+1)/8),50+r*math.sin(math.pi*(2*i+1)/8)) for i in range(8)]
        poly(pts,c)
    for r,col in [(51,(8,22,43)),(48,(173,234,250)),(45,(60,127,165)),
                  (42,(20,49,81)),(40,(77,145,182)),(38,(33,73,106))]:
        octagon(r,col)
    poly([(15,36),(35,15),(65,15),(85,35),(83,42),(16,61)],(43,88,122))
    line([(10,40),(26,24),(38,11),(58,11)],SNOW,1.3)
    line([(63,88),(74,82),(87,67)],(116,208,237),1.1)
    for x,y in [(26,28),(76,72)]:
        poly([(x,y-3),(x+1,y-1),(x+3,y),(x+1,y+1),(x,y+3),(x-1,y+1),(x-3,y),(x-1,y-1)],SNOW)
    dark=(12,35,58)
    blue=(134,216,240)
    if symbol=='play':
        tri=[(37,27),(72,50),(37,74)]
        poly([(33,22),(80,50),(33,80)],dark);poly(tri,blue)
        poly([(37,27),(72,50),(44,46)],SNOW);line(tri+[tri[0]],SNOW,1.7)
    if symbol=='cube':
        poly([(28,32),(60,26),(74,37),(74,64),(42,73),(28,62)],dark)
        poly([(32,33),(60,29),(70,37),(42,43)],SNOW)
        poly([(32,35),(41,44),(41,68),(32,60)],(72,154,190))
        poly([(44,44),(70,39),(70,62),(44,69)],blue)
        for x,y in [(49,49),(61,46)]:poly([(x,y),(x+4,y-1),(x+4,y+4),(x,y+5)],dark)
        line([(50,60),(63,57)],dark,2.7)
    if symbol=='tools':
        line([(32,66),(63,34)],dark,8);line([(32,65),(64,33)],blue,5.2)
        poly([(44,29),(52,25),(65,28),(74,37),(61,34),(55,32)],SNOW)
        line([(38,34),(65,62)],dark,7);line([(38,33),(65,61)],SNOW,4)
        poly([(30,28),(41,30),(45,38),(40,42),(29,35)],blue)
    if symbol=='gear':
        pts=[]
        for i in range(32):
            a=i*math.tau/32;r=23 if i%4 in (0,1) else 17
            pts.append((50+r*math.cos(a),50+r*math.sin(a)))
        poly(pts,SNOW);d.ellipse([pt(41,41),pt(59,59)],fill=dark)
    if symbol=='cup':
        line([(34,35),(26,35),(29,46),(38,50)],blue,3)
        line([(66,35),(74,35),(71,46),(62,50)],blue,3)
        poly([(33,30),(67,30),(63,47),(56,55),(52,57),(52,63),(61,66),(61,69),(39,69),(39,66),(47,63),(47,57),(39,51)],SNOW)
        poly([(56,34),(63,34),(60,46),(55,50)],blue)
    if symbol=='stats':
        for i,h in enumerate((12,22,32)):
            x=30+i*15
            poly([(x,64-h),(x+10,62-h),(x+10,64),(x,66)],SNOW if i==2 else blue)
        line([(28,69),(73,69)],SKY,2)
    # Pin a soft reflection to the upper bevel and the symbol, leaving the silhouette crisp.
    glow=Image.new('RGBA',im.size)
    gd=ImageDraw.Draw(glow)
    gd.line([pt(14,36),pt(36,14),pt(58,14)],fill=(122,221,255,159),width=max(1,round(scale*2.4)))
    if symbol=='play':
        gd.line([pt(38,28),pt(65,46)],fill=(163,236,255,130),width=max(1,round(scale*2)))
    return Image.alpha_composite(im,glow.filter(ImageFilter.GaussianBlur(scale*2.1)))


def png(im):
    data=BytesIO()
    im.save(data,format='PNG')
    return data.getvalue()


def plist(atlas,frames,texture):
    meta=dict(format=3,textureFileName=texture,realTextureFileName=texture,
              size=f'{{{atlas.width},{atlas.height}}}',pixelFormat='RGBA8888',premultiplyAlpha=False)
    return plistlib.dumps(dict(frames=frames,metadata=meta))


def pack_sheet(frames,drawn,scale):
    """Shelf-pack only the UI frames replaced by this pack; Texture Loader stacks the rest."""
    gap=2*scale
    sizes={f.name:f.size(scale) for f in frames}
    ordered=sorted(sizes,key=lambda n:(-sizes[n][1],-sizes[n][0],n))
    minimum=max(w for w,_ in sizes.values())+2*gap
    maximum=1024*scale
    choices=[]
    for width in [minimum,*range(((minimum+63)//64)*64,maximum+1,64)]:
        shelves=[]
        poses={}
        for name in ordered:
            w,h=sizes[name]
            for shelf in shelves:
                if shelf[0]+w+gap<=width:
                    break
            else:
                y=shelves[-1][1]+shelves[-1][2]+gap if shelves else gap
                shelf=[gap,y,h]
                shelves.append(shelf)
            poses[name]=(shelf[0],shelf[1])
            shelf[0]+=w+gap
        height=shelves[-1][1]+shelves[-1][2]+gap
        used=max(s[0] for s in shelves)
        if height<=maximum:
            choices.append(((max(used,height),used*height),used,height,poses))
    _,width,height,poses=min(choices,key=lambda c:c[0])
    atlas=Image.new('RGBA',(width,height))
    metadata={}
    for name,(w,h) in sizes.items():
        x,y=poses[name]
        atlas.paste(drawn[name].resize((w,h),RESAMPLE),(x,y))
        metadata[name]=dict(aliases=[],spriteOffset='{0,0}',spriteSize=f'{{{w},{h}}}',
            spriteSourceSize=f'{{{w},{h}}}',textureRect=f'{{{{{x},{y}}},{{{w},{h}}}}}',textureRotated=False)
    return atlas,metadata


def preview_image(drawn,path):
    im=menu_gradient(920,562).convert('RGBA')
    def place(key,x,y,w,h):
        sprite=drawn[key+'_001.png'].copy()
        sprite.thumbnail((w,h),RESAMPLE)
        im.alpha_composite(sprite,(x-sprite.width//2,y-sprite.height//2))
    place('GJ_logo',460,62,636,83)
    for i,key in enumerate(['GJ_createBtn','GJ_dailyBtn','GJ_gauntletsBtn','GJ_searchBtn','GJ_featuredBtn']):
        place(key,166+147*i,192,111,111)
    for i,key in enumerate(['gj_iconBtn_on','gj_shipBtn_off','GJ_undoBtn','GJ_zoomInBtn','PBtn_Jump','GJ_practiceBtn','GJ_replayBtn']):
        place(key,140+107*i,308,59,57)
    for i,key in enumerate(['secretCoinUI','secretCoinUI2','GJ_checkpointBtn','GJ_pauseBtn_clean']):
        place(key,304+i*104,392,54,50)
    place('GJ_levelComplete',460,489,500,60)
    im.convert('RGB').save(path)


def add_sheets(entries, specs, drawn, scale, tag, prefix):
    for sheet in sorted({f.sheet for f in specs}):
        atlas,frames=pack_sheet([f for f in specs if f.sheet==sheet],drawn,scale)
        texture=prefix+sheet+tag+'.png'
        native='GJ_LaunchSheet' if sheet=='Launch' else 'GJ_GameSheet'+sheet
        entries[texture]=png(atlas)
        entries[native+tag+'.plist']=plist(atlas,frames,texture)


def add_player(entries, atlases):
    for name,atlas,frames in atlases:
        entries[name+'.png']=png(atlas)
        entries[name+'.plist']=plist(atlas,frames,name+'.png')


def write_archive(entries, out):
    out.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED) as pack:
        for name,data in sorted(entries.items()):
            info=zipfile.ZipInfo(name,(2026,1,1,0,0,0))
            pack.writestr(info,data,compress_type=zipfile.ZIP_DEFLATED)


def build(out,preview=None):
    entries={'pack.json':(ROOT/'pack.json').read_bytes()}
    for notice in sorted(ui.FONTS.glob('*.txt')):
        entries['licenses/'+notice.name]=notice.read_bytes()
    specs=ui.frames()
    drawn={}
    for f in specs:
        if f.style=='original':
            drawn[f.name]=button(*f.size(1),f.symbol).resize(f.uhd,RESAMPLE)
        else:
            drawn[f.name]=ui.render(f)
    sky=sheet_sky()
    cover=sky.crop((70*4,105*4,465*4,500*4)).resize((256,256),RESAMPLE).convert('RGBA')
    cover.alpha_composite(drawn['GJ_playBtn_001.png'].resize((126,126),RESAMPLE),(66,76))
    entries['pack.png']=png(cover)
    for scale,tag in [(1,''),(2,'-hd'),(4,'-uhd')]:
        entries['GJ_gradientBG'+tag+'.png']=png(menu_gradient(30*scale,320*scale))
        for i,color in enumerate(ui.PANEL_COLORS,1):
            entries[f'GJ_square0{i}{tag}.png']=png(ui.surface(80,scale,color,True))
        entries['GJ_squareB_01'+tag+'.png']=png(ui.surface(86,scale,(34,65,94),True))
        for i,color in enumerate(ui.BUTTON_COLORS,1):
            entries[f'GJ_button_0{i}{tag}.png']=png(ui.surface(40,scale,color,False))
        entries['GJ_progressBar_001'+tag+'.png']=png(ui.progress(scale))
        for name,(w,h) in ui.SLIDERS.items():
            entries[name+tag+'.png']=png(ui.slider(name,w,h,scale))
        add_sheets(entries, specs, drawn, scale, tag, 'WinterUI')
    add_player(entries, player.atlases())
    write_archive(entries, out)
    if preview:
        preview_image(drawn,preview)

if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('output',type=Path)
    args.add_argument('--preview',type=Path)
    options=args.parse_args()
    build(options.output,options.preview)
