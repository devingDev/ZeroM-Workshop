"""Draws the Kitchen's pictures into KitchenMod/assets. Our own art, 16 x 16.

python tools/kitchen_art.py [crops.png [dishes.png]]   the optional sheets show everything enlarged
"""
import math
import random
import re
import sys
from pathlib import Path
from PIL import Image, ImageDraw
import forge_art

OUT = Path(__file__).resolve().parent.parent / 'KitchenMod' / 'assets'
GREEN = ((38, 74, 24), (58, 112, 34), (88, 152, 50), (134, 194, 78))
DARK = ((22, 58, 30), (32, 86, 42), (48, 118, 58), (86, 158, 84))
LIME = ((70, 110, 40), (104, 158, 62), (150, 200, 92), (200, 232, 140))
STRAW = ((122, 96, 40), (170, 138, 62), (212, 182, 96), (240, 220, 150))
RED = ((104, 14, 18), (168, 26, 26), (214, 48, 38), (248, 122, 94))


def ramp(c):
    return tuple(tuple(max(0, min(255, int(v * f + a))) for v in c) for f, a in ((.45, 0), (.72, 0), (1, 0), (1, 52)))


class Pic:
    def __init__(self):
        self.im = Image.new('RGBA', (16, 16))

    def dot(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < 16 and 0 <= y < 16:
            self.im.putpixel((x, y), (*c, 255))

    def line(self, x0, y0, x1, y1, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0), 1))
        for i in range(n + 1):
            self.dot(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, c)

    def blob(self, cx, cy, rx, ry, pal, turn=0, taper=0):
        """A shaded oval with a dark rim, lit from the top left."""
        s, k = math.sin(math.radians(turn)), math.cos(math.radians(turn))
        for y in range(16):
            for x in range(16):
                dx, dy = x - cx, y - cy
                u, v = dx * k + dy * s, dy * k - dx * s
                wide = rx * (1 - taper * v / ry) if ry else rx
                d = (u / wide) ** 2 + (v / ry) ** 2 if wide > 0 else 9
                if d <= 1:
                    light = -(dx + dy) / (rx + ry)
                    self.dot(x, y, pal[0] if d > .68 and light < .35 else pal[1] if d > .68 or light < -.3
                             else pal[3] if light > .3 and d < .5 else pal[2])

    def leaf(self, x0, y0, x1, y1, pal, fat=1.6):
        n = 14
        for i in range(n + 1):
            t = i / n
            w = fat * math.sin(math.pi * min(1, t * .92 + .08))
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            for j in range(-2, 3):
                if abs(j) <= w:
                    self.dot(x, y + j, pal[1] if j > 0 else pal[2] if j == 0 else pal[3])

    def save(self, name):
        self.im.save(OUT / ('zerom_' + name + '.png'))
        return name, self.im


def produce():
    made = {}

    def new(name):
        made[name] = Pic()
        return made[name]
    p = new('tomato'); p.blob(7.5, 9, 6.4, 5.8, RED)
    for x, y in ((7, 3), (8, 2), (6, 4), (8, 4), (9, 4), (5, 5), (7, 5), (10, 5), (4, 4), (11, 4)): p.dot(x, y, GREEN[2])
    p.dot(8, 1, GREEN[1]); p.dot(7, 4, GREEN[3])
    p = new('onion'); pal = ramp((196, 118, 62)); p.blob(7.5, 9.5, 6, 5, pal)
    for y in range(6, 14): p.dot(5 + abs(y - 10) * .3, y, pal[1]); p.dot(10 - abs(y - 10) * .3, y, pal[1])
    p.line(7, 2, 7, 5, pal[2]); p.line(8, 3, 8, 5, pal[1]); p.dot(6, 1, pal[1])
    for x in (6, 8, 9): p.dot(x, 15, STRAW[1])
    p = new('garlic'); pal = ((148, 130, 142), (198, 184, 190), (232, 224, 224), (252, 250, 246)); p.blob(7.5, 10, 5.8, 4.6, pal)
    for y in range(6, 14): p.dot(5.4 + abs(y - 10) * .35, y, pal[1]); p.dot(9.6 - abs(y - 10) * .35, y, pal[1])
    p.line(7, 2, 7, 6, pal[2]); p.line(8, 3, 8, 6, pal[1]); p.dot(6, 14, STRAW[1]); p.dot(9, 14, STRAW[1])
    p = new('cabbage'); p.blob(7.5, 8.5, 7, 6.4, LIME)
    p.line(7, 13, 7, 4, LIME[3]); p.line(7, 10, 3, 6, LIME[3]); p.line(7, 10, 11, 6, LIME[3]); p.line(2, 11, 5, 13, LIME[0]); p.line(12, 12, 13, 8, LIME[0])
    p = new('spinach')
    for x, y in ((3, 5), (12, 5), (7.5, 2.5)): p.line(7.5, 14, x, y + 2, LIME[1]); p.blob(x, y + 1.5, 3.1, 3.6, DARK)
    p.line(7, 14, 7, 4, LIME[2]); p.line(8, 14, 8, 11, LIME[1])
    p = new('corn'); pal = ((158, 104, 12), (216, 158, 24), (244, 200, 52), (255, 236, 130))
    p.blob(8.5, 6.5, 3.4, 6.4, pal, 30)
    for i in range(-3, 4):
        for j in range(-1, 2): p.dot(8.5 - i * .9 + j * 1.6, 6.5 + i * 1.6 + j * .9, pal[1] if (i + j) & 1 else pal[3])
    p.leaf(4, 14, 3, 6, GREEN, 1.3); p.leaf(5, 14, 12, 11, GREEN, 1.6); p.line(3, 15, 6, 12, GREEN[1])
    p = new('rice'); pal = ((150, 134, 100), (204, 190, 152), (236, 228, 202), (255, 252, 240))
    p.blob(7.5, 11, 6.6, 3.6, pal)
    rnd = random.Random(4)
    for _ in range(22):
        x, y = rnd.randrange(2, 13), rnd.randrange(8, 14)
        if p.im.getpixel((x, y))[3]: p.dot(x, y, pal[3]); p.dot(x + 1, y, pal[1])
    for x, y in ((7, 6), (9, 7), (5, 7)): p.dot(x, y, pal[2]); p.dot(x + 1, y, pal[1])
    p = new('beans'); pal = ramp((112, 172, 66))
    for ox, oy in ((0, 0), (3, 4)):
        for i in range(11):
            t = i / 10; x, y = 2 + ox + t * 9, 9 + oy - 6 * t + 3.4 * math.sin(math.pi * t) - 1
            p.dot(x, y - 1, pal[3 if i % 3 == 1 else 2]); p.dot(x, y, pal[2 if i % 3 == 1 else 1]); p.dot(x, y + 1, pal[0])
    p = new('cucumber'); p.blob(7.5, 8, 3.2, 7.8, ramp((66, 138, 52)), 45)
    for i in (-4, -2, 0, 2, 4): p.dot(7.5 - i, 8 + i, LIME[3]); p.dot(8.5 - i, 9 + i, DARK[1])
    p = new('eggplant'); p.blob(7, 9.2, 4, 6.4, ramp((104, 48, 128)), 40, -.32)
    p.blob(11.4, 4.4, 2.6, 2.2, GREEN); p.line(12, 3, 14, 1, GREEN[1])
    p = new('bell_pepper'); pal = ramp((244, 184, 34)); p.blob(5.4, 9, 3.8, 5.4, pal); p.blob(10, 9, 3.8, 5.4, pal)
    p.line(7, 5, 7, 13, pal[1]); p.line(7, 2, 7, 4, GREEN[2]); p.line(8, 1, 8, 4, GREEN[1]); p.line(5, 4, 10, 4, GREEN[2])
    p = new('chili')
    for i in range(24):
        t = i / 23; x, y, w = 12 - 10 * t * t, 4 + 10 * t - 1.5 * t * t, 1.9 * (1 - t) + .3
        for j in (-1, 0, 1):
            if abs(j) <= w: p.dot(x + j, y, RED[3 if j < 0 and t < .5 else 2 if j < 1 else 1])
    p.line(10, 3, 13, 3, GREEN[2]); p.line(12, 2, 13, 0, GREEN[1]); p.dot(11, 4, GREEN[3])
    p = new('strawberry'); p.blob(7.5, 9, 5, 6, RED, 0, .3)
    for x, y in ((5, 7), (8, 7), (10, 8), (6, 10), (9, 10), (7, 12), (8, 14)): p.dot(x, y, (250, 220, 120))
    p.line(4, 4, 11, 4, GREEN[2]); p.line(5, 3, 10, 3, GREEN[3]); p.dot(3, 5, GREEN[1]); p.dot(12, 5, GREEN[1]); p.dot(7, 5, GREEN[1]); p.line(7, 1, 7, 2, GREEN[1])
    p = new('blueberry'); pal = ramp((74, 98, 188))
    for x, y in ((5, 6), (11, 7), (7, 11.5)): p.blob(x, y, 3.3, 3.3, pal); p.dot(x, y, pal[0]); p.dot(x + 1, y, pal[0])
    p.leaf(8, 4, 13, 2, GREEN, 1.2)
    p = new('grape'); pal = ramp((126, 58, 158))
    for x, y in ((4, 6), (8, 5.4), (12, 6), (6, 9), (10, 9), (8, 12.4)): p.blob(x, y, 2.4, 2.4, pal)
    p.line(8, 0, 8, 3, STRAW[0]); p.leaf(8, 2, 13, 2, GREEN, 1.4)
    p = new('pineapple'); pal = ((138, 78, 14), (196, 124, 24), (236, 172, 46), (252, 218, 112)); p.blob(7.5, 10.4, 4.6, 5.2, pal)
    for y in range(6, 15):
        for x in range(4, 12):
            if p.im.getpixel((x, y))[3] and ((x + y) % 4 == 0 or (x - y) % 4 == 0): p.dot(x, y, pal[1])
    for x, y in ((3, 2), (5, 0), (7.5, 0), (10, 0), (12, 2)): p.line(7.5, 6, x, y, GREEN[1 if x in (3, 12) else 2])
    p.line(7, 5, 7, 1, GREEN[3])
    return made


