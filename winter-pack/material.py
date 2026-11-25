"""Draw Material Winter from native frame sizes. Build a standalone Texture Loader ZIP."""
import argparse
from functools import lru_cache
import math
from pathlib import Path

from PIL import Image, ImageDraw

import build
import interface as ui
import player

INK = "#102137"
NIGHT = "#172a41"
SURFACE = "#294159"
FROST = "#c6e8ff"
WHITE = "#eef6ff"
LILAC = "#d9d2ff"
MINT = "#a5eddd"
CORAL = "#ffc4bb"
TILES = [(FROST, "#26425e"), (LILAC, "#413e62"), (MINT, "#214a4c")]
HOME = {"play": "play", "cube": "square", "tools": "hammer", "gear": "settings",
        "cup": "trophy", "stats": "chart-no-axes-column-increasing"}

RUSSO = ui.ROOT.parent / 'winter-type' / 'resources' / 'RussoOne.ttf'
LABELS = {
    'GEOMETRY DASH': 'GEOMETRY DASH', 'LEVEL COMPLETE!': 'Ты прошёл!',
    'PRACTICE COMPLETE!': 'Практика пройдена!', 'NEW BEST!': 'Новый рекорд!',
    'CREATE': 'Создать', 'SAVED': 'Сохранённые', 'THE MAP': 'Карта', 'PATHS': 'Пути',
    'SCORES': 'Рейтинг', 'GAUNTLETS': 'Испытания', 'FEATURED': 'Избранные', 'LISTS': 'Списки',
    'SEARCH': 'Поиск', 'MAP PACKS': 'Наборы', 'DAILY': 'Уровень дня', 'WEEKLY': 'Демон недели',
    'EVENT': 'Событие', 'QUESTS': 'Задания', 'VERSUS': 'Дуэли', 'BONUS': 'Бонус',
    'BUILD': 'Создать', 'EDIT': 'Правка', 'DELETE': 'Удалить', 'VIEW': 'Вид',
}


def canvas(size):
    return Image.new("RGBA", size)


def rounded(im, inset, radius, color, outline=None, line=1):
    w, h = im.size
    ImageDraw.Draw(im).rounded_rectangle((inset, inset, w-1-inset, h-1-inset),
        radius=radius, fill=color, outline=outline, width=max(1, round(line)))


def rosette(im, x, y, radius, petals, color):
    points = []
    for i in range(240):
        angle = math.tau*i/240
        r = radius*(.94+.06*math.cos(petals*angle))
        points.append((x+r*math.cos(angle), y+r*math.sin(angle)))
    ImageDraw.Draw(im).polygon(points, fill=color)


def flake(im, x, y, radius, ink):
    d = ImageDraw.Draw(im)
    for i in range(6):
        angle = i*math.pi/3-math.pi/2
        dx, dy = math.cos(angle), math.sin(angle)
        def point(along, side=0):
            return (x + radius*(dx*along-dy*side), y + radius*(dy*along+dx*side))
        stroke = max(1, round(radius*.12))
        d.line((x, y, *point(1)), fill=ink, width=stroke)
        d.line((point(.79, -.20), point(.56), point(.79, .20)), fill=ink, width=stroke)


def mark(im, key, x, y, width, height, ink=WHITE, text=False):
    w, h = max(1, round(width)), max(1, round(height))
    if not text and key.startswith('triangle-'):
        ui.symbol(im, key, x, y, w, h, ink)
        return
    name, _, mode = key.partition(':')
    mask = ui.mark(key if text else chr(ui.CODES[name]), not text, w, h, RUSSO)
    im.paste(ink, (round(x-mask.width/2), round(y-mask.height/2)), mask)
    if mode == 'off':
        ImageDraw.Draw(im).line((x-w*.5, y+h*.5, x+w*.5, y-h*.5),
                                fill=ink, width=max(1, round(w*.09)))


