"""The Big Smeltery: its 64 tiles, the bricks, the smeltery block and the picture of it in the journal. Our own art.

python tools/smeltery_art.py [sheet.png]   the optional sheet shows everything enlarged
Writes MekanismMod/assets/zerom_melt_*.png (numbers as in common/include/foundry_shell.h), zerom_mek_ore_blue.png,
zerom_workshop_red.png and ZeroM-base/src/pool_scene.inc. Then: python tools/journal_art.py, dev build.
"""
import math
import random
import re
import sys
from PIL import Image, ImageDraw
from oven_art import OUT, ROOT, cube, scene, slab, tint

SEAM, STONES = (30, 27, 33), [(82, 76, 84), (74, 69, 78), (90, 82, 88), (68, 63, 72), (79, 71, 76)]
FRAME, DARK = (128, 118, 112), (34, 30, 36)
METALS = [tuple(bytes.fromhex(c)) for c in re.findall(r'0x([0-9a-f]{6})', re.search(r'COLOR\[\] = \{([^}]*)\}', (ROOT / 'MekanismMod/src/melt.h').read_text(encoding='utf-8'))[1])]


def seared(w, h, seed, dark=1.0):
    """Bricks of 8 x 4, half a brick apart. Tiles seamlessly in 16."""
    im, rnd = Image.new('RGBA', (w, h), tint(SEAM, dark)), random.Random(seed)
    for row in range(h // 4):
        for x in range(-4 if row % 2 else 0, w, 8):
            c = rnd.choice(STONES)
            for px in range(7):
                for py in range(3):
                    if 0 <= x + px < w:
                        im.putpixel((x + px, row * 4 + py), tint(c, (1.25 if py == 0 else .8 if py == 2 or px == 6 else 1) * dark * rnd.uniform(.95, 1.05)))
    return im


def molten(c, x, y, top):
    """Light where it is hottest: a slow wave, brighter towards the surface."""
    f = .92 + .16 * math.sin(x * .55 + 1.7 * math.sin(y * .5)) + .1 * math.sin(y * .9 + x * .23) + (.2 if top else 0)
    if f > 1.12: return tuple(int(v + (255 - v) * min(.75, (f - 1.05) * 2.6)) for v in c) + (255,)
    return tint(c, max(.68, f))


def wall(metal, front=False):
    im = seared(48, 48, 21)
    for x in range(0, 48, 8):
        slab(im, x, 0, x + 7, 3, FRAME, x)
        slab(im, x, 43, x + 7, 47, tint(FRAME, .72)[:3], x + 5)
    for y in range(4, 43, 6):                                        # corner stones
        w = 6 if y // 6 % 2 else 4
        slab(im, 0, y, w - 1, min(y + 5, 42), FRAME, y)
        slab(im, 48 - w, y, 47, min(y + 5, 42), FRAME, y + 1)
    slab(im, 4, 16, 43, 31, FRAME, 3)
    for y in range(18, 30):
        for x in range(6, 42):
            if metal: c = molten(metal, x, y, y == 20) if y > 19 else tint(DARK, 1.5 if y == 18 else 1.2)
            else: c = tint((26, 24, 30), 2 if (x + y) % 17 in (0, 1) else 1.2 - (y - 18) / 40)
            im.putpixel((x, y), c)
    for x in (16, 31):                                               # bars, one on each seam
        for y in range(17, 31): im.putpixel((x, y), tint(FRAME, 1.15 if x == 16 else .7)); im.putpixel((x - 1 if x == 16 else x + 1, y), tint(FRAME, .85))
    if front: block(im, 16, 16, metal)
    return im


def block(im, x0, y0, metal):
    """The smeltery block: a round door with a spout."""
    slab(im, x0, y0, x0 + 15, y0 + 15, FRAME, 7)
    for y in range(16):
        for x in range(16):
            r = math.hypot(x - 7.5, y - 6.5)
            if r > 5.6: continue
            if r > 4.6: c = tint(DARK, 1.6 if x + y < 14 else .9)
            elif metal: c = molten(metal, x * 1.6, y * 1.6, r < 2.4)
            else: c = tint(DARK, 1 + (4.6 - r) / 9)
            im.putpixel((x0 + x, y0 + y), c)
    for y in range(12, 16):                                          # the spout
        for x in range(5, 11):
            edge = x in (5, 10)
            im.putpixel((x0 + x, y0 + y), tint(DARK, 1.7 if edge else .8) if edge or not metal else molten(metal, x, y, x in (7, 8)))
    for x, y in ((1, 1), (14, 1), (1, 14), (14, 14)): im.putpixel((x0 + x, y0 + y), tint(DARK, 1.2))


def roof(metal):
    im = seared(48, 48, 22, .95)
    for i in range(0, 48, 8):
        for box in ((i, 0, i + 7, 4), (i, 43, i + 7, 47), (0, i, 4, i + 7), (43, i, 47, i + 7)): slab(im, *box, FRAME, i + box[1])
    for y in range(16, 32):                                          # the opening is one tile, its rim lies around it
        for x in range(16, 32):
            if metal: c = molten(metal, x * 1.3, y * 1.3, False)
            else: c = tint((20, 18, 23), 1.6 if (x * 3 + y) % 11 == 0 else 1.05)
            if y == 16 or x == 16: c = tint(c[:3], .62)
            im.putpixel((x, y), c)
    for i in range(14, 34):
        for a, f in ((14, 1.3), (15, .9), (32, .9), (33, .62)):
            im.putpixel((i, a), tint(FRAME, f)); im.putpixel((a, i), tint(FRAME, f))
    return im


def main():
    cut = lambda im, cells: [im.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16)) for r, c in cells]
    nine, cold, top = [(r, c) for r in range(3) for c in range(3)], wall(None), roof(None)
    tiles = cut(cold, nine) + cut(top, nine) + cut(wall(None, True), [(1, 1)])
    for metal in METALS: tiles += cut(wall(metal), [(1, 0), (1, 1), (1, 2)]) + cut(roof(metal), [(1, 1)]) + cut(wall(metal, True), [(1, 1)])
    assert len(tiles) == 64
    files = {f'zerom_melt_{i:02d}': t for i, t in enumerate(tiles)}
    heart = Image.new('RGBA', (16, 16))
    block(heart, 0, 0, METALS[0])
    files.update(zerom_mek_ore_blue=seared(16, 16, 21), zerom_workshop_red=heart)
    for name, im in files.items(): im.save(OUT / (name + '.png'))
    front, side, up = wall(METALS[0], True), wall(METALS[0]), roof(METALS[0])
    picture = cube(front, side, up, 34)
    scene(picture, 'pool', 'Big Smeltery', 'smeltery_art.py')
    if len(sys.argv) > 1:
        sheet, x = Image.new('RGBA', (1190, 620), (60, 90, 120, 255)), 6
        for im in (cold, wall(None, True), top, front, side, up): sheet.paste(im.resize((192, 192), 0), (x, 6)); x += 197
        for i, m in enumerate(METALS): sheet.paste(wall(m).crop((0, 16, 48, 32)).resize((144, 48), 0), (340 + i % 4 * 150, 210 + i // 4 * 54)); sheet.paste(roof(m).resize((96, 96), 0), (340 + i % 8 * 100, 390 + i // 8 * 100))
        big = picture.resize((picture.width * 4, picture.height * 4), 0)
        sheet.paste(big, (6, 210), big)
        sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