SEEDS = {'tomato': (226, 196, 120), 'cabbage': (112, 78, 54), 'spinach': (150, 130, 84), 'corn': (244, 200, 52), 'cucumber': (236, 228, 196),
         'eggplant': (176, 134, 78), 'bell_pepper': (244, 222, 150), 'chili': (232, 170, 92)}


def seeds(name):
    p, pal, rnd = Pic(), ramp(SEEDS[name]), random.Random(name)
    spots = [(3, 4), (8, 2), (12, 5), (6, 7), (10, 9), (3, 10), (7, 12), (12, 13)]
    for x, y in spots:
        x += rnd.randrange(-1, 2)
        p.dot(x, y, pal[3]); p.dot(x + 1, y, pal[2]); p.dot(x, y + 1, pal[2]); p.dot(x + 1, y + 1, pal[1])
        if name in ('cabbage', 'spinach'): continue
        p.dot(x + 2, y + 1, pal[0]) if name != 'cucumber' else p.dot(x - 1, y + 1, pal[1])
    return p


# kind, leaves, fruit colour, ripe height
PLANTS = {
    'tomato': ('bush', GREEN, RED, 15), 'onion': ('tuft', GREEN, ramp((196, 118, 62)), 11), 'garlic': ('tuft', LIME, ramp((232, 224, 224)), 10),
    'cabbage': ('head', LIME, LIME, 8), 'spinach': ('head', DARK, DARK, 9), 'corn': ('corn', GREEN, ramp((244, 200, 52)), 16),
    'rice': ('tuft', LIME, STRAW, 14), 'beans': ('pole', GREEN, ramp((190, 226, 110)), 15), 'cucumber': ('pole', GREEN, ramp((44, 132, 60)), 14),
    'eggplant': ('bush', DARK, ramp((104, 48, 128)), 14), 'bell_pepper': ('bush', GREEN, ramp((244, 184, 34)), 13),
    'chili': ('bush', DARK, RED, 13), 'strawberry': ('low', GREEN, RED, 7), 'blueberry': ('bush', DARK, ramp((74, 98, 188)), 12),
    'grape': ('pole', GREEN, ramp((126, 58, 158)), 16), 'pineapple': ('crown', DARK, ((138, 78, 14), (196, 124, 24), (236, 172, 46), (252, 218, 112)), 14),
}