def render(frame):
    w, h = frame.uhd
    u = min(w, h)
    im = canvas((w, h))
    d = ImageDraw.Draw(im)
    style, key = frame.style, frame.symbol
    if style == "arrows":
        return ui.arrows(im.size, key, frame.caption)
    if style == "original":
        glyph = HOME[key]
        if key == "play":
            rosette(im, w/2, h/2, u*.495, 8, FROST)
            d.ellipse((.17*w, .17*h, .83*w, .83*h), fill="#b2dafe")
            d.polygon([(.415*w,.318*h),(.415*w,.682*h),(.68*w,.50*h)], fill=INK)
        else:
            ink = LILAC if key in ('cube', 'cup') else MINT
            rounded(im, 1, u*(.32 if key in ('cube', 'tools') else .5), ink)
            if key == 'cube':
                d.rounded_rectangle((.26*w,.26*h,.74*w,.74*h), radius=u*.10, outline=INK, width=round(u*.043))
                for x in (.40,.59):
                    d.ellipse(((x-.032)*w,.40*h,(x+.032)*w,.47*h), fill=INK)
                d.line((.40*w,.59*h,.60*w,.59*h), fill=INK, width=round(u*.04))
            else:
                mark(im, glyph, w/2, h/2, u*.49, u*.47, INK)
        return im
    if style in ("title", "banner"):
        rounded(im, 0, h*.49, NIGHT, "#68819a", h*.017)
        rosette(im, h*.50, h*.5, h*.34, 6, FROST)
        flake(im, h*.50, h*.5, h*.205, INK)
        mark(im, LABELS[frame.caption], w*.5+h*.24, h*.49, w-1.65*h, h*.62,
             LILAC if 'practice' in frame.name else WHITE, text=True)
        return im
    if style == 'tile':
        # Keep each action's assigned colour stable across all three texture qualities.
        accent, body = TILES[sum(key.encode()) % len(TILES)]
        rounded(im, 0, u*.22, body)
        rosette(im, w*.5, h*.392, u*.278, 6 if len(key)%2 else 8, accent)
        mark(im, key, w*.5, h*.392, w*.28, h*.27, INK)
        mark(im, LABELS[frame.caption], w*.5, h*.806, w*.81, h*.128, WHITE, text=True)
        return im
    if style in ("bare", "tool-tab"):
        if style == "bare":
            tints = {"GJ_arrow_02_001.png": MINT, "GJ_arrow_03_001.png": LILAC}
            mark(im, key, w/2, h/2, w*.87, h*.87, tints.get(frame.name, FROST))
        else:
            mark(im, key, w/2, h*.31, w*.59, h*.49)
            mark(im, LABELS[frame.caption], w/2, h*.79, w*.93, h*.30, WHITE, text=True)
        return im
    if style == "coin":
        body = {"user": FROST, "secret": "#ffe1aa", "gray": "#82909c"}[key]
        d.ellipse((0,0,w-1,h-1), fill=NIGHT)
        d.ellipse((.045*w,.045*h,.955*w,.955*h), fill=body)
        if key == "user":
            mark(im, "C", w/2, h/2, u*.55, u*.55, INK, text=True)
        else:
            mark(im, "star", w/2, h/2, u*.60, u*.60, INK)
        return im
    if style in ('tab-on','tab-off','check-on','check-off'):
        selected = style.endswith('-on')
        rounded(im, 1, u*(.22 if style.startswith('check') else .44),
                (FROST if style == 'check-on' else '#395b79') if selected else NIGHT,
                FROST if selected else '#8797aa', u*.036)
        if style == 'check-on':
            mark(im, 'check', w*.5, h*.5, w*.67, h*.64, INK)
        return im
    if style == 'touch':
        rounded(im, 1, u*.34, (24, 44, 63, 153), (200,226,246,188), u*.026)
        mark(im, key, w/2, h/2, u*.49, u*.49)
        return im
    if style == 'checkpoint':
        key = 'diamond'
    ink, body = {
        'alert': (CORAL, '#54343e'), 'active': (INK, MINT), 'inactive': ('#a0b0c1', NIGHT),
        'checkpoint': (INK, MINT), 'button': (FROST, SURFACE)
    }[style]
    rounded(im, 1, u*.31, body, '#658099' if style == 'button' else None, u*.022)
    mark(im, key, w/2, h/2, u*.56, u*.54, ink)
    return im


def nine_slice(size, body, is_panel):
    # Keep all corners and edge strokes inside the unscaled slice margins.
    im = canvas((size*4, size*4))
    rounded(im, 0, 42 if is_panel else 48, body, '#657e96' if is_panel else '#7b92ab', 4)
    return im


