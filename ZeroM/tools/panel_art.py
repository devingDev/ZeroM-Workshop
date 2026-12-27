"""Symbols of the loader's own pages: the Extras board and the names of Waystones. Our own art, 16 x 16, 15 colours.

python tools/panel_art.py [sheet.png]   the optional sheet shows everything enlarged
Writes ZeroM-base/src/panel_art.h, four bits a pixel. Picture numbers are in common/include/panel_pictures.h.
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent.parent / 'ZeroM-base' / 'src' / 'panel_art.h'
PAL = dict(k=(18, 24, 36), w=(248, 250, 255), l=(190, 204, 218), g=(124, 140, 156), d=(66, 78, 96), y=(255, 214, 84), o=(236, 138, 40),
           r=(220, 64, 58), b=(118, 76, 42), t=(210, 164, 100), G=(96, 184, 78), D=(36, 100, 50), B=(66, 134, 232), c=(120, 224, 242), p=(156, 88, 220))
KEYS = list(PAL)


class Pic:
    def __init__(self):
        self.im = Image.new('P', (16, 16), 0)
        self.d = ImageDraw.Draw(self.im)

    def c(self, k): return KEYS.index(k) + 1 if k else 0
    def r(self, k, x0, y0, x1, y1): self.d.rectangle((x0, y0, x1, y1), fill=self.c(k)); return self
    def e(self, k, x0, y0, x1, y1, line=None): self.d.ellipse((x0, y0, x1, y1), fill=self.c(k) if k else None, outline=self.c(line or k)); return self
    def p(self, k, *xy, line=None): self.d.polygon(xy, fill=self.c(k), outline=self.c(line or k)); return self
    def l(self, k, *xy, w=1): self.d.line(xy, fill=self.c(k), width=w); return self
    def x(self, k, *xy):
        for i in range(0, len(xy), 2): self.im.putpixel((xy[i], xy[i + 1]), self.c(k))
        return self
    def rim(self, k='k'):
        """A dark outline round everything drawn so far."""
        src = self.im.copy()
        for y in range(16):
            for x in range(16):
                if not src.getpixel((x, y)) and any(0 <= x + a < 16 and 0 <= y + b < 16 and src.getpixel((x + a, y + b))
                                                    for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))): self.im.putpixel((x, y), self.c(k))
        return self


def no(p): return p.l('k', 1, 13, 13, 1, w=3).l('r', 2, 13, 13, 2, w=2)
def sun(p, x=8, y=8):
    for a, b in ((-1, -7), (-1, 6), (-7, -1), (6, -1), (-6, -6), (5, -6), (-6, 5), (5, 5)):
        p.x('o', *(v for dx in (0, 1) for dy in (0, 1) if 0 <= x + a + dx < 16 and 0 <= y + b + dy < 16 and (abs(a) != abs(b) or dx == dy if a * b > 0 else dx != dy or abs(a) != abs(b)) for v in (x + a + dx, y + b + dy)))
    return p.e('y', x - 4, y - 4, x + 3, y + 3, 'o').x('w', x - 2, y - 2, x - 1, y - 2, x - 2, y - 1)
def tree(p, x=8, leaf='G', dark='D'):
    return p.r('b', x - 1, 10, x, 14).e(leaf, x - 6, 1, x + 5, 10, dark).x('y', x - 3, 4).l(dark, x - 2, 8, x + 3, 8).x(dark, x + 2, 5, x - 1, 6)
def boot(p, k='b', hi='t', y=0): return p.p(k, 6, 2 + y, 10, 2 + y, 10, 8 + y, 14, 9 + y, 14, 12 + y, 6, 12 + y).l(hi, 7, 3 + y, 9, 3 + y).r('k', 6, 12 + y, 14, 12 + y)
def wheat(p, x=8):
    p.l('G', x, 15, x, 8)
    for k in range(4): p.x('y', x - 2, 3 + 2 * k, x - 1, 4 + 2 * k, x + 1, 4 + 2 * k, x + 2, 3 + 2 * k).x('o', x, 3 + 2 * k, x - 2, 4 + 2 * k, x + 2, 4 + 2 * k)
    return p.x('y', x, 1, x, 2)
def house(p, x, y, s, wall='t', roof='r'):
    return p.r(wall, x - s + 1, y, x + s - 1, y + s + 1).p(roof, x - s - 1, y, x, y - s - 1, x + s + 1, y).r('b', x - 1, y + 2, x, y + s + 1)
def chest(p, y=0): return p.r('b', 1, 4 + y, 14, 13 + y).r('t', 2, 5 + y, 13, 7 + y).r('o', 2, 9 + y, 13, 12 + y).r('l', 7, 7 + y, 8, 10 + y)
def palm(p, x, y): return p.l('b', x, y + 8, x + 1, y + 1, w=2).l('G', x + 1, y, x - 4, y + 3, w=2).l('G', x + 1, y, x + 6, y + 3, w=2).l('D', x + 1, y, x - 3, y - 1).l('D', x + 1, y, x + 5, y - 1)
def wave(p, y, k='B'): return [p.x(k, x, y + (x // 2 % 2)) for x in range(1, 15)] and p

EXTRAS = {
    'psn': lambda p: no(p.r('l', 1, 3, 14, 12).r('B', 1, 3, 14, 5).r('d', 7, 7, 8, 9).r('d', 7, 11, 8, 11)),
    'autosave': lambda p: no(p.r('B', 2, 2, 13, 13).r('l', 5, 2, 10, 6).r('d', 8, 3, 9, 5).r('w', 4, 8, 11, 13).l('g', 5, 10, 10, 10)),
    'day': lambda p: sun(p),
    'night': lambda p: p.e('c', 2, 2, 13, 13).e(None, 2, 2, 13, 13, 'l').e('k', 6, 0, 15, 9).x('w', 11, 3, 13, 6, 9, 5).x('B', 5, 8, 7, 11, 4, 6),
    'sprint': lambda p: boot(p).l('c', 0, 4, 4, 4).l('c', 1, 7, 4, 7).l('c', 0, 10, 4, 10),
    'jump': lambda p: boot(p, y=-1).p('c', 3, 1, 0, 5, 6, 5).r('c', 2, 5, 4, 10).r('G', 1, 13, 14, 13).r('b', 1, 14, 14, 15),
    'trees': lambda p: tree(p, 6).l('b', 9, 15, 14, 6, w=2).p('l', 10, 5, 14, 3, 15, 8, 13, 9, line='g'),
    'keep': lambda p: chest(p, 1).p('r', 8, 9, 3, 4, 3, 1, 5, 0, 8, 2, 10, 0, 13, 1, 13, 4, line='k').x('w', 5, 2),
    'always': lambda p: sun(p, 7, 7).r('k', 8, 8, 15, 15).r('y', 9, 11, 14, 14).e(None, 9, 8, 14, 13, 'l').r('o', 9, 11, 14, 14).x('k', 11, 12, 12, 12, 11, 13, 12, 13),
    'sort': lambda p: [p.r(k, 1, y, 1 + 3, y + 3).r(k, 6, y + 1, 6 + n, y + 2) for k, y, n in (('r', 1, 8), ('y', 6, 6), ('G', 11, 3))] and p,
    'vein': lambda p: p.r('g', 1, 1, 14, 14).r('d', 1, 14, 14, 14).l('c', 4, 4, 8, 8, 11, 5).l('c', 8, 8, 5, 12).l('c', 8, 8, 12, 12).r('w', 3, 3, 5, 5).r('w', 10, 4, 12, 6).r('w', 7, 7, 9, 9).r('w', 4, 11, 6, 12).r('w', 11, 11, 13, 13).x('B', 5, 5, 12, 6, 9, 9, 6, 12, 13, 13),
    'magnet': lambda p: p.e('r', 2, 1, 13, 12).r('r', 2, 7, 13, 11).e('k', 5, 4, 10, 9).r('k', 5, 7, 10, 15).r('l', 2, 11, 4, 13).r('l', 11, 11, 13, 13).x('o', 4, 4, 5, 3).x('y', 7, 12, 8, 14),
    'food': lambda p: p.l('w', 4, 12, 7, 9, w=2).r('w', 2, 11, 3, 12).r('w', 4, 13, 5, 14).e('o', 5, 1, 14, 10, 'b').l('y', 8, 3, 11, 3).l('b', 9, 8, 12, 6),
    'map': lambda p: p.r('t', 1, 2, 14, 13).r('G', 2, 3, 13, 12).p('B', 2, 3, 6, 3, 8, 8, 6, 12, 2, 12).l('D', 10, 4, 12, 6).r('r', 9, 7, 10, 8).x('w', 9, 7),
    'land': lambda p: p.r('G', 1, 3, 14, 4).r('b', 1, 5, 14, 7).x('G', 3, 2, 4, 2, 9, 2, 10, 2, 11, 2) and [p.x('d', x, y) for y in (9, 11, 13, 15) for x in range(1 + y // 2 % 2, 15, 2)] and p,
    'vision': lambda p: p.p('w', 0, 8, 5, 3, 10, 3, 15, 8, 10, 12, 5, 12, line='c').e('G', 5, 4, 10, 11, 'D').r('k', 7, 6, 8, 9).x('w', 6, 6),
    'legs': lambda p: p.r('l', 5, 1, 14, 4).r('l', 5, 5, 8, 13).r('l', 11, 5, 14, 13).r('c', 5, 1, 14, 1).r('c', 5, 9, 8, 9).r('c', 11, 9, 14, 9).l('g', 8, 5, 8, 13).l('g', 14, 2, 14, 13).l('B', 0, 5, 3, 5).l('B', 1, 8, 3, 8).l('B', 0, 11, 3, 11),
    'harvest': lambda p: wheat(p, 5).r('G', 9, 11, 14, 12).r('G', 11, 9, 12, 14).l('c', 9, 2, 12, 2, 13, 3, 13, 6).x('c', 12, 5, 14, 5),
    'refill': lambda p: p.r('d', 3, 7, 13, 15).r('k', 4, 8, 12, 14).r('t', 5, 9, 11, 14).r('b', 5, 12, 11, 14).r('G', 5, 9, 11, 10).r('c', 7, 0, 9, 2).p('c', 4, 3, 12, 3, 8, 6),
    'info': lambda p: p.e('w', 1, 0, 9, 8, 'd').l('k', 5, 2, 5, 4, 7, 4).r('l', 1, 11, 14, 11).r('l', 1, 14, 10, 14).r('y', 12, 2, 14, 3).r('y', 12, 6, 14, 7),
    'spawn': lambda p: p.r('G', 3, 3, 12, 12).x('D', 4, 4, 10, 3, 12, 9, 3, 10, 7, 4).r('k', 4, 5, 6, 7).r('k', 9, 5, 11, 7).r('k', 7, 8, 8, 10).r('k', 6, 9, 9, 11) and [p.x('r', a, b, a + s, b, a, b + t) for a, b, s, t in ((0, 0, 1, 1), (15, 0, -1, 1), (0, 15, 1, -1), (15, 15, -1, -1))] and p,
    'dreams': lambda p: p.r('d', 3, 1, 12, 15).r('r', 4, 2, 11, 15).r('d', 5, 3, 7, 7).r('d', 9, 3, 10, 7).r('d', 5, 9, 7, 13).r('d', 9, 9, 10, 13).r('y', 11, 8, 11, 9),
    'torch': lambda p: p.l('b', 2, 14, 9, 7, w=2).p('l', 4, 3, 9, 4, 13, 8, 14, 13, 11, 9, 7, 6, line='g').r('t', 12, 5, 13, 8).r('y', 12, 2, 13, 4).x('o', 12, 4, 13, 4, 11, 3, 14, 3, 12, 1),
    'wheel': lambda p: [p.r('y' if i == 1 else 'g', x, y, x + 3, y + 3) for i, (x, y) in enumerate(((6, 0), (11, 2), (12, 7), (9, 12), (3, 12), (0, 7), (1, 2)))] and p.l('c', 7, 8, 10, 5, w=2),
    'stow': lambda p: chest(p, 7).p('c', 5, 0, 10, 0, 10, 3, 13, 3, 8, 8, 2, 3, 5, 3, line='k'),
    'eat': lambda p: p.e('r', 2, 4, 13, 15, 'k').e('r', 3, 4, 8, 10).l('b', 8, 4, 9, 1).p('G', 9, 3, 13, 0, 14, 3).x('w', 4, 7, 4, 8, 5, 6).e(None, 11, 5, 17, 11, 'k').r(None, 13, 6, 15, 10),
    'aim': lambda p: p.e(None, 2, 2, 13, 13, 'l').l('r', 7, 0, 7, 5).l('r', 8, 0, 8, 5).l('r', 7, 10, 7, 15).l('r', 8, 10, 8, 15).l('r', 0, 7, 5, 7).l('r', 0, 8, 5, 8).l('r', 10, 7, 15, 7).l('r', 10, 8, 15, 8).r('y', 7, 7, 8, 8),
    'warn': lambda p: p.p('l', 9, 1, 14, 1, 14, 5, 7, 12, 4, 9, line='g').l('b', 1, 14, 5, 10, w=2).l('k', 11, 2, 9, 5, 11, 7, 8, 9).r('r', 13, 8, 14, 12).r('r', 13, 14, 14, 15),
    'sound': lambda p: [p.r('d', x, 2, x + 1, 13).r(k, x - 1, y, x + 2, y + 3) for x, y, k in ((3, 8, 'c'), (8, 3, 'y'), (13 - 1, 6, 'c'))] and p,
}
PLACES = {
    'Waystone': lambda p: p.r('g', 3, 11, 12, 14).r('l', 4, 5, 11, 11).p('l', 4, 5, 8, 0, 11, 5).l('d', 3, 14, 12, 14).l('g', 11, 5, 11, 10).r('c', 6, 6, 9, 9).r('w', 7, 7, 8, 8),
    'Home': lambda p: house(p, 8, 8, 6).r('c', 10, 10, 11, 11),
    'Mine': lambda p: p.l('b', 2, 14, 11, 5, w=2).l('l', 4, 2, 9, 2, 13, 6, 13, 11, w=2).x('c', 3, 13),
    'Farm': lambda p: wheat(wheat(wheat(p, 3), 12), 8),
    'Village': lambda p: house(house(p, 4, 9, 3, 'l', 'b'), 11, 7, 4).r('G', 0, 14, 15, 15),
    'Storage': lambda p: chest(p),
    'Workshop': lambda p: p.p('g', 1, 4, 14, 4, 14, 7, 10, 8, 10, 10, 13, 13, 3, 13, 6, 10, 6, 8, 3, 7).l('l', 1, 4, 14, 4).l('d', 3, 13, 13, 13),
    'Portal': lambda p: p.r('k', 2, 0, 13, 15).r('p', 5, 3, 10, 12).l('w', 6, 5, 8, 7).l('B', 6, 9, 9, 11).x('w', 9, 4, 7, 10).l('d', 2, 0, 13, 0).l('d', 2, 0, 2, 15),
    'Reactor': lambda p: p.e('y', 1, 1, 14, 14, 'k').d.pieslice((3, 3, 12, 12), 60, 120, fill=1) or p.d.pieslice((3, 3, 12, 12), 180, 240, fill=1) or p.d.pieslice((3, 3, 12, 12), 300, 360, fill=1) or p.e('y', 6, 6, 9, 9).r('k', 7, 7, 8, 8),
    'Quarry': lambda p: p.r('t', 0, 3, 15, 5).r('g', 0, 6, 15, 9).r('d', 0, 10, 15, 15).r('k', 3, 3, 12, 5).r('k', 5, 6, 10, 9).r('k', 7, 10, 8, 13).l('y', 7, 0, 7, 12).x('y', 6, 12, 8, 12),
    'Tower': lambda p: p.r('l', 5, 5, 10, 15).r('l', 3, 2, 12, 5).r('', 5, 2, 6, 3).r('', 9, 2, 10, 3).l('g', 10, 6, 10, 15).r('k', 7, 8, 8, 10).r('b', 7, 13, 8, 15).l('r', 7, 0, 9, 0),
    'Camp': lambda p: p.p('o', 8, 2, 1, 14, 14, 14).p('k', 8, 7, 5, 14, 10, 14).l('y', 8, 2, 2, 13).l('b', 8, 0, 8, 3),
    'Cave': lambda p: p.e('g', 0, 1, 15, 18).e('k', 4, 6, 11, 18).r('d', 0, 14, 3, 15).x('l', 4, 3, 5, 3, 11, 4).l('k', 6, 5, 6, 6).l('l', 7, 6, 7, 8),
    'Forest': lambda p: tree(tree(p, 11, 'D', 'k'), 6),
    'Jungle': lambda p: palm(p, 7, 5).r('D', 0, 13, 15, 15).l('G', 1, 12, 3, 14).l('G', 13, 11, 12, 14).l('G', 5, 13, 6, 14),
    'Desert': lambda p: p.r('y', 0, 13, 15, 15).r('G', 7, 1, 9, 13).l('D', 9, 1, 9, 13).l('G', 3, 5, 3, 8, 7, 8, w=2).l('G', 13, 3, 13, 6, 9, 6, w=2),
    'Mountain': lambda p: p.p('g', 0, 14, 6, 2, 12, 14).p('d', 6, 14, 11, 6, 15, 14).p('w', 6, 2, 4, 6, 6, 5, 8, 6).l('l', 1, 13, 5, 5),
    'Snow': lambda p: p.l('c', 8, 1, 8, 15).l('c', 1, 8, 15, 8).l('c', 3, 3, 13, 13).l('c', 13, 3, 3, 13).l('w', 6, 2, 8, 4, 10, 2).l('w', 6, 14, 8, 12, 10, 14).l('w', 2, 6, 4, 8, 2, 10).l('w', 14, 6, 12, 8, 14, 10).x('w', 8, 8),
    'Swamp': lambda p: p.r('w', 6, 8, 9, 13).e('r', 1, 1, 14, 11).r('', 1, 9, 14, 11).r('w', 6, 9, 9, 13).r('w', 4, 4, 5, 5).r('w', 9, 3, 11, 4).x('w', 12, 7, 7, 7).r('D', 0, 14, 15, 15),
    'River': lambda p: p.r('G', 0, 0, 15, 15).p('B', 9, 0, 15, 0, 9, 7, 13, 15, 3, 15, 4, 7).l('c', 10, 2, 7, 7, 9, 13).x('D', 2, 3, 13, 8, 1, 11),
    'Beach': lambda p: p.e('t', -4, 11, 19, 22).l('w', 8, 5, 10, 14).p('r', 0, 8, 3, 3, 8, 1, 12, 3, 15, 7).p('w', 5, 7, 6, 2, 9, 2, 10, 7).l('B', 0, 11, 2, 11),
    'Island': lambda p: palm(p.r('B', 0, 12, 15, 15).e('y', 2, 10, 13, 15), 7, 3).l('c', 1, 14, 4, 14).l('c', 10, 15, 13, 15),
    'Harbor': lambda p: p.e(None, 6, 0, 9, 3, 'l').l('l', 7, 3, 7, 14, w=2).l('l', 4, 5, 11, 5).d.arc((2, 5, 13, 14), 0, 180, fill=3) or p.x('l', 1, 9, 2, 8, 3, 9, 12, 9, 13, 8, 14, 9).x('l', 2, 10, 13, 10),
    'Ruins': lambda p: p.r('l', 2, 3, 5, 13).r('l', 10, 7, 13, 13).r('w', 1, 2, 6, 3).l('g', 4, 4, 4, 13).l('g', 12, 8, 12, 13).x('', 10, 7, 11, 7).r('g', 0, 14, 15, 15).x('G', 2, 9, 3, 10, 2, 11, 10, 12).r('l', 7, 12, 8, 13),
    'Temple': lambda p: p.p('y', 8, 1, 0, 14, 15, 14).p('t', 8, 1, 8, 14, 15, 14).r('k', 6, 10, 9, 14).l('o', 3, 10, 5, 10).l('o', 5, 6, 7, 6),
}

SOUNDS = {
    'Villagers': lambda p: p.r('t', 3, 1, 12, 13).r('b', 3, 1, 12, 2).r('k', 4, 5, 11, 5).r('w', 4, 6, 6, 7).r('w', 9, 6, 11, 7).x('D', 6, 6, 6, 7, 9, 6, 9, 7).r('o', 7, 7, 8, 11).r('b', 5, 12, 10, 12),
    'Animals': lambda p: p.r('w', 3, 2, 12, 13).r('b', 3, 2, 5, 6).r('b', 10, 2, 12, 9).r('k', 4, 6, 5, 7).r('k', 10, 6, 11, 7).r('t', 4, 9, 11, 13).x('d', 5, 11, 10, 11).r('l', 1, 3, 2, 4).r('l', 13, 3, 14, 4),
    'Monsters': lambda p: p.r('G', 2, 2, 13, 13).x('D', 3, 3, 9, 3, 12, 5, 3, 11, 12, 12, 6, 4).r('k', 4, 5, 6, 7).r('k', 9, 5, 11, 7).r('k', 7, 8, 8, 10).r('k', 5, 9, 6, 12).r('k', 9, 9, 10, 12),
    'You': lambda p: p.r('t', 3, 2, 12, 13).r('b', 3, 2, 12, 4).r('b', 3, 5, 3, 6).r('b', 12, 5, 12, 6).x('w', 4, 7, 5, 7, 10, 7, 11, 7).x('B', 5, 7, 10, 7, 5, 8, 10, 8).r('o', 7, 9, 8, 9).r('b', 6, 11, 9, 11),
    'Footsteps': lambda p: p.e('l', 2, 5, 6, 11).e('l', 3, 11, 6, 14).e('w', 9, 1, 13, 7).e('w', 9, 7, 12, 10),
    'Blocks': lambda p: p.r('g', 1, 1, 14, 14).x('d', 3, 4, 4, 4, 9, 3, 10, 3, 6, 8, 7, 8, 11, 11, 12, 11, 3, 12, 4, 12).l('k', 8, 1, 6, 5).l('k', 6, 5, 9, 8).l('k', 9, 8, 7, 14).l('k', 9, 8, 14, 7),
    'Machines': lambda p: p.e('l', 3, 3, 12, 12).r('l', 7, 1, 8, 14).r('l', 1, 7, 14, 8).r('l', 3, 3, 4, 4).r('l', 11, 3, 12, 4).r('l', 3, 11, 4, 12).r('l', 11, 11, 12, 12).e('d', 5, 5, 10, 10).r('c', 7, 7, 8, 8),
    'Weather': lambda p: p.e('l', 1, 3, 8, 9).e('w', 5, 1, 12, 8).e('l', 9, 4, 14, 9).r('l', 4, 6, 11, 9).p('y', 8, 9, 5, 13, 8, 13, 6, 16, 11, 12, 8, 12, 10, 9).l('B', 3, 11, 2, 13).l('B', 13, 11, 12, 13),
    'Nature': lambda p: p.p('B', 5, 1, 1, 8, 9, 8).e('B', 1, 5, 9, 13).l('c', 3, 8, 3, 10).p('o', 12, 4, 8, 12, 15, 12).e('o', 8, 8, 15, 15).e('y', 10, 11, 13, 15),
}


def draw(f): return f(Pic()).rim().im


def main():
    art = [(n, draw(f)) for n, f in (*EXTRAS.items(), *PLACES.items(), *SOUNDS.items())]
    lines = ['// Written by tools/panel_art.py. Two pixels a byte, the left one in the low half. 0 is clear, others count from the first colour.',
             '#pragma once', '#include <stdint.h>', f'enum {{ PANEL_EXTRAS_ART = {len(EXTRAS)}, PANEL_PLACES_ART = {len(PLACES)}, PANEL_SOUNDS_ART = {len(SOUNDS)} }};',
             'static const uint32_t panelInks[15] = {' + ', '.join(f'0xff{b:02x}{g:02x}{r:02x}' for r, g, b in PAL.values()) + '};',
             f'static const uint8_t panelArt[{len(art)}][128] = {{']
    for name, im in art:
        px = list(im.tobytes())
        lines.append('    {' + ','.join(str(px[i] | px[i + 1] << 4) for i in range(0, 256, 2)) + '}, // ' + name)
    OUT.write_text('\n'.join(lines + ['};']) + '\n', encoding='utf8', newline='\n')
    if len(sys.argv) > 1:
        sheet = Image.new('RGB', (12 * 84, -(-len(art) // 12) * 84), (29, 48, 68))
        for i, (_, im) in enumerate(art):
            big = Image.new('RGBA', (16, 16))
            big.putdata([(*PAL[KEYS[v - 1]], 255) if v else (0, 0, 0, 0) for v in im.tobytes()])
            big = big.resize((80, 80), 0)
            sheet.paste(big, (i % 12 * 84 + 2, i // 12 * 84 + 2), big)
        sheet.save(sys.argv[1])


if __name__ == '__main__': main()