def plant(name, stage):
    kind, leaf, fruit, full = PLANTS[name]
    p, rnd = Pic(), random.Random(name + 'plant')
    h = max(3, round(full * (.3, .55, .82, 1)[stage]))
    top, ripe = 16 - h, stage == 3
    if kind in ('bush', 'pole'):
        if kind == 'pole' and stage:
            for x in (3, 12): p.line(x, 15, x, max(0, top - 1), STRAW[0]); p.dot(x, max(0, top - 1), STRAW[1])
            if stage > 1: p.line(3, 5, 12, 5, STRAW[0])
        p.line(7, 15, 7, top + 1, leaf[0]); p.line(8, 15, 8, top + 3, leaf[1])
        for i, y in enumerate(range(14, top, -2)):
            reach = min(7, 2 + stage * 1.4 + rnd.random() * 2) * (.6 + .4 * math.sin(math.pi * (16 - y) / h))
            for s in (-1, 1):
                p.leaf(7.5, y, 7.5 + s * reach, y - 1 - rnd.random() * 2, leaf, 1.2 + (stage > 1) * .5)
        if stage > 1:
            for i, (x, y) in enumerate(((3, .35), (11, .45), (6, .62), (12, .78), (3, .8), (9, .22))):
                y = top + h * y
                if not ripe: p.dot(x, y, LIME[3]); p.dot(x + 1, y, LIME[2]) if i < 4 else None
                elif name in ('tomato', 'bell_pepper', 'eggplant'):
                    if i < 5: p.blob(x + .5, y + .5, 1.8, 1.8 if name != 'eggplant' else 2.4, fruit); p.dot(x, y, fruit[3]); p.dot(x + 1, y, fruit[2])
                elif name in ('beans', 'cucumber'):
                    if i < 4:
                        long = 5 if name == 'beans' else 4
                        for dx, c in ((-1, 3), (0, 2), (1, 0)): p.line(x + dx, y, x + dx, y + long - (dx != 0), fruit[c])
                        p.dot(x, y - 1, (250, 226, 110))
                elif name == 'chili':
                    p.line(x, y, x, y + 3, fruit[2]); p.line(x + 1, y + 1, x + 1, y + 2, fruit[1]); p.dot(x, y, fruit[3])
                elif name == 'grape':
                    for dx, dy in ((0, 0), (1, 0), (2, 0), (0, 1), (1, 1), (1, 2)): p.dot(x - 1 + dx, y + dy, fruit[3 if (dx + dy) % 3 == 0 else 2 if dx else 1])
                else:
                    p.dot(x, y, fruit[3]); p.dot(x + 1, y, fruit[2]); p.dot(x, y + 1, fruit[2]); p.dot(x + 1, y + 1, fruit[0])
    elif kind == 'tuft':
        for x in (2, 5, 8, 11, 14):
            tall, lean = h - rnd.randrange(3), rnd.choice((-1, 0, 1))
            p.line(x, 15, x + lean, 16 - tall, leaf[2]); p.line(x + 1, 15, x + 1, 18 - tall, leaf[1])
            if stage > 1: p.dot(x + lean + (1 if x < 8 else -1), 16 - tall, leaf[3])
            if name == 'rice' and stage > 1:
                for i in range(5 if ripe else 3): p.dot(x + lean + (i & 1), 16 - tall + i, fruit[3 - (i & 1)] if ripe else LIME[3])
            elif ripe and name != 'rice':
                for dx, c in ((-1, 2), (0, 3), (1, 1)): p.dot(x + dx, 14, fruit[c]); p.dot(x + dx, 15, fruit[max(0, c - 1)])
                p.dot(x, 13, fruit[2])
    elif kind == 'head':
        for x in (3.5, 11.5):
            r = 1.4 + stage * .85
            for s in (-1, 1): p.leaf(x, 15, x + s * (r + 1), 15 - h * .7, leaf, 1.3 + stage * .2)
            if name == 'cabbage' and stage > 1: p.blob(x, 15.5 - r, r + .2, r + .2, fruit); p.line(x, 15, x, 15 - r, fruit[3])
            else: p.leaf(x, 15, x, 16 - h, leaf, 1.5); p.line(x, 15, x, 17 - h, LIME[2] if name == 'spinach' else leaf[3])
    elif kind == 'corn':
        for x in (7,): p.line(x, 15, x, top, leaf[1]); p.line(x + 1, 15, x + 1, top + 1, leaf[2])
        for i, y in enumerate(range(14, top + 1, -3)):
            s = 1 if i & 1 else -1
            p.leaf(7.5, y, 7.5 + s * (3 + stage * 1.2), y - 3, leaf, 1.1); p.leaf(7.5, y - 1, 7.5 - s * (2 + stage), y - 2, leaf, .8)
        if stage > 1:
            for dx in (-1, 0, 1, 2): p.line(7 + dx, top, 7 + dx * 1.6, max(0, top - 2), STRAW[2])
        if stage > 1:
            for x, y in ((10, 6), (4, 8)):
                p.blob(x, y + 1, 1.6, 2.9, fruit if ripe else LIME); p.line(x + 1, y + 1, x + 1, y + 4, leaf[2])
                if ripe: p.dot(x, y - 2, STRAW[0])
    elif kind == 'low':
        for x in (3, 8, 13):
            for s in (-1, 0, 1): p.leaf(x, 15, x + s * (1.4 + stage * .5), 16 - h + abs(s), leaf, 1.4)
            if stage == 2: p.dot(x - 1, 16 - h, (250, 250, 240)); p.dot(x + 1, 13, (250, 250, 240))
            if ripe:
                for dx, dy in ((-2, 11), (1, 12)): p.dot(x + dx, dy, fruit[3]); p.dot(x + dx + 1, dy, fruit[2]); p.dot(x + dx, dy + 1, fruit[2]); p.dot(x + dx + 1, dy + 1, fruit[1]); p.dot(x + dx, dy + 2, fruit[1])
    else:
        spread = 3 + stage * 1.5
        for s in (-1, -.6, .6, 1): p.leaf(7.5, 15, 7.5 + s * spread, 15 - (h if stage < 2 else 7) * (1.25 - abs(s) * .6), leaf, 1)
        if stage < 2: p.leaf(7.5, 15, 7.5, 16 - h, leaf, 1)
        else:
            q = fruit if ripe else GREEN; r = 3.1 if ripe else 2.3
            p.blob(7.5, 15 - 4 - r * .8, r, r * 1.25, q)
            for y in range(4, 14):
                for x in range(4, 12):
                    if ripe and p.im.getpixel((x, y))[:3] == q[2] and (x + y) % 3 == 0: p.dot(x, y, q[1])
            t = 15 - 4 - r * 2
            for dx in (-2, 0, 2): p.line(7.5, t, 7.5 + dx, max(0, t - 3), GREEN[3 if dx == 0 else 2])
    return p