def control(name, w, h):
    im = canvas((w*4,h*4))
    width, height = im.size
    if name == 'loadingCircle':
        for i in range(8):
            a = math.tau*i/8
            x, y = width*(.5+.36*math.cos(a)), height*(.5+.36*math.sin(a))
            r = width*(.035+.042*i/7)
            ImageDraw.Draw(im).ellipse((x-r,y-r,x+r,y+r),fill=build.mix((75,103,132),(205,238,255),i/7))
    elif name.startswith('sliderthumb'):
        # Pause and settings sliders retain a large touch target around the visible handle.
        ImageDraw.Draw(im).rounded_rectangle((width*.31, 2, width*.69, height-3),
            radius=width*.16, fill=LILAC if name.endswith('sel') else FROST, outline=INK, width=4)
    else:
        fill = {'sliderBar': MINT, 'slidergroove': SURFACE, 'GJ_progressBar_001': '#e7f5ff'}[name]
        rounded(im, 0, height//2, fill)
    return im


@lru_cache(maxsize=32)
def player_art(kind, layer):
    if layer in ('extra','glow','dome'):
        return player.art(kind, layer)
    im = canvas((384,384))
    d = ImageDraw.Draw(im)
    def silhouette(scale, fill):
        points=[(192+(x-.5)*378*scale,192+(y-.5)*378*scale) for x,y in player.outline(kind)]
        d.polygon(points,fill=fill)
    if layer == 'primary':
        silhouette(1, INK)
        silhouette(.90, '#dcecf6')
        return im
    if kind == 'cube':
        d.rounded_rectangle((18,58,366,325), radius=77, fill='#ccdfec', outline=INK, width=16)
        for x in (95,243):
            d.rounded_rectangle((x,124,x+46,226),radius=23,fill=INK)
    elif kind in ('ball','swing'):
        rosette(im,192,192,174,6,'#c4dfed')
        flake(im,192,192,115,INK)
    elif kind == 'dart':
        d.polygon([(22,25),(369,192),(22,359),(131,192)], fill='#c7e4f3')
        d.line([(82,93),(260,192),(82,291)], fill=INK, width=17)
    else:
        d.rounded_rectangle((22,112,362,258),radius=73,fill='#c7e4f3',outline=INK,width=16)
        for x in (99,170,241):
            d.ellipse((x,158,x+47,207),fill=INK)
    return im


def preview(drawn, path):
    im = Image.new('RGBA', (960,564), NIGHT)
    def place(name, x, y, w, h):
        art = drawn[name+'_001.png'].copy()
        art.thumbnail((w,h),ui.SMOOTH)
        im.alpha_composite(art,(round(x-art.width/2), round(y-art.height/2)))
    place('GJ_logo',480,57,632,78)
    for i,(key,size) in enumerate([('garageBtn',95),('playBtn',133),('creatorBtn',95)]):
        place('GJ_'+key,322+158*i,189,size,size)
    for i,key in enumerate(['create','saved','daily','gauntlets','featured','search']):
        place('GJ_'+key+'Btn',145+134*i,334,106,106)
    for i,key in enumerate(['GJ_undoBtn','GJ_zoomInBtn','PBtn_Jump','GJ_checkpointBtn','GJ_pauseBtn','GJ_replayBtn']):
        place(key,260+i*88,444,61,52)
    place('GJ_levelComplete',480,519,373,54)
    im.convert('RGB').save(path)


def build_pack(output, preview_path=None):
    specs = ui.frames()
    drawn = {frame.name: render(frame) for frame in specs}
    entries = {'pack.json': (ui.ROOT/'material.json').read_bytes()}
    for notice in ui.FONTS.glob('*.txt'):
        entries['licenses/'+notice.name] = notice.read_bytes()
    notice = RUSSO.with_name('RussoOne-OFL.txt')
    entries['licenses/'+notice.name] = notice.read_bytes()
    cover = canvas((256,256))
    rounded(cover,0,54,NIGHT)
    rosette(cover,128,128,101,8,FROST)
    flake(cover,128,128,66,INK)
    entries['pack.png'] = build.png(cover)
    surfaces = {'GJ_squareB_01': nine_slice(86, NIGHT, True)}
    for i,body in enumerate([NIGHT,'#23364a','#24394b','#35364b','#25394c','#203e48','#304256'],1):
        surfaces[f'GJ_square0{i}'] = nine_slice(80,body,True)
    for i,body in enumerate(['#305570','#35465d','#523746','#43425f','#275753','#424952'],1):
        surfaces[f'GJ_button_0{i}'] = nine_slice(40,body,False)
    for name,(w,h) in {**ui.SLIDERS, 'GJ_progressBar_001':(340,20)}.items():
        surfaces[name] = control(name,w,h)
    for scale,tag in [(1,''),(2,'-hd'),(4,'-uhd')]:
        for name,im in surfaces.items():
            size = (im.width*scale//4, im.height*scale//4)
            entries[name+tag+'.png'] = build.png(im.resize(size,ui.SMOOTH))
        grad = Image.new('RGB',(30*scale,320*scale))
        pen = ImageDraw.Draw(grad)
        for y in range(grad.height):
            pen.line((0,y,grad.width-1,y),fill=build.mix((105,148,177),(29,45,69),y/(grad.height-1)))
        entries['GJ_gradientBG'+tag+'.png'] = build.png(grad)
        build.add_sheets(entries,specs,drawn,scale,tag,'MaterialWinterUI')
    build.add_player(entries,player.atlases(player_art))
    build.write_archive(entries,output)
    if preview_path:
        preview(drawn,preview_path)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    parser.add_argument('--preview',type=Path)
    args = parser.parse_args()
    build_pack(args.output,args.preview)
