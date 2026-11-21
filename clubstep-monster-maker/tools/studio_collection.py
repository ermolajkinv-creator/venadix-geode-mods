"""Original Clubstep heads. All dimensions are in Geometry Dash world units."""
import colorsys
import math
from dataclasses import dataclass

from gallery_finish import ORBS


@dataclass(frozen=True)
class Head:
    name: str
    colors: str             # enamel, metal, edge light, contrasting inlay
    teeth: tuple            # length per column, zero leaves a gap
    eyes: tuple             # left and right orb IDs and lid shape
    crest: str
    lower_tusks: bool = False


# Aperture heights at the outer and inner corners of the eye, as fractions
# of the socket width. "wink" closes the left socket further than the right.
LIDS = {"angry": (.35,-.22), "narrow": (.10,-.22), "flat": (.18,.18),
        "open": (.50,.50), "wink": (.04,.04)}
HEADS = (
    Head("Cinder Kiln", "21171c 703729 ff9950 eec79c", (30,12,18,12,30), (1333,36,"narrow"), "chimneys"),
    Head("Tidehook", "121f31 255573 6de6ed f3bb69", (24,15,0,18,34), (84,36,"wink"), "hooks", True),
    Head("Glass Moth", "23182f 593767 d896ff 73eee6", (15,24,32,24,15), (141,141,"angry"), "wings"),
    Head("Bellwarden", "26212a 655346 e7c478 9cbdd4", (26,14,20,14,26), (36,36,"flat"), "bells"),
    Head("Split Crown", "251b2e 593757 e88bdc f8d382", (29,12,14,0,34), (141,36,"wink"), "crown"),
    Head("Geargrin", "1b2630 3e5363 c2e6ed f8a862", (16,29,13,29,16), (36,84,"open"), "gears"),
    Head("Lantern Eel", "11252a 225a63 74eed2 ffcd71", (31,18,12,0,24), (1022,36,"narrow"), "lure"),
    Head("Black Anvil", "1d1d25 464552 d0b8ba ff7555", (34,14,0,14,34), (1333,1333,"angry"), "anvil", True),
    Head("Moss Idol", "192820 385c48 a2e78d e6bc80", (21,17,26,17,21), (1022,36,"flat"), "antlers"),
    Head("Bone Loom", "25222b 514653 e1d8c4 c58391", (22,14,32,14,22), (36,141,"narrow"), "ribs"),
    Head("Prism Jackal", "1e1b33 4b4475 b7a6ff 7de8ff", (33,13,11,13,33), (84,141,"angry"), "ears"),
    Head("Copper Coil", "2a2020 78523e f4b479 7de8c8", (16,28,12,28,16), (1022,36,"wink"), "coils"),
    Head("Hollow Abbey", "221e32 4b3c60 c5a3fb f4d18e", (28,15,8,15,28), (141,36,"narrow"), "spires", True),
    Head("Glacier Ram", "132a39 31596a 99eaff defffc", (17,31,15,31,17), (84,84,"angry"), "horns"),
    Head("Ash Widow", "291b26 623143 ef8a9a d7b5cf", (12,25,32,25,12), (1333,141,"narrow"), "legs"),
    Head("Void Compass", "171e30 384361 8bbafa f6da91", (25,11,29,11,25), (84,36,"open"), "compass"),
    Head("Floodgate", "1c2931 395f73 70dfed f5c071", (28,0,14,0,28), (84,1022,"flat"), "pistons", True),
    Head("Sunscar", "2f2020 7d4c36 ffce68 ff8976", (14,20,30,20,14), (36,1333,"wink"), "sun"),
    Head("Briar Bite", "162823 345547 85e59b e7a0a0", (30,18,0,13,26), (1022,141,"angry"), "thorns"),
    Head("Rail Wraith", "1c2231 424b60 b5c8ed f09d85", (30,21,15,0,19), (1333,84,"narrow"), "rails"),
    Head("Opal Scarab", "14282d 33666b 91efdc eea8ef", (12,22,33,22,12), (1022,84,"open"), "scarab"),
    Head("War Drum", "2b2021 684440 f39976 f9d990", (25,20,12,20,25), (1333,36,"flat"), "drums"),
    Head("Rift Diver", "172934 395a6c 99daed f8b988", (25,14,11,14,25), (84,36,"open"), "diver"),
    Head("Wickhound", "292128 624454 ffc384 f78fb6", (34,16,12,0,24), (36,141,"wink"), "candles"),
    Head("Quill King", "212535 484b67 c5c0f7 f8c572", (17,12,32,12,17), (141,36,"angry"), "quills"),
    Head("Needle Ray", "142333 304960 85d2fc ff94ae", (12,18,34,18,12), (84,141,"narrow"), "fins"),
)