WOOD = ((84, 56, 28), (122, 84, 44), (160, 116, 66), (196, 154, 98))
IRON = ((44, 46, 52), (74, 78, 86), (108, 114, 124), (164, 170, 180))
BRICK = ((86, 38, 30), (128, 62, 48), (160, 84, 64), (196, 120, 96))
CHINA = ((120, 118, 128), (176, 174, 184), (214, 212, 220), (244, 242, 248))
CRUST = ((112, 66, 22), (158, 100, 38), (202, 144, 66), (236, 190, 112))
CHEESE = ((168, 112, 14), (214, 158, 30), (246, 200, 62), (255, 232, 140))
MEAT = ((74, 34, 20), (112, 56, 32), (148, 82, 48), (186, 122, 80))
RAWMEAT = ((128, 30, 40), (180, 56, 62), (214, 92, 92), (244, 150, 144))
PASTA = ((158, 112, 40), (206, 162, 74), (238, 204, 116), (252, 232, 172))
DOUGH = ((158, 128, 88), (204, 178, 134), (232, 212, 174), (250, 238, 212))
WHITE = ((150, 150, 144), (204, 204, 196), (236, 236, 228), (255, 255, 250))
GOLD = ((150, 96, 16), (204, 144, 32), (240, 190, 60), (255, 228, 130))
SAUCE = ((110, 18, 12), (160, 32, 20), (200, 54, 32), (236, 104, 70))
PURPLE = ((48, 20, 66), (82, 36, 108), (120, 60, 150), (172, 112, 200))
BLUE = ((28, 38, 92), (46, 62, 140), (74, 96, 186), (130, 152, 226))
ORANGE = ((150, 70, 10), (204, 104, 22), (240, 144, 48), (255, 192, 110))


def scatter(p, box, colours, n, seed):
    """Small two-dot pieces on whatever is drawn already."""
    r = random.Random(seed)
    if not colours: return
    x0, y0, x1, y1 = (int(v) for v in box)
    for i in range(n):
        x, y, c = r.randint(x0, x1), r.randint(y0, y1), colours[i % len(colours)]
        if p.im.getpixel((x, y))[3]:
            p.dot(x, y, c[2]); p.dot(x + 1, y, c[1]) if p.im.getpixel((min(15, x + 1), y))[3] else None
            p.dot(x, y - 1, c[3]) if p.im.getpixel((x, max(0, y - 1)))[3] else None


def bowl(fill, bits=(), seed=1, dish=WOOD, heap=0):
    p = Pic()
    for y in range(8, 15):                                  # the bowl
        half = 7 - (y - 8) * .55 - (1.3 if y == 14 else 0)
        for x in range(16):
            if abs(x - 7.5) <= half: p.dot(x, y, dish[0] if y == 14 or abs(x - 7.5) > half - 1 else dish[1] if x > 9 else dish[2])
    p.blob(7.5, 8 - heap * .5, 6.4, 2.6 + heap, fill)
    for x in range(1, 15): p.dot(x, 8 + (1 if 3 < x < 12 else 0) + (1 if 5 < x < 10 else 0), dish[3])
    scatter(p, (3, 5 - heap, 12, 8), bits, 9, seed)
    return p


def plate(seed=0):
    p = Pic()
    p.blob(7.5, 11.5, 7.4, 3.2, CHINA); p.blob(7.5, 11, 5, 1.8, WHITE)
    return p


def glass(c, straw):
    p = Pic()
    for y in range(3, 15):
        half = 4 - (y - 3) * .1
        for x in range(16):
            d = abs(x - 7.5)
            if d <= half: p.dot(x, y, CHINA[1] if d > half - 1 or y == 14 else CHINA[3] if y < 5 else c[3] if y == 5 or x == 5 else c[1] if x > 9 else c[2])
    p.line(9, 5, 11, 0, straw[2]); p.line(10, 5, 12, 0, straw[1])
    return p


def bun(p, y, top):
    for j in range(4 if top else 2):
        half = (4.5, 6, 6.6, 6.8)[j] if top else (6.6, 5.6)[j]
        for x in range(16):
            if abs(x - 7.5) <= half: p.dot(x, y + j, CRUST[3] if top and j < 2 and x < 9 else CRUST[1] if x > 11 or (not top and j) else CRUST[2])
    if top:
        for x, j in ((5, 1), (8, 0), (10, 1), (7, 2), (3, 2), (12, 2)): p.dot(x, y + j, DOUGH[3])


def layer(p, y, pal, wave=0, half=6.8):
    for x in range(16):
        if abs(x - 7.5) <= half:
            p.dot(x, y, pal[3] if x < 6 else pal[2] if x < 11 else pal[1])
            if wave and x % 3 == wave - 1: p.dot(x, y + 1, pal[1])


def slice_(top, bits, seed):
    p = Pic()
    for y in range(3, 15):
        half = (15 - y) * .56
        for x in range(16):
            if abs(x - 7.5) <= half: p.dot(x, y, top[1] if abs(x - 7.5) > half - 1 else top[2] if (x + y) % 4 else top[3])
    for x in range(1, 15):
        p.dot(x, 1, CRUST[3] if 2 < x < 11 else CRUST[2]); p.dot(x, 2, CRUST[2] if x < 11 else CRUST[1]); p.dot(x, 3, CRUST[0 if x in (1, 14) else 1])
    scatter(p, (4, 5, 10, 11), bits, 8, seed)
    return p


