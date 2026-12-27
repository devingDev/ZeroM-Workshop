"""The Fission Reactor as one machine: its 40 tiles and the picture of it in the journal. Our own art.

python tools/reactor_art.py [sheet.png]   the optional sheet shows everything enlarged
Writes MekanismMod/assets/zerom_core_*.png (numbers as in common/include/reactor_shell.h) and ZeroM-base/src/core_scene.inc.
Then: dev build.
"""
import math
import random
import sys
from PIL import Image, ImageDraw
from oven_art import OUT, cube, scene, slab, tint

HULL, STEEL, DARK, YELLOW, BLACK = (66, 74, 86), (150, 160, 174), (34, 39, 48), (236, 184, 44), (28, 27, 30)
RODS = (13, 20, 27, 34)


def hull(w, h, seed):
    im, rnd = Image.new('RGBA', (w, h)), random.Random(seed)
    for y in range(h):
        for x in range(w): im.putpixel((x, y), tint(HULL, rnd.uniform(.94, 1.05)))
    return im


def hazard(im, x0, y0, x1, y1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            im.putpixel((x, y), tint(YELLOW if (x + y) // 4 % 2 else BLACK, 1.12 if y == y0 else .8 if y == y1 else 1))


def glass(im, x0, y0, x1, y1, lit):
    """A window with fuel rods behind it. Lit: the blue light of a running core."""
    d, rnd = ImageDraw.Draw(im), random.Random(4)
    d.rectangle((x0 - 2, y0 - 2, x1 + 2, y1 + 2), fill=tint(DARK, .8))
    d.line((x0 - 2, y0 - 2, x1 + 2, y0 - 2), fill=tint(STEEL, 1.1))
    d.line((x0 - 2, y0 - 2, x0 - 2, y1 + 2), fill=tint(STEEL, .95))
    d.line((x0 - 2, y1 + 2, x1 + 2, y1 + 2), fill=tint(STEEL, .5))
    d.line((x1 + 2, y0 - 2, x1 + 2, y1 + 2), fill=tint(STEEL, .55))
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            near = min(abs(x - r) for r in RODS)
            if lit:
                f = max(0, 1 - near / 4.5) * .75 + .25 + rnd.uniform(-.05, .05)
                c = (int(20 + 150 * f * f), int(96 + 150 * f), int(176 + 79 * f))
                if near <= 1: c = (236, 254, 255) if near == 0 else (150, 240, 255)
                if near <= 1 and (y - y0) % 7 == 6: c = (70, 176, 226)
            else:
                c = tuple(int(v * rnd.uniform(.93, 1.07)) for v in (20, 38, 54))
                if near <= 1: c = (92, 108, 120) if near == 0 else (58, 72, 84)
                if near <= 1 and (y - y0) % 7 == 6: c = (32, 44, 54)
                if (x + y) % 23 in (0, 1) and near > 1: c = (44, 70, 90)
            im.putpixel((x, y), c + (255,))


def frame(im):
    h = im.height
    for x in range(0, 48, 8): slab(im, x, 0, x + 7, 5, STEEL, x)                      # the ledge on top
    for y in range(6, h - 6, 8):                                                      # corner posts with a bolt each
        for x in (0, 43):
            slab(im, x, y, x + 4, min(y + 7, h - 7), STEEL, x + y)
            im.putpixel((x + 2, min(y + 3, h - 8)), tint(DARK, 1))
    for x in range(0, 48, 8): slab(im, x, h - 6, x + 7, h - 1, tint(STEEL, .66)[:3], x + 3)
    for x in range(5, 43): im.putpixel((x, 6), tint(DARK, .8))


def side(lit, front):
    im = hull(48, 64, 11)
    d = ImageDraw.Draw(im)
    frame(im)
    for x in range(9, 40, 5): d.rectangle((x, 9, x + 2, 12), fill=tint(DARK, .7)); d.line((x, 13, x + 2, 13), fill=tint(HULL, 1.4))     # air slots
    hazard(im, 5, 52, 42, 56)
    if not front:
        glass(im, 9, 18, 38, 46, lit)
        d.rectangle((7, 31, 40, 32), fill=tint(STEEL, .8)); d.line((7, 33, 40, 33), fill=tint(DARK, .6))
        return im
    glass(im, 9, 18, 38, 28, lit)
    slab(im, 6, 32, 41, 50, tint(HULL, 1.25)[:3], 2)                                  # the desk
    d.rectangle((16, 34, 31, 47), fill=tint(DARK, .55), outline=tint(STEEL, .9))      # its screen, on the reactor block
    ink = (112, 240, 150, 255) if lit else (240, 176, 60, 255)
    cx, cy = 23.5, 40.5
    for y in range(35, 47):                                                           # the sign for radiation
        for x in range(17, 31):
            r, a = math.hypot(x - cx, y - cy), (math.degrees(math.atan2(cy - y, x - cx)) - 30) % 120
            if r <= 1.3 or (2.3 < r <= 5.8 and not 32 <= a <= 88): im.putpixel((x, y), ink)
    for i in range(3):                                                                # dials left, bars right
        y = 35 + i * 5
        d.ellipse((8, y, 12, y + 4), fill=tint(DARK, .8), outline=tint(STEEL, 1.1))
        im.putpixel((10 + (i == 1 if lit else 0), y + 1), (255, 96, 70, 255)); im.putpixel((10, y + 2), (255, 96, 70, 255))
        d.rectangle((34, y, 39, y + 2), fill=tint(DARK, .6))
        n = (5, 3, 4)[i] if lit else 1
        d.rectangle((34, y, 34 + n, y + 2), fill=((90, 214, 255), (112, 240, 150), (255, 206, 84))[i] + (255,) if lit else (90, 84, 70, 255))
    return im


def top(lit):
    im = hull(48, 48, 12)
    d = ImageDraw.Draw(im)
    for i in range(0, 48, 8):
        for box in ((i, 0, i + 7, 4), (i, 43, i + 7, 47), (0, i, 4, i + 7), (43, i, 47, i + 7)): slab(im, *box, STEEL, i + box[1])
    hazard(im, 7, 7, 40, 9); hazard(im, 7, 38, 40, 40); hazard(im, 7, 10, 9, 37); hazard(im, 38, 10, 40, 37)
    d.ellipse((11, 11, 36, 36), fill=tint(DARK, 1), outline=tint(STEEL, 1.1))
    d.ellipse((13, 13, 34, 34), fill=tint(HULL, 1.3), outline=tint(DARK, .8))
    for k in range(8):
        a = math.pi * (k + .5) / 4
        x, y = round(23.5 + 9.2 * math.cos(a)), round(23.5 + 9.2 * math.sin(a))
        im.putpixel((x, y), tint(STEEL, 1.4))
    for y in range(16, 32):
        for x in range(16, 32):
            r = math.hypot(x - 23.5, y - 23.5)
            if r > 7.4: continue
            if r > 6: c = tint(STEEL, .9 if x + y > 47 else 1.2)
            elif lit: c = (int(60 + 190 * (1 - r / 6)), int(190 + 64 * (1 - r / 6)), 255, 255)
            else: c = tint((24, 44, 60), 1.5 if (x + y) % 9 == 0 else 1)
            if r <= 6 and (x in (23, 24)) != (y in (23, 24)): c = tint(DARK, 1.2)
            im.putpixel((x, y), c)
    return im


def main():
    walls = [side(lit, False) for lit in (False, True)]
    fronts = [side(lit, True) for lit in (False, True)]
    roofs = [top(lit) for lit in (False, True)]
    cut = lambda im, rows, cols=(0, 1, 2): [im.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16)) for r in rows for c in cols]
    tiles = cut(walls[0], range(4)) + cut(walls[1], (1, 2)) + cut(fronts[0], (1, 2)) + cut(fronts[1], (1, 2)) + cut(roofs[0], range(3)) + cut(roofs[1], (1,), (1,))
    assert len(tiles) == 40
    for i, im in enumerate(tiles): im.save(OUT / f'zerom_core_{i:02d}.png')
    picture = cube(fronts[1], walls[1], roofs[1], 30)
    scene(picture, 'core', 'Fission Reactor', 'reactor_art.py')
    if len(sys.argv) > 1:
        sheet, x = Image.new('RGBA', (1190, 560), (60, 90, 120, 255)), 6
        for im in (*walls, *fronts, *roofs): sheet.paste(im.resize((im.width * 4, im.height * 4), 0), (x, 6)); x += 197
        big = picture.resize((picture.width * 3, picture.height * 3), 0)
        sheet.paste(big, (6, 270), big)
        sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