# The playable body and every visible object share this five-by-three envelope.
CELL = 30
HALF_WIDTH = 5 * CELL / 2
HEIGHT = 3 * CELL
EYE_Y = HEIGHT / 2
MOUTH_TOP = 25

SIZES = {1:(30,30), 8:(30,30), 3628:(30,30), 693:(30,30), 3638:(40,40),
         3828:(16,16), 503:(30,20), 3637:(50,50),
         **{orb:(32,32) if orb==1333 else (30,30) for orb in ORBS}}


def hsv(hex_color):
    h, s, v = colorsys.rgb_to_hsv(*(int(hex_color[i:i+2],16)/255 for i in (0,2,4)))
    hue = round(360*h)
    return f"{hue if hue<=180 else hue-360}a{s:.4f}a{v-1:.4f}a1a1"


class Drawing:
    def __init__(self, spec):
        self.spec = spec
        self.colors = [hsv(x) for x in (*spec.colors.split(), "080910")]
        self.base = []
        self.details = []
        self.left = self.bottom = math.inf
        self.right = self.top = -math.inf

    def put(self, oid, x, y, w, h, angle, color, z, *, detail=False, flip=False):
        sw, sh = SIZES[oid]
        obj = {1:str(oid), 2:f"{x:.4f}", 3:f"{y:.4f}", 6:f"{angle:.3f}",
               24:"9", 25:str(z), 128:f"{w/sw:.5f}", 129:f"{h/sh:.5f}"}
        if color is not None:
            obj.update({21:"1011",22:"1011",41:"1",42:"1",43:self.colors[color],44:self.colors[color]})
            if oid not in (1,8):
                obj.update({96:"1",64:"1",67:"1"})
        if flip:
            obj[4] = "1"
        (self.details if detail else self.base).append(obj)
        r = math.radians(angle)
        dx = (w*abs(math.cos(r))+h*abs(math.sin(r)))/2
        dy = (w*abs(math.sin(r))+h*abs(math.cos(r)))/2
        self.left, self.bottom = min(self.left,x-dx), min(self.bottom,y-dy)
        self.right, self.top = max(self.right,x+dx), max(self.top,y+dy)

    def box(self, x, y, w, h, color=0, z=8, *, detail=False):
        self.put(3638,x,y,w,h,0,color,z,detail=detail)

    def path(self, points, width=2, color=2, z=20, *, detail=False):
        for (x,y),(u,v) in zip(points,points[1:]):
            length = math.hypot(u-x,v-y)
            if length == 0:
                continue
            self.put(3638,(x+u)/2,(y+v)/2,length,width,
                     math.degrees(math.atan2(y-v,u-x)),color,z,detail=detail)

    def gem(self,x,y,w,h,color=3,z=20):
        for s in (-1,1):
            self.put(3628,x,y+s*h/4,w,h/2,0 if s>0 else 180,color,z)

    def facet(self, a, b, c, color, z=12):
        # Split the face on its longest edge. Both halves now fit GD's
        # right-triangle sprite without distortion or a sliver beyond the tip.
        a,b,c = max(((a,b,c),(b,c,a),(c,a,b)),key=lambda t: math.dist(t[0],t[1]))
        dx,dy = b[0]-a[0], b[1]-a[1]
        if dx*(c[1]-a[1])-dy*(c[0]-a[0]) < 0:
            a,b = b,a
            dx,dy = -dx,-dy
        length = math.hypot(dx,dy)
        u,v = dx/length,dy/length
        left = (c[0]-a[0])*u+(c[1]-a[1])*v
        height = (c[1]-a[1])*u-(c[0]-a[0])*v
        angle = -math.degrees(math.atan2(dy,dx))
        for point,width,mirror in ((a,left,False),(b,length-left,True)):
            if min(width,height) > .01:
                self.put(693,(point[0]+c[0])/2,(point[1]+c[1])/2,
                         width,height,angle,color,z,flip=mirror)

    def spike(self,x,base,w,h,down):
        s = -1 if down else 1
        turn = 180 if down else 0
        self.put(8,x,base+s*h/2,w,h,turn,0,2)
        self.put(3628,x,base+s*h/2,w,h,turn,2,10)
        self.put(3628,x,base+s*h*.445,w*.83,h*.89,turn,0,11)
        self.path([(x-w*.32,base+s*1.5),(x-w*.04,base+s*h*.71)],
                  1.2,3,12,detail=True)

    def eye(self,side):
        left,right,gaze=self.spec.eyes
        orb=left if side<0 else right
        x, y = side*CELL, EYE_Y
        w = 29
        self.put(3828,x,y,46,46,0,2,21,detail=True)
        self.box(x,y,w,w,2,22)
        self.box(x,y,w-2.8,w-2.8,4,23)
        diameter=w*(.78 if gaze=="open" else .91)
        self.put(orb,x,y,diameter,diameter,0,None,24)
        outer,inner=LIDS["open" if gaze=="wink" and side>0 else gaze]
        if inner == .5:
            return
        self.box(x,y+w*(.5+outer)/2,w,w*(.5-outer),0,25)
        if outer>inner:
            mid=y+w*(outer+inner)/2
            rise=w*(outer-inner)
            if side<0:
                self.put(693,x,mid,rise,w,-90,0,25)
            else:
                self.put(693,x,mid,w,rise,180,0,25)
        self.path([(x+side*w*.5,y+w*outer),(x-side*w*.5,y+w*inner)],1.4,2,26)

    def body(self):
        # The cheeks reach the bottom two corners. Between them the mouth is
        # open, with the points of every fang terminating inside the third row.
        self.box(0,(HEIGHT+MOUTH_TOP)/2,2*HALF_WIDTH,HEIGHT-MOUTH_TOP)
        for i,length in enumerate(self.spec.teeth):
            x = (i-2)*CELL
            spans = [(MOUTH_TOP, HEIGHT)]
            if i in (1,3):
                spans = [(MOUTH_TOP,EYE_Y-CELL/2),(EYE_Y+CELL/2,HEIGHT)]
            for bottom,top in spans:
                self.put(1,x,(bottom+top)/2,CELL,top-bottom,0,0,1)
            if length:
                depth = (MOUTH_TOP-1)*length/max(self.spec.teeth)
                width = 22 if i in (0,4) else 26 if length>=20 else 19
                # Offset the outer teeth at a tusked lip so the two tips
                # remain visibly separate from the raised ledge.
                tooth_x = x*.9 if self.spec.lower_tusks and i in (0,4) else x
                self.spike(tooth_x,MOUTH_TOP,width,depth,True)

        cheek = 6
        for side in (-1,1):
            x = side*(HALF_WIDTH-cheek/2)
            self.put(1,x,MOUTH_TOP/2,cheek,MOUTH_TOP,0,0,1)
            self.box(x,MOUTH_TOP/2,cheek,MOUTH_TOP)
            self.box(side*(HALF_WIDTH-.8),HEIGHT/2,1.6,HEIGHT,1,12)
            self.box(x,1,cheek,2,2,12)
            self.eye(side)
            if self.spec.lower_tusks:
                # Small tusks rise from the cheek ledges. The centre stays open.
                x = side*(HALF_WIDTH-8)
                self.put(1,x,2,16,4,0,0,1)
                self.box(x,2,16,4,1,9)
                self.spike(side*(HALF_WIDTH-11),4,8,8,False)

        self.box(0,HEIGHT-.8,2*HALF_WIDTH,1.6,1,12)
        self.box(0,MOUTH_TOP+.8,2*HALF_WIDTH-2*cheek,1.6,2,12)
        self.put(503,0,HEIGHT-5,2*HALF_WIDTH,10,180,1,9)
        self.put(503,0,MOUTH_TOP+4,2*HALF_WIDTH-2*cheek,8,0,1,9,detail=True)

    def inlay(self):
        # Keep the aspect ratio of each complete drawing, including rotated
        # sprites. Its upper edge sits just inside the rim on every head.
        crest = Drawing(self.spec)
        signature(crest)
        scale = min(1, (2*HALF_WIDTH-8)/(crest.right-crest.left),
                    49/(crest.top-crest.bottom))
        mid_x = (crest.left+crest.right)/2
        for obj in crest.base:
            record = obj.copy()
            record[2] = f"{(float(obj[2])-mid_x)*scale:.4f}"
            record[3] = f"{HEIGHT-4+(float(obj[3])-crest.top)*scale:.4f}"
            for key in (128,129):
                record[key] = f"{float(obj[key])*scale:.5f}"
            self.base.append(record)


