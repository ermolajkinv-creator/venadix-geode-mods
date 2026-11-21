"""Author the optional non-colliding finish in Geometry Dash world units."""
import colorsys
import math
from dataclasses import dataclass

# Each arrangement names a material from the level, a lip to light (Y, inward
# direction), and points on the cheeks, jaw or crown relative to the caption's X.
PROFILES = {
    "my style": ("prism", 0, (165,-1), [(-60,105), (60,165)]),
    "cataclysm": ("rift", 19, (76,-1), [(-60,247), (60,217), (0,72)]),
    "slaughterhouse": ("rift", 17, (105,1), [(-60,165), (60,105)]),
    "slaughterhouse 2": ("cinder", 19, (165,-1), [(-60,105), (60,165), (0,225)]),
    "bloodbath": ("cinder", 11, (105,1), [(-30,165), (30,165)]),
    "acheron": ("steel", 30, (165,-1), [(-60,105), (60,165)]),
    "exasperation": ("prism", 0, (105,1), [(-60,165), (60,105), (0,255)]),
    "my style 2": ("steel", 0, (171,-1), [(-60,111), (60,111)]),
}

# Short paths are in world units on a 30-unit tile. The strongest stroke is
# cut by a softer return stroke or facet. Open gaps show the original surface.
MOTIFS = {
    "steel": [[(-9,1),(-6,4),(7,4)], [(-4,1),(3,1)]],
    "prism": [[(-8,0),(-1,6),(7,1),(0,-5),(-8,0)], [(-1,6),(0,0),(7,1)]],
    "rift": [[(-9,-6),(-3,1),(0,-1),(8,7)], [(-3,1),(-4,5),(-1,7)]],
    "cinder": [[(-8,-5),(-2,4),(1,5)], [(-2,-5),(4,3)], [(4,-4),(8,1)]],
}

TILES = {2,3,7,61,70,71,75,91,92,94,95,96,117,120,122,161,162,163,193,
         207,208,209,211,873,890,895,2540,2541}
TEETH = {8:(30,30),39:(30,14),103:(20,19),177:(30,30),178:(30,16),
         179:(20,20),216:(30,30),217:(30,14),218:(20,19)}
SIZES = {3638:(40,40), 503:(30,20), 3828:(16,16)}
ORBS = {36:(255,221,90), 84:(88,217,255), 141:(255,144,216),
        1022:(134,247,106), 1333:(255,101,91)}


@dataclass
class Tile:
    obj: dict
    x: float
    y: float
    width: float
    height: float


def tile_of(o):
    oid = int(o[1])
    if oid not in TILES or any(float(o.get(k, 0)) != 0 for k in (131,132)):
        return None
    angle = float(o.get(6, 0)) % 360
    if abs(angle - round(angle/90)*90) > .1:
        return None
    side = 16 if oid in (2540,2541) else 30
    w, h = (side * float(o.get(k, o.get(32, 1))) for k in (128,129))
    if round(angle/90) % 2:
        w,h = h,w
    if min(w,h) < 21 or max(w,h) > 91:
        return None
    return Tile(o, float(o[2]), float(o[3]), w,h)


def shade(rgb, amount):
    h,s,v = colorsys.rgb_to_hsv(*(c/255 for c in rgb))
    # A lit facet keeps some of its source hue even at the brightest point.
    value = min(1, (.46+.54*v)*amount)
    deg = round(h*360)
    return f"{deg if deg<=180 else deg-360}a{s*(1-.40*amount):.4f}a{value-1:.4f}a1a1"