def dishes():
    d = {}
    p = d['dough'] = Pic(); p.blob(7.5, 9, 6.2, 5, DOUGH); p.line(4, 8, 8, 6, DOUGH[3]); p.line(7, 11, 11, 10, DOUGH[1])
    p = d['pasta'] = Pic()
    for i in range(5): p.line(2 + i * 2, 13, 5 + i * 2, 2, PASTA[2 if i % 2 else 3]); p.line(3 + i * 2, 13, 6 + i * 2, 2, PASTA[1])
    for x in range(4, 13): p.dot(x, 8, SAUCE[1]); p.dot(x, 7, SAUCE[2])
    p = d['minced_meat'] = Pic(); p.blob(7.5, 9.5, 6.5, 4.6, RAWMEAT); scatter(p, (2, 5, 13, 13), (RAWMEAT, WHITE, RAWMEAT), 16, 4)
    p = d['cheese'] = Pic()
    for y in range(4, 14):
        for x in range(1, 15):
            if x >= 13 - (y - 4) * 3 or y > 8: p.dot(x, y, CHEESE[3] if y < 8 else CHEESE[1] if x > 12 or y == 13 else CHEESE[2])
    for x, y in ((4, 10), (5, 10), (4, 11), (9, 11), (10, 11), (8, 9), (11, 6)): p.dot(x, y, CHEESE[0])
    d['tomato_sauce'] = bowl(SAUCE, (RED, GREEN), 2, CHINA)
    d['pizza'] = d['pineapple_pizza'] = None
    d['pizza_slice'] = slice_(CHEESE, (SAUCE, RED, GREEN), 5)
    d['pineapple_slice'] = slice_(CHEESE, (GOLD, WHITE, SAUCE), 9)
    p = d['burger'] = Pic(); bun(p, 1, True); layer(p, 5, LIME, 1, 7.4); layer(p, 7, RED); layer(p, 8, CHEESE, 2, 7); layer(p, 9, MEAT); layer(p, 10, MEAT); layer(p, 11, MEAT[:1] * 4, 0, 6.4); bun(p, 12, False)
    p = d['veggie_burger'] = Pic(); bun(p, 1, True); layer(p, 5, LIME, 1, 7.4); layer(p, 7, LIME, 2, 7); layer(p, 8, PURPLE); layer(p, 9, GREEN); layer(p, 10, DARK); layer(p, 11, GREEN); bun(p, 12, False)
    p = d['fries'] = Pic()
    for i, x in enumerate((3, 5, 7, 9, 11)): p.line(x, 9, x + (i - 2) * .5, 1 + (i * 3) % 4, CHEESE[3]); p.line(x + 1, 9, x + 1 + (i - 2) * .5, 1 + (i * 3) % 4, CHEESE[1])
    for y in range(8, 15):
        for x in range(2, 14):
            if x >= 2 + (y - 8) // 3 and x < 14 - (y - 8) // 3: p.dot(x, y, RED[1] if x > 10 or y == 14 else RED[2] if y > 8 else RED[3])
    p = d['garlic_bread'] = Pic(); p.blob(7.5, 8, 7.2, 3.8, CRUST, -28)
    for i in range(4): p.line(3 + i * 3, 11 - i * 1.6, 5 + i * 3, 7 - i * 1.6, DOUGH[3]); p.dot(4 + i * 3, 10 - i * 1.6, GREEN[2])
    p = d['grilled_corn'] = Pic(); p.blob(8, 7.5, 3.4, 7, GOLD, 40)
    for y in range(16):
        for x in range(16):
            if p.im.getpixel((x, y))[3] and (x + y) % 3 == 0: p.dot(x, y, GOLD[1] if (x - y) % 4 else CRUST[0])
    p.line(1, 14, 4, 11, WOOD[1]); p.line(1, 13, 4, 10, WOOD[2])
    p = d['blueberry_pie'] = Pic(); p.blob(7.5, 9.5, 7.2, 4.6, CRUST); p.blob(7.5, 8.5, 5.4, 3, BLUE)
    for i in (-3, 0, 3): p.line(7.5 + i - 2, 6, 7.5 + i + 2, 11, CRUST[3]); p.line(7.5 + i + 2, 6, 7.5 + i - 2, 11, CRUST[2])
    p = d['stuffed_pepper'] = Pic(); p.blob(7.5, 10, 5.8, 5, RED); p.blob(7.5, 6, 4.8, 2.4, WHITE); scatter(p, (4, 5, 11, 7), (MEAT, GREEN), 6, 3); p.line(11, 3, 13, 1, GREEN[2]); p.line(10, 4, 12, 3, GREEN[1])
    p = d['fish_tacos'] = Pic()
    for y in range(4, 14):
        for x in range(16):
            r = ((x - 7.5) / 7) ** 2 + ((y - 13) / 9) ** 2
            if r <= 1: p.dot(x, y, GOLD[0] if r > .86 else GOLD[2] if (x * 3 + y) % 7 else GOLD[1])
    for x, c in zip(range(2, 14), (LIME, WHITE, LIME, RED, LIME, WHITE, LIME, WHITE, RED, LIME, WHITE, LIME)):
        y = 13 - 9 * math.sqrt(max(0, 1 - ((x - 7.5) / 7) ** 2)); p.dot(x, y, c[2]); p.dot(x, y - 1, c[3])
    p = d['roast_dinner'] = plate(); p.blob(6, 8, 4.4, 3.4, MEAT, -15); p.line(9, 6, 12, 3, WHITE[2]); p.dot(12, 2, WHITE[3]); p.dot(13, 3, WHITE[3]); p.blob(11.5, 9.5, 1.8, 1.5, GOLD); p.leaf(3, 12, 7, 12, ORANGE, 1); p.blob(9, 12, 1.4, 1.1, GOLD)
    p = d['spaghetti'] = plate(); p.blob(7.5, 9, 5.8, 3.6, PASTA)
    for i in range(6): p.line(3 + i * 1.6, 11, 4 + i * 1.6, 7, PASTA[1 if i % 2 else 3])
    p.blob(7.5, 7, 4.4, 2, SAUCE); p.blob(5, 5.8, 1.9, 1.7, MEAT); p.blob(9.6, 5.6, 1.9, 1.7, MEAT); p.blob(7.4, 3.9, 1.8, 1.6, MEAT); p.dot(8, 7, GREEN[3]); p.dot(3, 9, PASTA[3])
    p = d['mac_cheese'] = bowl(CHEESE, (), 1, CHINA, 1)
    for x, y in ((4, 6), (7, 5), (10, 6), (6, 8), (9, 8), (8, 3)): p.dot(x, y, PASTA[3]); p.dot(x + 1, y, PASTA[3]); p.dot(x, y + 1, CHEESE[1]); p.dot(x + 2, y + 1, CHEESE[0])
    d['tomato_soup'] = bowl(SAUCE, (WHITE, GREEN), 11)
    d['vegetable_soup'] = bowl(GOLD, (ORANGE, GREEN, WHITE), 12)
    d['stew'] = bowl(MEAT, (ORANGE, GOLD, MEAT, GREEN), 13)
    d['chili_con_carne'] = bowl(SAUCE, (MEAT, RED, WHITE, GREEN), 14, CHINA, .6)
    d['fried_rice'] = bowl(WHITE, (GOLD, GREEN, CHEESE, ORANGE), 15, CHINA, 1.2)
    d['risotto'] = bowl(DOUGH, (MEAT, WHITE, CRUST), 16, WOOD, 1)
    d['corn_chowder'] = bowl(PASTA, (GOLD, CHEESE, GREEN), 17)
    p = d['ratatouille'] = bowl(SAUCE, (), 1, CHINA, .4)
    for i, c in enumerate((PURPLE, RED, GREEN, PURPLE, GOLD, GREEN)): p.blob(3 + i * 1.8, 6 + (i % 2), 1.3, 1.5, c)
    p = d['noodle_soup'] = bowl(CRUST, (), 1)
    for i in range(4): p.line(3 + i * 2, 9, 5 + i * 2, 6, PASTA[3]); p.line(4 + i * 2, 9, 6 + i * 2, 6, PASTA[1])
    p.blob(10.5, 6.5, 1.9, 1.5, WHITE); p.dot(10, 6, CHEESE[2]); p.dot(11, 6, CHEESE[2]); p.leaf(2, 7, 6, 6, GREEN, 1); p.line(9, 4, 14, 0, WOOD[2]); p.line(7, 4, 12, 0, WOOD[1])
    d['grape_juice'] = glass(PURPLE, GREEN); d['pineapple_juice'] = glass(GOLD, RED)
    d['salad'] = bowl(GREEN, (RED, LIME, WHITE, LIME), 21, WOOD, 1.4)
    p = d['fruit_salad'] = bowl(RED, (), 1, CHINA, .8)
    for x, y, c in ((3.5, 6, RED), (6.5, 5, GOLD), (9.5, 5.4, BLUE), (12, 6.5, PURPLE), (5, 8, PURPLE), (8, 7.6, RED), (10.6, 8, GOLD)): p.blob(x, y, 1.6, 1.4, c)
    p = d['sushi'] = Pic()
    for x, y, c in ((4.5, 6, RAWMEAT), (11, 6.5, GREEN), (7.8, 11.5, ORANGE)): p.blob(x, y, 3.6, 3.4, ((14, 24, 18), (22, 36, 26), (34, 52, 38), (52, 74, 54))); p.blob(x, y - .4, 2.7, 2.4, WHITE); p.blob(x, y - .4, 1.2, 1.1, c)
    p = d['sandwich'] = Pic()
    for y in range(3, 14):
        half = (y - 2) * .62
        for x in range(16):
            if abs(x - 7.5) <= half: p.dot(x, y, CRUST[1] if y > 11 or abs(x - 7.5) > half - 1 else DOUGH[2])
    layer(p, 8, LIME, 0, 4.2); layer(p, 9, CHEESE, 1, 4.6); layer(p, 10, RED, 0, 5)
    return d