def signature(d):
    """Draw the whole ornament in its design coordinates before fitting it to the face."""
    style=d.spec.crest
    def rod(points, width=6):
        d.path(points,width,1,13)
        d.path(points,max(1,width*.21),2,14)
    def mirrored(points,width=6):
        for side in (-1,1):
            rod([(side*x,y) for x,y in points],width)
    def lens(x,y,r):
        for scale,color,z in [(1,1,13),(.80,4,14),(.48,3,15)]:
            d.put(3637,x,y,r*2*scale,r*2*scale,0,color,z)
    def tip(x,y,w,h,angle=0,color=2):
        d.put(3628,x,y,w,h,angle,color,16)
    def pin(x,y):
        d.gem(x,y,7,8,3,17)
    if style=="chimneys":
        for x,top in [(-41,83),(-18,94),(18,87),(41,78)]:
            d.box(x,(top+57)/2,9,top-57,1,13)
            d.box(x,top,13,4,2,14)
        for x in (-9,0,9):
            d.box(x,54,5,16,4,13)
            d.box(x,52,2,10,3,14)
    elif style=="hooks":
        mirrored([(58,15),(79,23),(87,45),(80,56),(78,41)],7)
        for side in (-1,1):
            rod([(side*48,53),(side*58,75),(side*70,76)],3)
            pin(side*70,76)
    elif style=="wings":
        for side in (-1,1):
            rod([(side*11,65),(side*24,88),(side*35,94)],2)
            corners=[(side*49,54),(side*104,80),(side*86,43),(side*57,27),(side*49,54)]
            d.facet(corners[0],corners[1],corners[3],1)
            d.facet(corners[1],corners[2],corners[3],0)
            d.path(corners,8,1,13)
            d.path(corners,1.8,2,14)
            d.path([corners[1],(side*63,46),corners[3]],2,3,15)
        d.gem(0,57,12,23,3)
    elif style=="bells":
        mirrored([(12,57),(24,86),(59,86),(69,72)],4)
        for x in (-53,53):
            rod([(x,84),(x,72)],3)
            tip(x,65,18,16,0,1)
            d.box(x,57,20,3,2,16)
            pin(x,53)
        rod([(-8,65),(0,76),(8,65)],3)
    elif style=="crown":
        rod([(-57,57),(-63,87),(-36,73),(-22,98),(-10,73)],7)
        rod([(5,70),(23,91),(35,77),(62,99),(54,63)],7)
        d.path([(-7,74),(3,61),(-3,55),(7,46)],2.4,3,16)
        for x,y in [(-63,87),(-22,98),(62,99)]:
            pin(x,y)
    elif style=="gears":
        for side in (-1,1):
            x=side*66
            for j in range(8):
                a=math.tau*j/8
                d.put(3638,x+15*math.cos(a),47+15*math.sin(a),9,7,
                      -math.degrees(a),1,13)
            lens(x,47,15)
        rod([(-11,65),(0,73),(11,65)],3)
    elif style=="lure":
        rod([(-56,54),(-66,79),(-52,98),(-24,100),(-13,90),(-13,81)],5)
        lens(-13,77,6)
        for x,y in [(20,70),(36,76),(52,72)]:
            tip(x,y,11,23,27,1)
        d.path([(52,54),(65,42),(57,35)],2.5,3,16)
    elif style=="anvil":
        d.box(0,72,81,13,1,13)
        rod([(-70,86),(-49,71),(43,71),(71,84)],11)
        rod([(-71,86),(-42,82),(40,82),(73,88)],3)
        mirrored([(71,47),(56,47),(49,53)],4)
        d.gem(0,55,16,10,3)
    elif style=="antlers":
        mirrored([(45,56),(59,74),(56,88),(69,103)],6)
        mirrored([(59,74),(77,82),(84,93)],4)
        mirrored([(56,88),(43,95),(42,103)],3)
        for i in (-1,1):
            d.gem(i*62,47,8,14,3)
    elif style=="ribs":
        for x,h in [(-36,78),(-18,84),(0,89),(18,84),(36,78)]:
            rod([(x*.71,59),(x,h)],4)
            d.gem(x,h,6,9,3)
        for y in (25,37,49):
            mirrored([(72,y+4),(61,y-3),(51,y-4)],3)
    elif style=="ears":
        for side in (-1,1):
            points=[(side*31,59),(side*61,94),(side*69,56),(side*31,59)]
            d.facet(*points[:3],1)
            d.path(points,6,1,13)
            d.path(points,1.7,2,14)
            d.path([points[0],(side*56,78),points[2]],2,3,16)
        d.gem(0,51,15,20,3)
    elif style=="coils":
        for side in (-1,1):
            x=side*48
            rod([(x,58),(x,88)],5)
            for j in range(4):
                bar=9-j
                rod([(x-bar,62+j*6),(x+bar,65+j*6)],2.8)
            lens(x,91,5)
        rod([(-10,58),(-4,64),(2,58),(9,64)],2.4)
    elif style=="spires":
        for x,h in [(-59,91),(-29,76),(0,107),(29,76),(59,91)]:
            d.box(x,66,8,16,1,14)
            tip(x,(h+67)/2,13,h-67)
        mirrored([(5,52),(14,64),(32,72),(48,65)],3)
        lens(0,58,8)
    elif style=="horns":
        mirrored([(44,59),(63,82),(82,81),(88,64),(80,54),(68,59),(69,68)],8)
        for side in (-1,1):
            for x,y in [(61,78),(75,81),(86,68)]:
                d.path([(side*(x-2),y-3),(side*(x+2),y+3)],2,3,16)
        tip(0,56,16,24,180,1)
    elif style=="legs":
        for x,y,rise in [(55,53,19),(62,41,10),(66,29,3)]:
            mirrored([(x,y),(x+20,y+rise),(x+32,y-15),(x+30,y-25)],4)
        d.gem(0,53,12,20,3)
    elif style=="compass":
        lens(0,75,14)
        for j in range(8):
            a=math.tau*j/8
            reach=24 if j%2==0 else 16
            d.path([(9*math.cos(a),75+9*math.sin(a)),
                    (reach*math.cos(a),75+reach*math.sin(a))],2,3,16)
        mirrored([(54,39),(66,51),(71,49)],3)
    elif style=="pistons":
        for side in (-1,1):
            x=side*61
            d.box(x,72,14,29,1,13)
            d.box(x,83,21,5,2,14)
            d.box(x,66,20,5,2,14)
            d.box(x,45,5,27,3,14)
        d.path([(-16,59),(0,48),(16,59)],3,1,16)
    elif style=="sun":
        lens(0,68,14)
        for deg in range(15,171,20):
            a=math.radians(deg)
            rod([(18*math.cos(a),68+18*math.sin(a)),(31*math.cos(a),68+31*math.sin(a))],3.2)
        d.path([(-65,48),(-52,39),(-56,31)],2.7,3,16)
    elif style=="thorns":
        vine=[(-78,27),(-65,52),(-46,62),(-18,72),(4,63),(27,74),(52,82),(69,72),(82,52)]
        rod(vine,4)
        for i,(x,y) in enumerate(vine[1:-1]):
            tip(x+3,y+7,8,16,30 if i%2 else -27,3)
        mirrored([(59,26),(68,34),(73,32)],2)
    elif style=="rails":
        for y in (57,69):
            rod([(-80,y+9),(-34,y+9),(8,y-6),(68,y-6)],3)
        for x in (-68,-53,-38):
            d.box(x,72,3,18,3,16)
        for x in (27,42,57):
            d.box(x,57,3,18,1,16)
    elif style=="scarab":
        for side in (-1,1):
            shell=[(side*9,62),(side*34,83),(side*59,78),(side*80,55),(side*67,23)]
            d.facet(shell[0],shell[1],shell[3],1)
            d.facet(shell[1],shell[2],shell[3],0)
            rod(shell,9)
            d.path([shell[0],(side*41,67),shell[3]],2.2,3,16)
            d.path([shell[2],(side*58,62),shell[4]],2.2,2,16)
            rod([(side*6,67),(side*8,83),(side*17,92)],3)
        d.gem(0,55,13,21,3)
    elif style=="drums":
        for side in (-1,1):
            x=side*67
            d.box(x,53,21,35,1,13)
            for i in (-1,1):
                d.box(x,53+i*17,26,4,2,14)
            d.path([(x-9,68),(x,38),(x+9,68)],2,3,15)
        rod([(-23,65),(6,77)],3)
        rod([(23,65),(-6,77)],3)
    elif style=="diver":
        rod([(-65,48),(-57,71),(-30,85),(27,85),(54,70),(64,50)],6)
        for side in (-1,1):
            lens(side*69,43,10)
        rod([(56,66),(75,81),(82,79),(82,59)],3)
        for x in (-7,0,7):
            d.box(x,51,3,13,3,16)
    elif style=="candles":
        for x,y,h in [(-55,58,22),(-33,71,13),(-6,62,30),(24,64,15),(53,53,18)]:
            d.box(x,y+h/2,8,h,1,13)
            d.box(x+2,y+h-3,3,7,2,14)
            d.gem(x,y+h+6,7,15,3,16)
        rod([(-68,44),(-62,38),(-60,25)],3)
    elif style=="quills":
        for i in range(-3,4):
            start=i*14
            x=i*21
            h=98-abs(i)*5
            rod([(start,57),(x,h)],5)
            d.gem(x,h,6,11,3,17)
        rod([(-46,63),(0,73),(46,63)],3)
    elif style=="fins":
        for side in (-1,1):
            fan=[(side*45,53),(side*108,62),(side*78,35),(side*56,23)]
            d.facet(*fan[:3],1)
            d.facet(fan[0],fan[2],fan[3],0)
            rod(fan,5)
            d.path([fan[0],(side*72,45),fan[1]],2,3,16)
            d.path([fan[0],(side*71,38),fan[2]],1.7,2,16)
        d.gem(0,58,10,24,3)
    else:
        raise ValueError(f"Missing crest for {d.spec.name}")


