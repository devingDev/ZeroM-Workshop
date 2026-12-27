"""The big Coke Oven: its 22 tiles, the bricks, the compact oven and the picture of it in the journal. Our own art.

python tools/oven_art.py [sheet.png]   the optional sheet shows everything enlarged
Writes MekanismMod/assets/zerom_oven_*.png (numbers as in common/include/coke_oven.h), zerom_mek_ore_pink.png,
zerom_workshop_white.png, zerom_coke_oven.png and ZeroM-base/src/oven_scene.inc. Then: python tools/journal_art.py, dev build.
"""
import math
import random
import sys
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'MekanismMod' / 'assets'
MORTAR, BRICKS = (45, 33, 31), [(134, 70, 50), (120, 60, 45), (146, 80, 56), (108, 53, 42), (128, 66, 52)]
STONE, IRON, TITAN = (112, 104, 100), (62, 66, 74), (150, 184, 206)


def tint(c, f): return tuple(max(0, min(255, int(v * f))) for v in c) + (255,)


def bricks(w, h, seed, dark=1.0):
    """Courses of 4 pixels, 8 wide, half a brick apart. Tiles seamlessly in 16."""
    im, rnd = Image.new('RGBA', (w, h), tint(MORTAR, dark)), random.Random(seed)
    for row in range(h // 4):
        for x in range(-4 if row % 2 else 0, w, 8):
            c = rnd.choice(BRICKS)
            for px in range(7):
                for py in range(3):
                    if 0 <= x + px < w:
                        f = 1.22 if py == 0 else .82 if py == 2 or px == 6 else 1
                        im.putpixel((x + px, row * 4 + py), tint(c, f * dark * rnd.uniform(.95, 1.05)))
    return im


def slab(im, x0, y0, x1, y1, color, seed=1):
    """A dressed block: light above and left, dark below and right."""
    rnd = random.Random(seed * 977 + x0 * 31 + y0)
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            f = 1.3 if y == y0 or x == x0 else .62 if y == y1 or x == x1 else rnd.uniform(.92, 1.06)
            im.putpixel((x, y), tint(color, f))


def side():
    im = bricks(48, 48, 5)
    for y in range(6, 42, 6):                                        # corner stones, long and short in turn
        w = 7 if y // 6 % 2 else 5
        slab(im, 0, y, w - 1, y + 5, STONE, y)
        slab(im, 48 - w, y, 47, y + 5, STONE, y + 1)
    for x in range(0, 48, 8):                                        # the ledge on top and the foot
        slab(im, x, 0, x + 7, 3, STONE, x)
        slab(im, x, 42, x + 7, 47, tint(STONE, .78)[:3], x + 9)
    for x in range(48):
        im.putpixel((x, 4), tint(IRON, 1.25))
        im.putpixel((x, 5), tint(IRON, .6))
    return im


def front(lit):
    """The mouth: an arch of stone in the middle column, 16 wide, over the two lower tiles."""
    im, d = side(), None
    rnd, cx, top = random.Random(9), 23.5, 25.5
    for y in range(15, 48):
        for x in range(16, 32):
            r = math.hypot(x - cx, min(0, y - top)) if y < top else abs(x - cx)
            if r > 8: continue
            if y >= 45: im.putpixel((x, y), tint(STONE, 1.25 if y == 45 else .7)); continue
            if r > 5.4:
                joint = (int(math.degrees(math.atan2(y - top, x - cx))) % 36 < 6) if y < top else y % 5 == 0
                im.putpixel((x, y), tint(STONE, .6 if joint else 1.35 if r > 7.2 else 1.12))
            elif lit:
                heat = (y - 18) / 27 + rnd.uniform(-.12, .12) + .16 * math.sin(x * 2.1)
                c = (255, 238, 150) if heat > .95 else (255, 186, 60) if heat > .74 else (247, 112, 30) if heat > .5 else (176, 52, 22) if heat > .28 else (84, 26, 20)
                im.putpixel((x, y), c + (255,))
            else:
                im.putpixel((x, y), tint((30, 22, 24), 1.5 - (y - 16) / 40 + rnd.uniform(-.1, .1)))
    if not lit:                                                      # coals behind the bars
        for x in range(18, 30):
            for y in range(40 - (x * 7 % 3), 45): im.putpixel((x, y), tint((46, 40, 46), rnd.uniform(.7, 1.5)))
    for x in (20, 23, 26):                                           # the grate
        for y in range(22, 45):
            im.putpixel((x, y), tint(IRON, .75 if lit else 1.35))
    for x in range(18, 30): im.putpixel((x, 34), tint(IRON, .9 if lit else 1.5))
    return im


def top():
    im = bricks(48, 48, 8, .92)
    for i in range(0, 48, 8):
        for box in ((i, 0, i + 7, 4), (i, 43, i + 7, 47), (0, i, 4, i + 7), (43, i, 47, i + 7)): slab(im, *box, STONE, i + box[1])
    slab(im, 15, 15, 32, 32, IRON, 3)                                # the vent
    for y in range(18, 30):
        for x in range(18, 30): im.putpixel((x, y), tint((26, 20, 22), 1 if (x + y) % 5 else 1.8))
    for k in (21, 26):
        for i in range(18, 30): im.putpixel((k, i), tint(IRON, 1.5)); im.putpixel((i, k), tint(IRON, 1.2))
    for x, y in ((16, 16), (31, 16), (16, 31), (31, 31)): im.putpixel((x, y), tint(IRON, 2))
    return im


def small(lit=True):
    """A legible 16-pixel arch, stone frame and fire for small journal cards."""
    palette = dict(k='#241b21', s='#65545a', a='#a69384', h='#d6c6a9',
                   b='#8c3d2c', r='#bb5938', m='#522933', y='#ffcd4c',
                   w='#fffaad', f='#ff7627', e='#b92d1e')
    rows = (
        'kkkkkkkkkkkkkkkk',
        'kahhahhahhahhaak',
        'kasssssssssssssk',
        'ksmrrrmrrrmrrmsk',
        'karmmmmaammmmrbk',
        'ksmbbaahhaabbmsk',
        'karmaskkkksamark',
        'ksmsakkkkkkasmsk',
        'karhkkekkkkshrbk',
        'ksmakffkkekasmsk',
        'karmkyfefefmsrbk',
        'ksmakyyffyfakmsk',
        'karakwyfyyfaskbk',
        'ksmawywywyyamssk',
        'kaaaaaaaaaaaaask',
        'kkkkkkkkkkkkkkkk')
    assert all(len(row) == 16 for row in rows)
    icon = Image.new('RGBA', (16, 16))
    pen = ImageDraw.Draw(icon)
    for y, row in enumerate(rows):
        for x, pixel in enumerate(row):
            pen.point((x, y), fill=palette['k' if not lit and pixel in 'eywf' else pixel])
    return icon


def compact():
    im = bricks(16, 16, 5)
    for x, y in ((0, 0), (12, 0), (0, 12), (12, 12)): slab(im, x, y, x + 3, y + 3, TITAN, x + y)
    for i in range(4, 12):
        im.putpixel((i, 0), tint(TITAN, .9)); im.putpixel((i, 15), tint(TITAN, .6))
        im.putpixel((0, i), tint(TITAN, .9)); im.putpixel((15, i), tint(TITAN, .6))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((3, 3, 12, 14), radius=3, fill='#141015', outline=tint(TITAN, 1))
    for x, y in ((4, 10), (6, 8), (8, 11), (10, 7)):
        d.rectangle((x, y, x + 1, 12), fill='#fa5824')
        d.line((x, y + 2, x, 12), fill='#ffcb46')
    return im


def shell():
    im = bricks(16, 16, 5)
    for x, y in ((0, 0), (12, 0), (0, 12), (12, 12)): slab(im, x, y, x + 3, y + 3, TITAN, x + y)
    return im


def cube(left, right, up, edge, zoom=6):
    """The three faces as one looks down on a corner, drawn large and then made small."""
    e, tall = edge * zoom, 1.1 * left.height / left.width
    w, h = 2 * e, e + int(tall * e)
    im = Image.new('RGBA', (w, h + zoom))
    for y in range(h):
        for x in range(w):
            u, v = x / e, y / e                                      # 0..2 across
            a, b = (u + 2 * v - 1) / 2, (2 * v - u + 1) / 2          # on the top face
            if 0 <= a < 1 and 0 <= b < 1: im.putpixel((x, y), up.getpixel((int(a * 48), int(b * 48)))); continue
            if u < 1: s, t, face, f = u, (v - .5 - u / 2) / tall, left, .86
            else: s, t, face, f = u - 1, (v - 1 + (u - 1) / 2) / tall, right, .62
            if 0 <= t < 1: im.putpixel((x, y), tint(face.getpixel((int(s * 48), int(t * face.height)))[:3], f))
    return im.resize((w // zoom, h // zoom + 1), Image.BOX)


def scene(im, name='oven', what='Coke Oven', by='oven_art.py'):
    alpha = im.getchannel('A').point(lambda a: 255 if a > 110 else 0)
    flat = im.convert('RGB').quantize(47, method=Image.MEDIANCUT)
    colors = flat.getpalette()[:47 * 3]
    rows = [[flat.getpixel((x, y)) + 1 if alpha.getpixel((x, y)) else 0 for x in range(im.width)] for y in range(im.height)]
    text = [f'// Generated by tools/{by}: the finished {what} for its page in the journal. 0 is empty, the others are colours.',
            f'enum {{ {name.upper()}_SCENE_W = {im.width}, {name.upper()}_SCENE_H = {im.height} }};', f'static const uint32_t {name}SceneInk[] = {{0,'
            + ','.join(f'0xff{colors[i * 3 + 2]:02x}{colors[i * 3 + 1]:02x}{colors[i * 3]:02x}' for i in range(len(colors) // 3)) + '};',
            f'static const uint8_t {name}Scene[{name.upper()}_SCENE_H][{name.upper()}_SCENE_W] = {{'] + ['    {' + ','.join(map(str, r)) + '},' for r in rows] + ['};', '']
    (ROOT / 'ZeroM-base' / 'src' / f'{name}_scene.inc').write_text('\n'.join(text), encoding='utf-8', newline='\n')


def main():
    walls, cold, hot, roof = side(), front(False), front(True), top()
    tiles = [walls.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16)) for r in range(3) for c in range(3)]
    tiles += [roof.crop((c * 16, r * 16, c * 16 + 16, r * 16 + 16)) for r in range(3) for c in range(3)]
    tiles += [im.crop((16, r * 16, 32, r * 16 + 16)) for im in (cold, hot) for r in (1, 2)]
    files = {f'zerom_oven_{i:02d}': t for i, t in enumerate(tiles)}
    files.update(zerom_mek_ore_pink=bricks(16, 16, 5), zerom_coke_oven=small(), zerom_workshop_white=compact(), zerom_workshop_magenta=shell())
    for name, im in files.items(): im.save(OUT / (name + '.png'))
    picture = cube(hot, walls, roof, 34)
    scene(picture)
    if len(sys.argv) > 1:
        sheet, x = Image.new('RGBA', (980, 480), (60, 90, 120, 255)), 6
        for im, k in ((walls, 4), (cold, 4), (hot, 4), (roof, 4)): sheet.paste(im.resize((48 * k, 48 * k), 0), (x, 6)); x += 48 * k + 6
        x = 6
        for name in ('zerom_mek_ore_pink', 'zerom_coke_oven', 'zerom_workshop_white', 'zerom_workshop_magenta'):
            sheet.paste(files[name].resize((112, 112), 0), (x, 210)); x += 120
        big = picture.resize((picture.width * 3, picture.height * 3), 0)
        sheet.paste(big, (x, 210), big)
        sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