def cookbook():
    p = Pic()
    for y in range(1, 15):
        for x in range(2, 14):
            p.dot(x, y, SAUCE[0] if x == 2 or y == 14 else WHITE[2] if x == 13 and 1 < y < 14 or y == 13 and x > 3 else SAUCE[3] if y == 1 or x == 4 else SAUCE[2])
    p.blob(8.5, 6, 3, 2.4, WHITE); p.blob(8.5, 9, 2.4, 1.6, WHITE); p.line(6, 10, 11, 10, WHITE[1])
    return p


def full(f):
    p = Pic()
    for y in range(16):
        for x in range(16): p.dot(x, y, f(x, y))
    return p


def pictures():
    r = random.Random(7)
    grain = [[r.random() for _ in range(16)] for _ in range(16)]
    tone = lambda pal, x, y: pal[1] if grain[y][x] < .2 else pal[3] if grain[y][x] > .88 else pal[2]
    d = {}
    p = d['board_top'] = full(lambda x, y: WOOD[1] if y % 5 == 1 and grain[y][x] > .25 else tone(WOOD, x, y))
    p.line(3, 11, 9, 5, IRON[3]); p.line(4, 11, 10, 5, IRON[2]); p.line(4, 12, 10, 6, IRON[1]); p.line(10, 5, 12, 3, WOOD[0]); p.line(11, 5, 13, 3, MEAT[0])
    d['board_side'] = full(lambda x, y: WOOD[0] if y == 15 else WOOD[1] if y % 4 == 0 else tone(WOOD, x, y))
    def pot(x, y, inside):
        rim = min(x, y, 15 - x, 15 - y)
        return IRON[3] if rim == 2 else IRON[2] if rim < 2 else IRON[0] if rim == 3 and not inside else inside(x, y) if inside else IRON[1] if grain[y][x] > .3 else IRON[0]
    d['pot_top'] = full(lambda x, y: pot(x, y, None))
    bubble = {(5, 5), (6, 5), (10, 8), (10, 7), (6, 10), (7, 10), (11, 11), (8, 6)}
    d['pot_soup'] = full(lambda x, y: pot(x, y, lambda a, b: ORANGE[3] if (a, b) in bubble else ORANGE[1] if grain[b][a] < .3 else GOLD[2] if grain[b][a] > .85 else ORANGE[2]))
    d['pot_side'] = full(lambda x, y: IRON[3] if y in (6, 7) else IRON[0] if y > 13 else IRON[1] if x > 11 or grain[y][x] < .25 else IRON[2])
    def brick(x, y):
        row = y // 4
        return BRICK[0] if y % 4 == 3 or (x + row * 4) % 8 == 7 else BRICK[1] if grain[row][(x + row * 4) // 8 % 16] < .4 else BRICK[3] if y % 4 == 0 and grain[y][x] > .6 else BRICK[2]
    d['stove_side'] = full(brick)
    def ring(x, y):
        a = math.hypot(x - 7.5, y - 7.5)
        return IRON[1] if min(x, y, 15 - x, 15 - y) == 0 else SAUCE[3] if 4.4 < a < 5.6 else RED[2] if 2 < a < 3.1 else ORANGE[2] if 3.6 < a < 6.2 and grain[y][x] > .8 else IRON[0]
    d['stove_top'] = full(ring)
    def front(x, y):
        if 3 <= x <= 12 and 6 <= y <= 13:
            if x in (3, 12) or y in (6, 13): return IRON[1]
            flame = 13 - (3 + 3 * abs(math.sin(x * 1.9)))
            return GOLD[3] if y > flame + 2 else ORANGE[2] if y > flame else (28, 14, 12)
        return IRON[2] if y == 3 and x in (4, 5, 7, 8, 10, 11) else brick(x, y)
    d['stove_front'] = full(front)
    def pizza(x, y, bits):
        a = math.hypot(x - 7.5, y - 7.5)
        if min(x, y, 15 - x, 15 - y) <= 1: return CRUST[2] if grain[y][x] > .3 else CRUST[1]
        if x in (7, 8) and grain[y][x] > .55 or y in (7, 8) and grain[y][x] < .35: return CHEESE[0]
        for bx, by, c in bits:
            if abs(x - bx) + abs(y - by) <= 1: return c[3] if x < bx or y < by else c[1] if x > bx else c[2]
        return SAUCE[2] if grain[y][x] < .16 else CHEESE[3] if grain[y][x] > .75 else CHEESE[2]
    d['pizza_top'] = full(lambda x, y: pizza(x, y, ((4, 4, SAUCE), (11, 5, SAUCE), (5, 11, SAUCE), (11, 11, SAUCE), (8, 3, GREEN), (3, 8, GREEN), (12, 8, GREEN), (9, 13, GREEN))))
    d['pineapple_top'] = full(lambda x, y: pizza(x, y, ((4, 4, GOLD), (11, 4, WHITE), (4, 11, WHITE), (11, 11, GOLD), (8, 3, GOLD), (12, 8, GOLD), (5, 7, SAUCE), (9, 12, SAUCE))))
    d['crust'] = full(lambda x, y: CRUST[3] if y == 14 else CRUST[1] if grain[y][x] < .3 else CRUST[2])
    d.update(forge_art.blocks(full, grain))
    return d


def leaf_block(pal, seed, bits=()):
    """A leaf cube face: clumps, a few holes, and flowers or fruit hanging in it."""
    r = random.Random(seed); p = Pic()
    for y in range(16):
        for x in range(16):
            v = math.sin(x * .9 + seed) + math.cos(y * 1.1 - seed) + math.sin((x + y) * .7) + r.random() * 2 - 1
            if v < -2.1: continue
            p.dot(x, y, pal[0] if v < -1.1 else pal[1] if v < .3 else pal[2] if v < 1.7 else pal[3])
    for x, y, rx, ry, c in bits: p.blob(x, y, rx, ry, c)
    return p


def trees():
    yellow, pink = ramp((246, 214, 50)), ((186, 92, 124), (232, 148, 176), (250, 196, 214), (255, 236, 242))
    crimson = ramp((196, 24, 44))
    spots = ((4, 4), (11, 6), (6, 11), (13, 13))
    leaves = {'orange': GREEN, 'lemon': ramp((112, 168, 58)), 'banana': ramp((84, 160, 66)), 'cherry': DARK}
    petals = {'orange': WHITE, 'lemon': WHITE, 'banana': PURPLE, 'cherry': pink}
    bark = {'orange': WOOD, 'lemon': STRAW, 'banana': GREEN, 'cherry': MEAT}
    d, items = {}, {}
    for i, k in enumerate(leaves):
        pal = leaves[k]
        p = Pic(); p.line(7, 15, 7, 8, bark[k][1]); p.line(8, 15, 8, 9, bark[k][2])
        if k == 'banana':
            for x, y in ((1, 7), (3, 2), (12, 2), (14, 7)): p.leaf(7.5, 9, x, y, pal, 1.5)
        else:
            p.blob(7.5, 5.5, 5.4, 4.6, pal); p.blob(4, 8, 2.6, 2, pal); p.blob(11.5, 8, 2.6, 2, pal)
        for x, y in ((5, 4), (10, 6)): p.dot(x, y, petals[k][2]); p.dot(x + 1, y, petals[k][1])
        d[k + '_tree_0'] = p
        d[k + '_tree_1'] = leaf_block(pal, i + 3)
        d[k + '_tree_2'] = leaf_block(pal, i + 3, [(x, y, 1.6, 1.6, petals[k]) for x, y in spots] + [(9, 2, 1.1, 1.1, petals[k])])
        for x, y in spots: d[k + '_tree_2'].dot(x, y, GOLD[2])
        if k == 'orange': bits = [(x, y, 2.4, 2.4, ORANGE) for x, y in spots]
        elif k == 'lemon': bits = [(x, y, 1.9, 2.5, yellow) for x, y in spots]
        elif k == 'banana': bits = [(x + j * 1.7, y, 1.1, 2.9, yellow) for x, y in ((4, 5), (10, 11)) for j in (-1, 0, 1)]
        else: bits = [(x + j, y + 1, 1.5, 1.5, crimson) for x, y in spots for j in (-1.2, 1.4)]
        d[k + '_tree_3'] = leaf_block(pal, i + 3, bits)
    p = items['orange'] = Pic(); p.blob(7.5, 8.6, 6.2, 6, ORANGE); p.leaf(8, 3, 13, 1, GREEN, 1.3); p.dot(7, 3, GREEN[0]); p.dot(8, 2, GREEN[1])
    for x, y in ((6, 11), (10, 9), (9, 12), (4, 9)): p.dot(x, y, ORANGE[1])
    p = items['lemon'] = Pic(); p.blob(7.5, 8.5, 6.8, 4.6, yellow, -35); p.dot(13, 3, yellow[2]); p.dot(13, 4, yellow[1]); p.dot(2, 14, yellow[1]); p.leaf(9, 3, 13, 1, GREEN, 1)
    p = items['banana'] = Pic()
    for i in range(30):
        t = i / 29; x, y = 12.5 - 10.5 * t ** 1.7, 2 + 11.5 * math.sin(t * 1.55); w = 2.3 * math.sin(math.pi * min(1, .14 + t * .8)) + .3
        for j in range(-2, 3):
            if abs(j) <= w: p.dot(x + j * .5, y + j * .8, yellow[1] if j > 1 else yellow[2] if j > -1 else yellow[3])
    p.dot(12, 1, WOOD[0]); p.dot(13, 1, WOOD[1]); p.dot(12, 2, GREEN[2]); p.dot(2, 13, WOOD[0]); p.dot(1, 13, WOOD[0])
    p = items['cherry'] = Pic(); p.blob(4.6, 11, 3.6, 3.6, crimson); p.blob(11.2, 11.8, 3.4, 3.4, crimson)
    p.line(5, 8, 9, 1, GREEN[1]); p.line(11, 9, 9, 1, GREEN[2]); p.leaf(9, 2, 14, 3, GREEN, 1.4)
    return d, items


def more_dishes(d):
    yellow, pink = ramp((246, 214, 50)), ((186, 92, 124), (232, 148, 176), (250, 196, 214), (255, 236, 242))
    crimson = ramp((196, 24, 44))
    d['orange_juice'] = glass(ORANGE, WHITE); d['lemonade'] = glass(ramp((250, 236, 130)), GREEN)
    p = d['smoothie'] = glass(pink, PURPLE); p.blob(4.5, 3, 1.8, 1.7, RED)
    p = d['cherry_pie'] = Pic(); p.blob(7.5, 9.5, 7.2, 4.6, CRUST); p.blob(7.5, 8.5, 5.4, 3, crimson)
    for i in (-3, 0, 3): p.line(7.5 + i - 2, 6, 7.5 + i + 2, 11, CRUST[3]); p.line(7.5 + i + 2, 6, 7.5 + i - 2, 11, CRUST[2])
    p = d['banana_bread'] = Pic()
    for y in range(5, 14):
        for x in range(1, 15):
            top = 7 - 2.2 * math.sin(math.pi * (x - 1) / 13)
            if y >= top: p.dot(x, y, CRUST[0] if y == 13 or x == 14 else CRUST[3] if y < top + 1.2 else CRUST[1] if y < top + 2.4 else yellow[3] if x < 6 else CRUST[2])
    for x in (4, 8, 12): p.blob(x, 5.6, 1.5, 1.2, ramp((250, 232, 160)))
    p = d['lemon_fish'] = plate(); fish = ramp((214, 168, 120)); p.blob(6.8, 8.6, 5.2, 2.6, fish); p.line(12, 8, 14, 6, fish[1]); p.line(12, 9, 14, 11, fish[1]); p.dot(4, 8, fish[0])
    for x in (6, 9): p.blob(x, 7.4, 1.6, 1.4, yellow)
    p = d['orange_chicken'] = bowl(WHITE, (), 1, CHINA, .8)
    for x, y in ((4, 5.4), (7.5, 4.2), (11, 5.4), (6, 7), (9.5, 7)): p.blob(x, y, 1.9, 1.6, ORANGE)
    p.dot(7, 3, GREEN[3]); p.dot(10, 5, GREEN[3])
    p = d['banana_split'] = Pic()
    for y in range(10, 14):
        for x in range(16):
            if abs(x - 7.5) <= 7.5 - (y - 10) * 1.3: p.dot(x, y, CHINA[1] if y == 13 or x > 11 else CHINA[2])
    p.leaf(0, 9, 15, 9, yellow, 1.6)
    for x, c in ((3.6, WHITE), (7.6, pink), (11.6, MEAT)): p.blob(x, 6.6, 2.4, 2.4, c)
    p.blob(7.6, 2.8, 1.3, 1.3, crimson)


def tree_header(blocks, items):
    text = ['#pragma once', '// Made by tools/kitchen_art.py: tree << 2 | stage, then the fruit.']
    text += [f'#include "../include/icon_zerom_{n}.h"' for n in [*blocks, *items]]
    text += ['static const unsigned char *const TREE_ART[] = {'] + [f'    ZEROM_{n.upper()},' for n in blocks] + ['};']
    text += ['static const unsigned char *const FRUIT_ART[] = {'] + [f'    ZEROM_{n.upper()},' for n in items] + ['};', '']
    (OUT.parent / 'src' / 'tree_art.h').write_text('\n'.join(text), encoding='utf8', newline='\n')


def main_dishes(sheet_name):
    items, blocks = dishes(), pictures()
    more_dishes(items)
    items.update(forge_art.items(Pic))
    tools = forge_art.tools(Pic)
    orchard, fruit = trees()
    tree_header(orchard, fruit)
    traits = forge_art.traits(Pic)
    armor = forge_art.armor(Pic)
    worn = forge_art.layers(lambda: Image.new('RGBA', (64, 32)))
    for n, im in worn.items(): im.save(OUT / f'zerom_{n}.png')
    row = [p.save(n)[1] for n, p in [*orchard.items(), *fruit.items()]] + [items[n].save(n)[1] for n in items if items[n]] + [cookbook().save('cookbook')[1]] + [p.save(n)[1] for n, p in [*tools.items(), *traits.items(), *armor.items()]] + [blocks[n].save('k_' + n)[1] for n in blocks]
    listing = (OUT.parent / 'src' / 'dishes.h').read_text(encoding='utf8')
    order = forge_art.order(listing)
    names = re.search(r'PICTURE_NAMES\[PICTURES\] = \{(.*?)\};', (OUT.parent / 'src' / 'pantry.h').read_text(encoding='utf8'), re.S).group(1)
    names = [n.strip(' "\n') for n in names.split(',')]
    assert sorted(order) == sorted(items) and sorted(names) == sorted(blocks), (set(order) ^ set(items), set(names) ^ set(blocks))
    text = ['#pragma once', '// Made by tools/kitchen_art.py: dishes in the order of dish::LIST, and the pictures of the kitchen block.']
    text += [f'#include "../include/icon_zerom_{n}.h"' for n in [*(n for n in order if items[n]), 'cookbook', *('k_' + n for n in names), *tools, *traits, *armor, *worn]]
    text += ['static const unsigned char *const DISH_ART[] = {'] + [f'    ZEROM_{n.upper()},' if items[n] else '    nullptr,' for n in order] + ['};']
    text += ['static const unsigned char *const COOKBOOK_ART = ZEROM_COOKBOOK;', 'static const unsigned char *const PICTURE_ART[] = {']
    text += [f'    ZEROM_K_{n.upper()},' for n in names] + ['};', 'static const unsigned char *const TOOL_ART[][6] = {']
    text += [f'    {{ZEROM_{m.upper()}_PICKAXE,ZEROM_{m.upper()}_SWORD,ZEROM_{m.upper()}_HAMMER,nullptr,ZEROM_{m.upper()}_AXE,ZEROM_{m.upper()}_SHOVEL}},' for m in forge_art.METAL] + ['};', 'static const unsigned char *const TRAIT_ART[] = {'] + [f'    ZEROM_{n.upper()},' for n in traits]
    text += ['};', 'static const unsigned char *const ARMOR_ART[][4] = {']
    text += [f'    {{ZEROM_{m.upper()}_HELMET,ZEROM_{m.upper()}_CHESTPLATE,ZEROM_{m.upper()}_LEGGINGS,ZEROM_{m.upper()}_BOOTS}},' for m in forge_art.PLATED] + ['};', '']
    (OUT.parent / 'src' / 'dish_art.h').write_text('\n'.join(text), encoding='utf8', newline='\n')
    if sheet_name:
        z = 6
        sheet = Image.new('RGBA', (10 * 17 * z, (len(row) + 9) // 10 * 17 * z), (92, 100, 112, 255))
        for i, im in enumerate(row):
            big = im.resize((16 * z, 16 * z), Image.NEAREST); sheet.paste(big, (i % 10 * 17 * z, i // 10 * 17 * z), big)
        sheet.save(sheet_name)
    print(f'{len(row)} dish and block pictures')


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    rows = []
    for name, pic in produce().items():
        row = [pic.save(name)[1]]
        row.append(seeds(name).save(name + '_seeds')[1] if name in SEEDS else Image.new('RGBA', (16, 16)))
        row += [plant(name, s).save(f'{name}_{s}')[1] for s in range(4)]
        rows.append(row)
    names = list(PLANTS)
    seed = lambda n: f'ZEROM_{n.upper()}_SEEDS' if n in SEEDS else 'nullptr'
    index = ['#pragma once', '// Made by tools/kitchen_art.py: every crop picture, in the order of farm::LIST.']
    index += [f'#include "../include/icon_zerom_{n}{t}.h"' for n in names for t in ['', *(f'_{s}' for s in range(4)), *(['_seeds'] if n in SEEDS else [])]]
    index += ['static const unsigned char *const ITEM_ART[][2] = {'] + [f'    {{ZEROM_{n.upper()},{seed(n)}}},' for n in names] + ['};']
    index += ['static const unsigned char *const PLANT_ART[][4] = {']
    index += ['    {' + ','.join(f'ZEROM_{n.upper()}_{s}' for s in range(4)) + '},' for n in names] + ['};', '']
    (OUT.parent / 'src' / 'crop_art.h').write_text('\n'.join(index), encoding='utf8', newline='\n')
    if len(sys.argv) > 1:
        z = 5
        sheet = Image.new('RGBA', (2 * (6 * 17 * z + 20), 8 * 17 * z), (92, 100, 112, 255))
        for i, row in enumerate(rows):
            for j, im in enumerate(row):
                big = im.resize((16 * z, 16 * z), Image.NEAREST)
                sheet.paste(big, ((i // 8) * (6 * 17 * z + 20) + j * 17 * z, i % 8 * 17 * z), big)
        sheet.save(sys.argv[1])
    print(f'{len(rows)} crops drawn into {OUT.name}')
    main_dishes(sys.argv[2] if len(sys.argv) > 2 else None)


if __name__ == '__main__':
    main()