def finish(title, drawing, cx, channels):
    motif, material, (rim_y,inward), marks = PROFILES[title]
    channel = channels.get(material, {})
    rgb = tuple(int(channel.get(k, 255)) for k in (1,2,3))
    result = []
    visible = [o for o in drawing if not {'1','2'}.intersection(o.get(57,'').split('.'))]
    eyes = [(float(o[2]),float(o[3])) for o in visible if int(o[1]) in ORBS]
    tiles = [tile for o in visible if (tile := tile_of(o)) is not None]

    def put(host, oid, x, y, w, h, angle, light, z):
        sw, sh = SIZES[oid]
        record = {1:str(oid), 2:str(round(x,4)), 3:str(round(y,4)), 6:f"{angle:.3f}",
                  24:"11", 25:str(40+z), 128:f"{w/sw:.5f}", 129:f"{h/sh:.5f}",
                  21:"1011", 41:"1", 43:shade(rgb, light), 96:"1", 64:"1", 67:"1"}
        if 57 in host:
            record[57] = host[57]
        result.append(record)

    def stroke(host,a,b,width,light,z):
        x,y=a; u,v=b
        put(host,3638,(x+u)/2,(y+v)/2,math.hypot(u-x,v-y),width,
            math.degrees(math.atan2(y-v,u-x)),light,z)

    # Merge neighbouring horizontal edges before fading inwards. A gap or a
    # different motion group starts its own lip, including on the lower jaw.
    edges = []
    for t in tiles:
        if abs(t.y-rim_y)>2.8 or abs(t.x-cx)>77:
            continue
        edge=t.y-inward*(t.height/2-2)
        if any(abs(t.x-x)<t.width/2+13 and abs(edge-y)<18 for x,y in eyes):
            continue
        edges.append((round(edge,2), t.obj.get(57,''), t.x-t.width/2, t.x+t.width/2, t.obj))
    runs = []
    for edge,group,left,right,host in sorted(edges,key=lambda e:e[:4]):
        if runs and (edge,group)==tuple(runs[-1][:2]) and left<=runs[-1][3]+.6:
            runs[-1][3] = max(right,runs[-1][3])
        else:
            runs.append([edge,group,left,right,host])
    for edge,_,left,right,host in runs:
        x=(right+left)/2; width=right-left-5
        depth=4.2 if motif=='steel' else 6
        put(host,503,x,edge+inward*depth/2,width,depth,0 if inward>0 else 180,.52,0)
        # Small breaks and varying lengths give a polished edge a direction.
        stroke(host,(left+3,edge),(x+width*.18,edge),1.05,.84,2)
        stroke(host,(x+width*.25,edge),(right-3,edge),.70,.57,2)

    # Put a narrow return on an outer cheek. Its gradient points into the tile.
    # On broken jaws use only the occupied portion, with the corner kept clear.
    for side in (-1,1):
        candidates=[t for t in tiles if (t.x-cx)*side>18 and abs(t.y-rim_y)<56]
        if not candidates:
            continue
        t=min(candidates,key=lambda t:abs(t.x-cx-side*60)+.65*abs(t.y-rim_y))
        x=t.x+side*(t.width/2-2)
        length=min(t.height-8,22)
        if any(abs(x-ex)<16 and abs(t.y-ey)<length/2+16 for ex,ey in eyes):
            continue
        put(t.obj,503,x-side*1.75,t.y,length,3.5,-side*90,.44,0)
        stroke(t.obj,(x,t.y-length/2),(x,t.y+length*.23),.8,.72,2)

    for dx,y in marks:
        x=cx+dx
        choices=[]
        for t in tiles:
            # Keep the whole engraving inside the parent face, even on a narrow tile.
            u=min(max(x,t.x-t.width/2+10),t.x+t.width/2-10)
            v=min(max(y,t.y-t.height/2+10),t.y+t.height/2-10)
            if any(math.hypot(u-ex,v-ey)<28 for ex,ey in eyes):
                continue
            choices.append((math.hypot(u-x,v-y),u,v,t))
        distance,u,v,t=min(choices,key=lambda c:c[0])
        if distance>36:
            raise ValueError(f"No cheek or crown surface at {title}: {dx},{y}")
        # Leave the middle of a manufactured panel free for its original inset.
        if motif=="prism":
            v=min(v+5.8,t.y+t.height/2-8)
        mirror=1 if dx<=0 else -1
        put(t.obj,3828,u,v,19,13,0,.35,0)
        for j,path in enumerate(MOTIFS[motif]):
            for i,(a,b) in enumerate(zip(path,path[1:])):
                pa=(u+mirror*a[0],v+a[1]);pb=(u+mirror*b[0],v+b[1])
                stroke(t.obj,pa,pb,1.32 if j==0 else .86,.80 if (i+j)%3==0 else .53,3)
        a,b=MOTIFS[motif][0][:2]
        stroke(t.obj,(u+mirror*a[0],v+a[1]),(u+mirror*(a[0]+b[0])/2,v+(a[1]+b[1])/2),.64,1.,4)

    # Select opposite teeth on the mouth edge. Interpolate in the tooth's own
    # coordinate system so flipped and rotated fangs keep the same inner bevel.
    teeth=[o for o in visible if int(o[1]) in TEETH and not any(float(o.get(k,0)) for k in (131,132))]
    for side in (-1,1):
        side_teeth=[o for o in teeth if (float(o[2])-cx)*side>5]
        if not side_teeth:
            continue
        o=min(side_teeth,key=lambda p:abs(float(p[2])-cx-side*51)+.6*abs(float(p[3])-rim_y))
        w,h=TEETH[int(o[1])]
        w*=float(o.get(128,o.get(32,1))); h*=float(o.get(129,o.get(32,1)))
        angle=-math.radians(float(o.get(6,0)))
        def local(u,v):
            u*=w*(-1 if o.get(4)=='1' else 1)
            v*=h*(-1 if o.get(5)=='1' else 1)
            return (float(o[2])+u*math.cos(angle)-v*math.sin(angle),
                    float(o[3])+u*math.sin(angle)+v*math.cos(angle))
        stroke(o,local(side*.34,-.34),local(side*.08,.18),1.25,.67,2)
        stroke(o,local(side*.33,-.32),local(side*.23,-.12),.65,.96,3)
        if h >= 19:
            stroke(o,local(side*.08,.18),local(-side*.16,-.20),.9,.43,2)

    # A native orb keeps its own rings and lid in front of this small pool of light.
    for o in visible:
        orb=int(o[1])
        if orb not in ORBS:
            continue
        diameter=38 if orb==1333 else 36
        put(o,3828,float(o[2]),float(o[3]),diameter*float(o.get(128,o.get(32,1))),
            diameter*float(o.get(129,o.get(32,1))),0,.65,0)
        glow=result[-1]
        glow[24]=o.get(24,"-1")
        glow[25]=str(int(o.get(25,0))-2)
        glow[43]=shade(ORBS[orb],.65)
    return result
