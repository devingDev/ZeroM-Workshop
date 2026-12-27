"""Pictures of the Moon, Mars and the dreams, drawn here from scratch. Writes BeyondMod/src/beyond_art.h.
   python tools/beyond_art.py [sheet.png]"""
import random, sys
from pathlib import Path
from PIL import Image, ImageDraw

def rgb(h, a=255): return (h >> 16 & 255, h >> 8 & 255, h & 255, a)
def noise(seed, tones, weights=None):
    r = random.Random(seed); im = Image.new('RGBA', (16, 16)); p = im.load()
    for y in range(16):
        for x in range(16): p[x, y] = rgb(r.choices(tones, weights)[0])
    return im
def blobs(im, seed, tones, count, size=(2, 3)):        # lumps with a lit upper left and a dark lower right, wrapping round
    r = random.Random(seed); p = im.load()
    for _ in range(count):
        x, y, w, h = r.randrange(16), r.randrange(16), r.randint(*size), r.randint(*size)
        for j in range(h):
            for i in range(w):
                if w > 2 and h > 2 and (i, j) in ((0, 0), (w-1, 0), (0, h-1), (w-1, h-1)) and r.random() < .7: continue
                t = tones[0] if i + j < 1 else tones[2] if i == w-1 or j == h-1 else tones[1]
                p[(x+i) % 16, (y+j) % 16] = rgb(t)
    return im
def grid(text, colours):
    im = Image.new('RGBA', (16, 16)); p = im.load()
    for y, line in enumerate(text.split()):
        for x, c in enumerate(line):
            if c != '.': p[x, y] = rgb(colours[c])
    return im

def moon_dust():
    im = noise(1, [0xB9BCC4, 0xAEB1BA, 0xA3A6B0, 0xC6C9D0], [5, 5, 2, 2]); p = im.load()
    for cx, cy, r in ((4, 5, 2), (11, 11, 3), (12, 3, 1)):
        for y in range(16):
            for x in range(16):
                d = (x-cx)**2 + (y-cy)**2
                if d <= r*r: p[x, y] = rgb(0x8E919D if y <= cy else 0x9A9DA8)
                elif d <= (r+1)**2 and y > cy: p[x, y] = rgb(0xD6D9DF)
    return im
def moon_rock(): return blobs(noise(2, [0x7C7F8B, 0x757884, 0x6D707C]), 3, [0x9497A3, 0x868995, 0x5C5F6B], 7, (3, 5))
def mars_sand():
    im = noise(4, [0xC8683A, 0xBF6035, 0xB65730, 0xD27544], [5, 5, 2, 2]); p = im.load()
    for y in (3, 8, 13):
        for x in range(16): p[x, (y + (1 if x % 8 > 3 else 0)) % 16] = rgb(0xDD8450 if x % 3 else 0xD27544)
    return im