# Keep the etched material below the eye line; the crest stays legible at
# editor zoom. Each family uses a different cut and a different secondary mark.
ENGRAVINGS = (
    ("chimneys pistons diver rails", (
        ((-8,4),(3,4),(8,0)), ((-8,0),(1,0)), ((-8,-4),(-3,-4)))),
    ("hooks lure horns fins", (
        ((-9,-2),(-4,2),(3,4),(9,3)), ((-5,-5),(0,-2),(6,-1)))),
    ("wings ears scarab compass", (
        ((-8,1),(-2,5),(5,1),(-2,-4),(-8,1)), ((-2,5),(-1,0),(5,1)))),
    ("bells crown spires quills", (
        ((-8,-2),(-1,5),(6,-2)), ((-3,-3),(-1,0),(1,-3)), ((7,1),(9,3)))),
    ("anvil gears coils drums", (
        ((-9,3),(-4,-3),(5,-3)), ((-4,4),(0,0),(8,0)))),
    ("antlers ribs legs thorns", (
        ((-9,-4),(-2,2),(1,0),(8,6)), ((-2,2),(-3,6)), ((2,1),(7,1)))),
    ("sun candles", (
        ((-8,-2),(-3,3),(1,4)), ((-3,-4),(2,1),(6,2)), ((3,-4),(8,0)))),
)


def etch(d):
    paths = next(paths for crests,paths in ENGRAVINGS if d.spec.crest in crests.split())
    for side in (-1,1):
        y = MOUTH_TOP+9
        x = side*56
        d.put(3828,x,y,35,16,0,1,14,detail=True)
        for i,path in enumerate(paths):
            d.path([(x+side*u,y+v) for u,v in path],1.15 if i==0 else .87,
                   2 if i==0 else 1,17,detail=True)
        # A short edge glow touches the top outer corner of each eye recess.
        d.put(3828,side*43,EYE_Y+11,19,22,0,1,21,detail=True)


def originals():
    for spec in HEADS:
        drawing = Drawing(spec)
        drawing.body()
        drawing.inlay()
        etch(drawing)
        yield spec.name, drawing