def mars_rock():
    im = Image.new('RGBA', (16, 16)); p = im.load(); r = random.Random(5)
    for y in range(16):
        base = [0x8F4128, 0x8F4128, 0x9C4A2D, 0xA85535, 0x7F3823][y // 3 % 5]
        for x in range(16):
            k = r.choice([-7, 0, 0, 6]); p[x, y] = tuple(max(0, min(255, c + k)) for c in rgb(base)[:3]) + (255,)
    return blobs(im, 6, [0xB5613E, 0x9C4A2D, 0x6D2E1D], 3, (2, 4))
def ore(stone, seed, tones, count=6): return blobs(stone, seed, tones, count, (2, 3))
def cheese():
    im = noise(8, [0xF3C94B, 0xF0C243, 0xEDBC3C]); d = ImageDraw.Draw(im)
    for x, y, r in ((3, 3, 2), (11, 5, 3), (5, 11, 2), (13, 13, 1), (1, 8, 0)):
        d.ellipse((x-r, y-r, x+r, y+r), fill=rgb(0xC08A22)); d.arc((x-r, y-r, x+r, y+r), 20, 160, fill=rgb(0xFFE58A))
    return im
def pink_top(): return blobs(noise(9, [0xF7A8CF, 0xF29CC6, 0xEE90BD, 0xFCBBDB]), 10, [0xFFD3E8, 0xF9B2D4, 0xE581B2], 6, (1, 2))
def lilac(): return blobs(noise(11, [0xA58AC4, 0x9C80BC, 0x9376B4]), 12, [0xBCA3D8, 0xA98ECA, 0x7F63A0], 5, (2, 3))
def pink_side():
    im = lilac(); top = pink_top(); p = im.load(); t = top.load(); r = random.Random(13)
    for x in range(16):
        for y in range(3 + r.randrange(3)): p[x, y] = t[x, y]
    return im
def checker():
    im = Image.new('RGBA', (16, 16)); p = im.load(); r = random.Random(14)
    for y in range(16):
        for x in range(16):
            white = (x // 8 + y // 8) % 2 == 0; k = r.randrange(5); edge = x % 8 == 0 or y % 8 == 0
            v = (238 if white else 38) - k + (10 if edge and white else 14 if edge else 0); p[x, y] = (min(v, 255), min(v, 255), min(v + 4, 255), 255)
    return im
def pool():
    im = Image.new('RGBA', (16, 16)); p = im.load(); r = random.Random(15)
    for y in range(16):
        for x in range(16):
            if x % 4 == 3 or y % 4 == 3: p[x, y] = rgb(0xB9D3D8); continue
            tone = random.Random(x // 4 * 7 + y // 4 * 31).choice([0xEAF6F6, 0xE2F1F2, 0xF2FAFA]); p[x, y] = rgb(tone if (x % 4 or y % 4) else 0xFFFFFF)
    return im
def wallpaper():
    im = Image.new('RGBA', (16, 16)); p = im.load(); r = random.Random(16)
    for y in range(16):
        for x in range(16): p[x, y] = rgb([0xD8C36A, 0xD8C36A, 0xD2BC62, 0xC9B257][x % 4] if r.random() > .04 else 0xBFA74C)
    for cx, cy in ((3, 4), (11, 12)):
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1), (0, 2)): p[cx+dx, cy+dy] = rgb(0xAE9540)
    return im
def carpet(): return blobs(noise(17, [0x9C8A4E, 0x948248, 0xA39156, 0x8A7840]), 18, [0x8A7840, 0x7E6C38, 0x8A7840], 5, (1, 3))
def cloud(): return blobs(noise(19, [0xFDFBFF, 0xF8F4FD, 0xF3EDFA]), 20, [0xFFFFFF, 0xFBF7FF, 0xE6DCF3], 4, (3, 5))
def eye():
    im = noise(21, [0xF4EEF0, 0xEFE7EA, 0xF8F4F5]); d = ImageDraw.Draw(im)
    d.polygon([(0, 8), (4, 4), (11, 4), (15, 8), (11, 12), (4, 12)], fill=rgb(0xFFFFFF), outline=rgb(0x3A2B3D))
    d.ellipse((4, 4, 11, 12), fill=rgb(0x6FB6D9), outline=rgb(0x2F6E93)); d.ellipse((6, 6, 9, 10), fill=rgb(0x14101A)); im.putpixel((6, 6), rgb(0xFFFFFF)); im.putpixel((7, 6), rgb(0xFFFFFF))
    for x, y in ((3, 2), (7, 1), (8, 1), (12, 2)): im.putpixel((x, y), rgb(0x3A2B3D)); im.putpixel((x, y+1), rgb(0x3A2B3D))
    return im
def door(high):
    im = Image.new('RGBA', (16, 16), rgb(0xB3202C)); d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 0, 15), fill=rgb(0x7C101B)); d.rectangle((15, 0, 15, 15), fill=rgb(0x7C101B)); d.rectangle((1, 0, 1, 15), fill=rgb(0xD23A44))
    d.line((0, 0, 15, 0) if high else (0, 15, 15, 15), fill=rgb(0x7C101B))
    for x in (3, 9):
        for y in ((3, 10) if high else (2, 9)):
            d.rectangle((x, y, x+3, y+4), fill=rgb(0x98161F), outline=rgb(0x7C101B)); d.line((x+1, y+4, x+3, y+4), fill=rgb(0xDE5660))
    if high: d.rectangle((13, 14, 13, 15), fill=rgb(0xF5CF52))
    else: d.rectangle((13, 0, 13, 0), fill=rgb(0xC99A2A))
    return im
def rocket(kind):
    im = Image.new('RGBA', (16, 16), rgb(0xE9ECF0)); d = ImageDraw.Draw(im); p = im.load()
    for y in range(16):
        for x, t in ((0, 0xC2C7D0), (1, 0xF8FAFC), (13, 0xD5D9E0), (14, 0xC2C7D0), (15, 0xA9AFBA)): p[x, y] = rgb(t)
    if kind == 'foot':
        d.rectangle((0, 0, 15, 2), fill=rgb(0xC9343C)); d.line((0, 3, 15, 3), fill=rgb(0x8C1E28)); d.rectangle((0, 12, 15, 15), fill=rgb(0x5B606C)); d.line((0, 12, 15, 12), fill=rgb(0x7B818E))
        for x in (3, 8, 12): d.line((x, 5, x, 10), fill=rgb(0xC2C7D0))
    if kind == 'body':
        d.ellipse((4, 3, 11, 10), fill=rgb(0x3C4250)); d.ellipse((5, 4, 10, 9), fill=rgb(0x5EC1E8)); d.line((6, 5, 7, 5), fill=rgb(0xE4F8FF)); im.putpixel((6, 6), rgb(0xE4F8FF))
        for x in (2, 13):
            for y in (2, 8, 14): im.putpixel((x, y), rgb(0x8A909C))
    if kind == 'tip':
        for y in range(16):
            for x in range(16):
                k = rgb([0xE8525A, 0xD13C45, 0xC9343C, 0xA62530][min(3, x // 4)]); p[x, y] = k
        d.line((0, 15, 15, 15), fill=rgb(0x8C1E28))
    return im
def gift(top):
    im = noise(23, [0xF9E6FF, 0xF3DBFC]); d = ImageDraw.Draw(im); d.rectangle((0, 0, 15, 15), outline=rgb(0xC79BE0))
    d.rectangle((6, 0, 9, 15), fill=rgb(0xF27DB5)); d.line((6, 0, 6, 15), fill=rgb(0xFFB3D6))
    if top: d.rectangle((0, 6, 15, 9), fill=rgb(0xF27DB5)); d.rectangle((5, 5, 10, 10), fill=rgb(0xFF9CCB), outline=rgb(0xC94F8A))
    return im
def rocket_item():
    return grid('''.......oo....... ......orro...... .....orrrro..... .....orrrro..... ....owwwwsso.... ....owwwwsso.... ....owkkkkso.... ....owkbbkso.... ....owkbbkso.... ....owkkkkso.... ....owwwwsso.... ...oowwwwssoo... ..orowwwwssoro.. ..orogggggooro.. ..oo.oyyyyo.oo.. ......yfy.......''', dict(o=0x4A1820, r=0xD13C45, w=0xF1F4F7, s=0xB9C0CB, k=0x3C4250, b=0x5EC1E8, g=0x5B606C, y=0xFFC53A, f=0xF2622E))
ITEMS = {
 'cheese_slice': ('''................ ................ ................ ...........ooo.. ........oooyyyo. .....oooyyyyyyo. ..oooyyyyyyyhyo. .oyyyyyhhyyyyyo. .oyyyyyhhyyyyyo. .oooooooooooooo. .oddddddddddddo. .oddhhdddddhddo. .oddddddddddddo. .oooooooooooooo. ................ ................''', dict(o=0x9C6B14, y=0xF7D45C, h=0xD39C2C, d=0xE8B73A)),
 'titanium': ('''................ ................ ................ ................ .....ooooooooo.. ....owwwwwwwao.. ...owwwwwwwaco.. ..owwwwwwwacco.. .obbbbbbbbccco.. .oaaaaaaabcco... .oaaaaaaabco.... .occccccccoo.... ..ooooooooo..... ................ ................ ................''', dict(o=0x3B4A5C, w=0xEAF4FA, b=0xFFFFFF, a=0xB3C6D4, c=0x7F95A8)),
 'ember': ('''................ .......oo....... ......oyyo...... .....oywwyo..... .....oywryo..... ....oywwrryo.... ....oywrrryo.... ...oywwrrrdo.... ...oywrrrrdo.... ...oyrrrrddo.... ....orrrrddo.... ....orrrddo..... .....orrddo..... ......oodo...... ........o....... ................''', dict(o=0x5E1410, y=0xFFD35A, w=0xFFF3C4, r=0xF2622E, d=0xB5301D)),
 'umbrella': ('''.......o........ .....ooooo...... ...oopwpwpoo.... ..opwwpwpwwpo... .opwwpwwwpwwpo.. .opwwpwwwpwwpo.. opwwwpwwwpwwwpo. ooooooohooooooo. .......h........ .......h........ .......h........ .......h........ .......h..h..... .......h..h..... ........hh...... ................''', dict(o=0x8E3A6B, p=0xF27DB5, w=0xFFE3F1, h=0x6B4A8A)),
 'paper_eye': ('''................ ................ ..kkkkkkkkkkkk.. .kccccccccccck.. .kcccoooooocck.. .kccowwwwwwock.. .kcowwbbbbwwok.. .kcowbbkkbbwok.. .kcowbbkkbbwok.. .kcowwbbbbwwok.. .kccowwwwwwock.. .kcccoooooocck.. .kccccccccccck.. .kkkkkkkkkkkkk.. ................ ................''', dict(k=0x3A2B3D, c=0xF6EBCB, o=0x7A5E8C, w=0xFFFFFF, b=0x62B4DC)),
 'red_key': ('''................ ....oooo........ ...orrrro....... ..orroorro...... ..oro..oro...... ..oro..oro...... ..orroorro...... ...orrrro....... ....orro........ ....orro........ ....orro........ ....orrooo...... ....orrrro...... ....orrooo...... ....orro........ .....oo.........''', dict(o=0x6E0E18, r=0xE0303C)),
}
# What lies out there (Workshop 80)
def crate(top, vault):
    pal = [0x2B1F4A, 0x4A3780, 0x6A52B0, 0xF5CF52] if vault else [0x39424E, 0x7D8896, 0xA9B4C0, 0xF2A63B]
    im = Image.new('RGBA', (16, 16), rgb(pal[1])); d = ImageDraw.Draw(im); d.rectangle((0, 0, 15, 15), outline=rgb(pal[0])); d.rectangle((1, 1, 14, 14), outline=rgb(pal[2]))
    if top:
        d.rectangle((4, 4, 11, 11), fill=rgb(pal[2]), outline=rgb(pal[0]))
        if vault: star(im, 7.5, 7.5, 3.6, 0xFFF3B0, 0xF5CF52)
        else: d.line((5, 10, 10, 5), fill=rgb(pal[3]), width=2)
    else:
        for x in (3, 12): d.line((x, 2, x, 13), fill=rgb(pal[0]))
        if vault: star(im, 7.5, 8, 3.6, 0xFFF3B0, 0xF5CF52)
        else:
            for x in range(1, 15): im.putpixel((x, 12), rgb(pal[3] if x // 2 % 2 else pal[0])); im.putpixel((x, 13), rgb(pal[3] if (x+1) // 2 % 2 else pal[0]))
            d.rectangle((6, 5, 9, 8), fill=rgb(pal[0])); d.rectangle((7, 6, 8, 7), fill=rgb(0x8CFF6A))
    return im
def torch_block(top):       # its shape cuts out what it needs: flame, iron bowl, wooden post, iron foot
    if top:
        im = Image.new('RGBA', (16, 16), rgb(0x3C424C)); d = ImageDraw.Draw(im)
        d.rectangle((4, 4, 11, 11), fill=rgb(0x59616E), outline=rgb(0x7D8794)); d.rectangle((5, 5, 10, 10), fill=rgb(0xFF9A2E)); d.rectangle((6, 6, 9, 9), fill=rgb(0xFFD85A)); d.rectangle((7, 7, 8, 8), fill=rgb(0xFFF8D0))
        return im
    im = noise(31, [0x7A5230, 0x6B4526, 0x86603A]); d = ImageDraw.Draw(im)
    for x in range(16):
        for y, c in ((0, [0xFFB13B, 0xFFE27A]), (1, [0xFFE27A, 0xFFF6C8]), (2, [0xFFC548, 0xFF8A24])): im.putpixel((x, y), rgb(c[x // 2 % 2]))
    d.rectangle((0, 3, 15, 5), fill=rgb(0x59616E)); d.line((0, 3, 15, 3), fill=rgb(0x8D97A5)); d.line((0, 5, 15, 5), fill=rgb(0x3C424C))
    d.line((0, 9, 15, 9), fill=rgb(0x59616E)); d.line((6, 6, 6, 13), fill=rgb(0x9A7146)); d.line((9, 6, 9, 13), fill=rgb(0x523319)); d.rectangle((0, 14, 15, 15), fill=rgb(0x59616E)); d.line((0, 14, 15, 14), fill=rgb(0x8D97A5))
    return im
def torch_item():
    return grid('''.......oo....... ......oyyo...... ......yffyo..... .....oywwfo..... ....oyfwwfyo.... ....oyfwwwfo.... ....offwwffo.... ...iiiiiiiiii... ...kIIIIIIIIk... ....kkkkkkkk.... ......bBdb...... ......bBdb...... ......kiik...... ......bBdb...... ......bBdb...... .....kiiiik.....''', dict(o=0xD1491C, y=0xFF9A2E, f=0xFFC548, w=0xFFF6C8, i=0x8D97A5, I=0x59616E, k=0x3C424C, b=0x523319, B=0x9A7146, d=0x7A5230))
def star(im, cx, cy, r, light, dark):
    import math
    pts = [(cx + math.sin(i*math.pi/5) * (r if i % 2 == 0 else r*.45), cy - math.cos(i*math.pi/5) * (r if i % 2 == 0 else r*.45)) for i in range(10)]
    d = ImageDraw.Draw(im); d.polygon(pts, fill=rgb(dark)); d.ellipse((cx-r*.35, cy-r*.35, cx+r*.35, cy+r*.35), fill=rgb(light))
def star_core():
    im = Image.new('RGBA', (16, 16)); p = im.load()
    for y in range(16):
        for x in range(16):
            r = ((x-7.5)**2 + (y-7.5)**2)**.5; ray = min(abs(x-7.5), abs(y-7.5)) < 1 and r < 8
            if r < 5.6: p[x, y] = rgb(0xFFFFFF if r < 2.2 else 0xFFF3A0 if r < 3.6 else 0xFFC93A if r < 4.9 else 0xD9791C)
            elif ray: p[x, y] = rgb(0xFFE27A)
    return im
def boots():
    return grid('''................ ................ ..oooo....oooo.. ..owco....owco.. ..owco....owco.. ..owco....owco.. ..owco....owco.. ..owcoo...owcoo. ..owwcco..owwcco ..owwwco..owwwco ..oooooo..oooooo ..oggggo..oggggo ...yyy.....yyy.. ....y.......y... ................ ................''', dict(o=0x2A2340, w=0xB9A6F0, c=0x7B62C9, g=0x3FE0D0, y=0x9CFFF2))
def blaster():
    return grid('''................ ................ .............oo. ....oooo....oggo ...osssso..oogo. ..ossggssoooso.. ..osgGGgssssso.. ..osgGGgsssssoo. ..ossggssoooso.. ...osssso..oogo. ...ossoo....oggo ..ossso......oo. ..osso.......... .osso........... .oooo........... ................''', dict(o=0x232A38, s=0xAEB9C8, g=0x3BD15A, G=0xC4FFB8))
def star_map():
    im = grid('''................ .oooooooooooooo. .obbbbbbbbbbbbo. .obwbbbbbbbbwbo. .obbbbbbwbbbbbo. .obbbbbbbbbbbbo. .obbwbbbbbbbbbo. .obbdbbbbbbbbbo. .obbbddbbbbbbbo. .obbbbbddbbbbbo. .obbbbbbbdbbbbo. .obwbbbbbbbbwbo. .obbbbbbbbbbbbo. .obbbbbbbbbbbbo. .oooooooooooooo. ................''', dict(o=0x6E5AA8, b=0x141A3C, w=0xE8ECFF, d=0x7FD8FF))
    star(im, 11, 8.5, 3, 0xFFFFFF, 0xF5CF52); return im
def comet():
    im = Image.new('RGBA', (16, 16)); p = im.load()
    for y in range(16):
        for x in range(16):
            t = (x - y) / 15; along = (15 - x + y) / 30; off = abs(x + y - 15) / 2
            wide = 3.6 * (1 - along) if x - y > -14 else 0
            if off <= wide and x - y > -13: p[x, 15-y if False else y] = rgb(0xFFFFFF if along < .18 and off < 2 else 0xBFF4FF if off < wide*.45 else 0x4FB8F0 if along < .6 else 0x2F6FC4)
    return im
def idol():
    return grid('''................ ....oooooooo.... ...orrrrrrrro... ..orrhrrrrhrro.. ..orrrrrrrrrro.. ..orkkrrrrkkro.. ..orkykrrkykro.. ..orrkkrrkkrro.. ..odrrrddrrrdo.. ..odrrrddrrrdo.. ..odkkkkkkkkdo.. ..odkwkwwkwkdo.. ...odkkkkkkdo... ...oddddddddo... ....oooooooo.... ................''', dict(o=0x3E1209, r=0xC65A32, h=0xF08A55, d=0x8F3A1E, k=0x2A0B06, y=0xFFD84A, w=0xF6E7D0))
def beetle():
    return grid('''................ ...k........k... ....k......k.... .....kkkkkk..... ....kggggggk.... ..k.kgygygyk.k.. ...kccccccccko.. ....kcwccdcck... .kkkcwccddcckkk. ....kcccddcck... ...kccccddccck.. ..k.kcccddcck.k. ....kkccddckk... ......kkkk...... ................ ................''', dict(k=0x2B2116, g=0x8B7350, y=0xFFE48A, c=0xD69A3C, w=0xFFE9B0, d=0x7A5218, o=0x2B2116))
def heart():
    return grid('''................ ................ ...ooo....ooo... ..orrro..orrro.. .orwwrroorrrrro. .orwrrrrrrrrrdo. .orrrrryyrrrrdo. .orrrryYYyrrrdo. ..orrryYYyrrdo.. ...orrryyrrdo... ....orrrrrdo.... .....orrrdo..... ......ordo...... .......oo....... ................ ................''', dict(o=0x5E0F1E, r=0xE8364F, w=0xFFD0D8, d=0xA81E38, y=0xFFB347, Y=0xFFF3C4))
def box(im, u, v, w, h, dep, side, front=None, top=None, under=None):     # one box of a model unrolled, as the game wants it
    d = ImageDraw.Draw(im)
    d.rectangle((u+dep, v, u+dep+w-1, v+dep-1), fill=rgb(top or side)); d.rectangle((u+dep+w, v, u+dep+2*w-1, v+dep-1), fill=rgb(under or side))
    d.rectangle((u, v+dep, u+2*(w+dep)-1, v+dep+h-1), fill=rgb(side)); d.rectangle((u+dep, v+dep, u+dep+w-1, v+dep+h-1), fill=rgb(front or side))
def alien():                           # 64 x 32: grey-green skin, great black eyes, a silver suit
    im = Image.new('RGBA', (64, 32)); d = ImageDraw.Draw(im); p = im.load(); r = random.Random(80)
    box(im, 0, 0, 8, 8, 8, 0x8FBF8A, 0x9CCB95, 0xA9D6A0, 0x7FA97B)
    box(im, 16, 16, 8, 12, 4, 0x9AA6B8, 0xB1BCCB, 0x7F8B9E, 0x6E7889); box(im, 40, 16, 4, 12, 4, 0x9AA6B8, 0xA9B5C5, 0x7F8B9E, 0x8FBF8A); box(im, 0, 16, 4, 12, 4, 0x6E7889, 0x7A8597, 0x6E7889, 0x3C4354)
    for y in range(32):                # a little life in the flat colours
        for x in range(64):
            if p[x, y][3] and r.random() < .22: k = r.choice((-9, 8)); p[x, y] = tuple(max(0, min(255, c + k)) for c in p[x, y][:3]) + (255,)
    for ex, m in ((8, 1), (13, -1)):   # eyes: large, slanted
        for x, y in ((0, 2), (1, 2), (0, 3), (1, 3), (2, 3), (0, 4), (1, 4), (2, 4), (1, 5), (2, 5)):
            p[ex + (x if m > 0 else 2 - x), 8 + y] = rgb(0x0B0F16)
        p[ex + (1 if m > 0 else 1), 8 + 3] = rgb(0x5BD6E8)
    for x in (11, 12): p[x, 14] = rgb(0x5E8A5B)
    d.rectangle((22, 22, 25, 25), fill=rgb(0x2C3446)); d.rectangle((23, 23, 24, 24), fill=rgb(0x7CFF8A))
    d.line((20, 30, 27, 30), fill=rgb(0x3C4354))
    for u in (0, 40): d.line((u, 29 if u else 28, u+15, 29 if u else 28), fill=rgb(0x4FE0D0 if u else 0x3C4354))
    for u in (40, 48): d.rectangle((40, 30, 55, 31), fill=rgb(0x8FBF8A))
    return im
def warden():                          # 64 x 64, half the size of a golem's sheet: rusty plates, one great eye, a blue glow in the chest
    im = Image.new('RGBA', (64, 64)); d = ImageDraw.Draw(im); p = im.load(); r = random.Random(84)
    rust, light, dark = 0x8E4A2B, 0xA95F38, 0x5A2C1A
    box(im, 0, 0, 4, 5, 4, rust, light, light, dark); box(im, 12, 0, 1, 2, 1, dark, 0x3A1D12)
    box(im, 0, 20, 9, 6, 6, rust, light, light, dark); box(im, 0, 35, 5, 3, 3, dark, 0x6B3520, dark, dark)
    for v in (10, 29): box(im, 30, v, 2, 15, 3, rust, light, light, 0x3A1D12)
    for u in (18, 30): box(im, u, 0, 3, 8, 3, dark, 0x6B3520, dark, 0x3A1D12)
    for y in range(64):
        for x in range(64):
            if p[x, y][3] and r.random() < .3: k = r.choice((-14, -8, 9, 14)); p[x, y] = tuple(max(0, min(255, c + k)) for c in p[x, y][:3]) + (255,)
    d.rectangle((4, 5, 7, 6), fill=rgb(0x1A0E0A)); d.rectangle((5, 5, 6, 6), fill=rgb(0x7FD6FF)); p[5, 5] = rgb(0xF2FDFF); d.line((4, 8, 7, 8), fill=rgb(0x2A140C))     # face
    d.rectangle((9, 28, 11, 29), fill=rgb(0x7FD6FF)); p[10, 28] = rgb(0xF2FDFF); d.rectangle((8, 27, 12, 27), fill=rgb(0x3A1D12)); d.line((8, 30, 12, 30), fill=rgb(0x3A1D12))   # chest
    for x in (6, 14): p[x, 27] = p[x, 31] = rgb(0xD9A273)
    for v in (10, 29): d.line((30, v+14, 39, v+14), fill=rgb(0x3A1D12)); d.line((30, v+16, 39, v+16), fill=rgb(0x4FB4FF)); d.line((30, v+6, 39, v+6), fill=rgb(dark))
    return im
def rocket_fuel():                     # a red can with a flame on it
    im = Image.new('RGBA', (16, 16)); d = ImageDraw.Draw(im)
    d.rectangle((3, 4, 12, 15), fill=rgb(0x4A1218)); d.rectangle((4, 5, 11, 14), fill=rgb(0xC9343C)); d.line((4, 5, 4, 14), fill=rgb(0xF0757B)); d.line((5, 5, 10, 5), fill=rgb(0xE8525A)); d.line((11, 5, 11, 14), fill=rgb(0x98161F)); d.line((5, 14, 11, 14), fill=rgb(0x98161F))
    d.rectangle((4, 1, 8, 3), outline=rgb(0x2C3446)); d.rectangle((10, 1, 12, 4), fill=rgb(0x2C3446)); d.rectangle((10, 2, 11, 3), fill=rgb(0xC2C7D0))
    d.polygon([(8, 6), (10, 10), (9, 12), (6, 12), (5, 10)], fill=rgb(0xFFB03B)); d.rectangle((7, 10, 8, 12), fill=rgb(0xFFF0B0))
    return im
def warden_eye():
    im = Image.new('RGBA', (16, 16)); p = im.load()
    for y in range(16):
        for x in range(16):
            q = ((x-7.5)**2 + (y-7.5)**2)**.5
            if q < 7.6: p[x, y] = rgb(0x3A1D12 if q > 6.7 else (0xC47A4C if x + y < 13 else 0x8E4A2B) if q > 4.9 else 0x1A0E0A if q > 4.1 else 0x2F7FC4 if q > 3.1 else 0x4FB4FF if q > 1.8 else 0xBFEAFF)
    for x, y in ((6, 5), (5, 6), (6, 6)): p[x, y] = rgb(0xFFFFFF)
    for x, y in ((2, 7), (13, 8), (7, 2), (8, 13)): p[x, y] = rgb(0xF0BE92)
    return im
def altar(top):
    im = blobs(noise(84, [0x7A3E24, 0x84452A, 0x6F3820]), 85, [0x94522F, 0x84452A, 0x5F2F1B], 5); d = ImageDraw.Draw(im)
    if top:
        d.rectangle((0, 0, 15, 15), outline=rgb(0x4A2415)); d.ellipse((3, 3, 12, 12), fill=rgb(0x1A0E0A)); d.ellipse((4, 4, 11, 11), fill=rgb(0x2F7FC4)); d.ellipse((6, 6, 9, 9), fill=rgb(0xBFEAFF))
    else:
        for y in (1, 4, 15): d.line((0, y, 15, y), fill=rgb(0x4A2415))
        d.rectangle((6, 6, 9, 11), fill=rgb(0x1A0E0A)); d.rectangle((7, 7, 8, 10), fill=rgb(0x4FB4FF)); im.putpixel((7, 7), rgb(0xE8F8FF)); d.line((1, 2, 14, 2), fill=rgb(0xA95F38))
    return im
def boots_worn():                      # layer 1 of an armour, only the feet
    im = Image.new('RGBA', (64, 32)); d = ImageDraw.Draw(im)
    d.rectangle((0, 25, 15, 31), fill=rgb(0x7B62C9)); d.line((0, 25, 15, 25), fill=rgb(0xB9A6F0)); d.line((0, 30, 15, 30), fill=rgb(0x3FE0D0)); d.line((0, 31, 15, 31), fill=rgb(0x9CFFF2)); d.rectangle((8, 16, 11, 19), fill=rgb(0x9CFFF2))
    return im
def ball(size, light, mid, dark, spots=(), rim=None):       # a planet lit from the upper left
    im = Image.new('RGBA', (size, size)); p = im.load(); c = (size-1)/2; r = size/2 - .5
    for y in range(size):
        for x in range(size):
            if (x-c)**2 + (y-c)**2 > r*r: continue
            k = ((x-c) + (y-c)) / r; t = light if k < -.45 else mid if k < .75 else dark
            for sx, sy, sr, sc in spots:
                if (x-sx)**2 + (y-sy)**2 <= sr*sr and k < .95: t = sc
            p[x, y] = rgb(t)
    return im
def earth(n):
    s = n/32
    im = ball(n, 0x5FA8E8, 0x3478C8, 0x1C3F78, [(a*s, b*s, c*s, d) for a, b, c, d in ((9, 9, 4, 0x58A84A), (13, 12, 3, 0x58A84A), (12, 19, 3, 0x4C9440), (22, 13, 4, 0x4C9440), (25, 19, 3, 0x3D7A36), (20, 25, 2, 0xE8F0F4), (16, 3, 3, 0xF4FAFF), (7, 15, 2, 0xE4EEF6), (19, 8, 2, 0xE4EEF6))])
    return im
def moon(n): s = n/32; return ball(n, 0xE4E6EB, 0xC2C5CD, 0x8A8E9A, [(a*s, b*s, c*s, 0x9EA2AE) for a, b, c in ((10, 9, 3), (20, 14, 4), (12, 21, 3), (22, 24, 2))])
def mars(n): s = n/32; return ball(n, 0xEB8A54, 0xCB6236, 0x7C3218, [(a*s, b*s, c*s, d) for a, b, c, d in ((12, 12, 4, 0xA34A28), (21, 19, 4, 0xA34A28), (16, 2, 3, 0xF7EDE6), (9, 21, 2, 0xA34A28))])
def small_sun():
    im = ball(32, 0xFFF6DA, 0xFFF6DA, 0xFFF6DA); p = im.load()
    for y in range(32):
        for x in range(32):
            d = (x-15.5)**2 + (y-15.5)**2
            p[x, y] = rgb(0xFFFFFF) if d < 60 else rgb(0xFFEBC0) if d < 120 else (0, 0, 0, 0)
    return im
def rock():
    im = Image.new('RGBA', (32, 32)); d = ImageDraw.Draw(im); d.polygon([(4, 14), (9, 5), (19, 4), (27, 10), (28, 20), (20, 28), (9, 26)], fill=rgb(0xB79A88)); d.polygon([(27, 10), (28, 20), (20, 28), (9, 26), (18, 21)], fill=rgb(0x7E6254)); d.ellipse((10, 9, 15, 14), fill=rgb(0x8E7364)); return im
def great_eye():
    im = Image.new('RGBA', (32, 32)); p = im.load()
    for y in range(32):
        for x in range(32):
            dx, dy = x-15.5, y-15.5; lid = 13.5 * (1 - (dx/16)**2)
            if abs(dy) > lid: continue
            d = (dx*dx + dy*dy)**.5
            t = 0x14101A if d < 4 else 0x3F93C4 if d < 6 else 0x7CC6E4 if d < 8 else 0x2F6E93 if d < 9.2 else 0xFFFFFF if abs(dy) < lid - 2 else 0xF1D9E4
            if abs(dy) > lid - 1: t = 0x5A3A5E
            if (x, y) in ((13, 12), (14, 12), (13, 13), (14, 13)): t = 0xFFFFFF
            p[x, y] = rgb(t)
    return im
def table(name, colours, im):          # one byte per point, palette beside it
    seen, body = [None], []
    for c in im.getdata():
        k = c[:3] if c[3] else None
        if k not in seen: seen.append(k)
        body.append(seen.index(k))
    return ['static const unsigned char %s[1024] = {%s};' % (name, ','.join(map(str, body))),
            'static const uint32_t %s[] = {0,%s};' % (colours, ','.join('0x%02X%02X%02X' % c for c in seen[1:]))]
def pictures():
    out = [('moon_dust', moon_dust()), ('moon_rock', moon_rock()), ('cheese', cheese()), ('titanium_ore', ore(moon_rock(), 30, [0xF4FBFF, 0xC2D9E8, 0x6F8CA3])),
           ('mars_sand', mars_sand()), ('mars_rock', mars_rock()), ('rusty_ore', ore(mars_rock(), 31, [0xF1D5BE, 0xD9AE8C, 0x8D6A53])), ('ember_ore', ore(mars_rock(), 32, [0xFFF0B0, 0xFFB03B, 0xE0471E])),
           ('pink_top', pink_top()), ('pink_side', pink_side()), ('checker', checker()), ('pool', pool()), ('wallpaper', wallpaper()), ('carpet', carpet()), ('cloud', cloud()), ('eye', eye()), ('lilac', lilac()),
           ('door_low', door(False)), ('door_high', door(True)), ('rocket_foot', rocket('foot')), ('rocket_body', rocket('body')), ('rocket_tip', rocket('tip')), ('gift_side', gift(False)), ('gift_top', gift(True)),
           ('crate_side', crate(False, False)), ('crate_top', crate(True, False)), ('vault_side', crate(False, True)), ('vault_top', crate(True, True)), ('altar_side', altar(False)), ('altar_top', altar(True)), ('torch_side', torch_block(False)), ('torch_top', torch_block(True))]
    blocks = len(out)
    ITEMS_ART = [(n, grid(*v)) for n, v in ITEMS.items()]
    return out + ITEMS_ART + [('rocket', rocket_item()), ('star_core', star_core()), ('gravity_boots', boots()), ('blaster', blaster()), ('star_map', star_map()), ('comet', comet()), ('idol', idol()), ('beetle', beetle()), ('heart', heart()), ('warden_eye', warden_eye()), ('rocket_fuel', rocket_fuel()), ('flight_home', earth(16)), ('flight_moon', moon(16)), ('flight_mars', mars(16)), ('big_torch', torch_item())], blocks
def main():
    art, blocks = pictures()
    if len(sys.argv) > 1:
        sheet = Image.new('RGB', (8*100, (len(art)+7)//8*100), (60, 60, 70))
        for i, (_, im) in enumerate(art):
            big = im.resize((96, 96), 0); sheet.paste(big, (i % 8*100+2, i//8*100+2), big)
        for im, x in ((alien(), 0), (boots_worn(), 400)): big = im.resize((384, 192), 0); more = Image.new('RGB', (800, 200), (60, 60, 70)) if not x else more; more.paste(big, (x, 4), big)
        big = warden().resize((192, 192), 0); more.paste(big, (608, 4), big)
        whole = Image.new('RGB', (800, sheet.height + 200)); whole.paste(sheet, (0, 0)); whole.paste(more, (0, sheet.height)); whole.save(sys.argv[1])
    for name, im in art: im.save(Path(__file__).resolve().parent.parent/'BeyondMod'/'assets'/f'zerom_b_{name}.png')      # for the offline guide
    path = Path(__file__).resolve().parent.parent/'BeyondMod'/'src'/'beyond_art.h'
    lines = ['#pragma once', '// Made by tools/beyond_art.py. Do not edit.', '#include <stdint.h>', 'namespace beyond {',
             'enum Picture { ' + ', '.join('P_'+n.upper() for n, _ in art) + ', PICTURES, BLOCK_PICTURES = %d };' % blocks,
             'static const char *const PICTURE_NAMES[PICTURES] = {' + ','.join('"%s"' % n for n, _ in art) + '};',
             'static const uint8_t ART[PICTURES][1024] = {']
    lines += ['{' + ','.join(map(str, im.tobytes())) + '},' for _, im in art] + ['};', 'static const uint8_t ALIEN[] = {' + ','.join(map(str, alien().tobytes())) + '};', 'static const uint8_t WARDEN_SKIN[] = {' + ','.join(map(str, warden().tobytes())) + '};', 'static const uint8_t BOOTS_WORN[] = {' + ','.join(map(str, boots_worn().tobytes())) + '};', '} // namespace beyond', '']
    text = '\n'.join(lines)
    if not path.exists() or path.read_text() != text: path.write_text(text, newline='\n')
    sky = ['#pragma once', '// Made by tools/beyond_art.py. Do not edit.', '#include <stdint.h>', 'namespace beyond {']
    for args in (('EARTH', 'EARTH_COLOURS', earth(32)), ('SMALL_SUN', 'SUN_COLOURS', small_sun()), ('ROCK_MOON', 'ROCK_COLOURS', rock()), ('GREAT_EYE', 'EYE_COLOURS', great_eye())): sky += table(*args)
    text = '\n'.join(sky + ['} // namespace beyond', '']); path = path.with_name('sky_art.h')
    if not path.exists() or path.read_text() != text: path.write_text(text, newline='\n')
    print(len(art), 'pictures,', blocks, 'for blocks')
if __name__ == '__main__': main()
