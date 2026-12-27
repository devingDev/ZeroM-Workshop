"""Pictures for MekanismMod's machine screens (ui/*.png): run it after changing it, dev.cmd builds the screens.

  python MekanismMod/ui/make_ui_art.py
"""
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
BAR_W, BAR_H = 12, 76
EDGE_DARK, EDGE_LIGHT, BACK = (55, 55, 55, 255), (255, 255, 255, 255), (139, 139, 139, 255)   # the game's slots


def frame(img):
    """a sunken frame like the game's slots: dark top/left, white bottom/right"""
    w, h = img.size
    for x in range(w):
        img.putpixel((x, 0), EDGE_DARK)
        img.putpixel((x, h - 1), EDGE_LIGHT)
    for y in range(h):
        img.putpixel((0, y), EDGE_DARK)
        img.putpixel((w - 1, y), EDGE_LIGHT)


def energy_bar(full):
    img = Image.new('RGBA', (BAR_W, BAR_H), BACK)
    if full:   # Mekanism's red energy: lighter at the top, a light line on the left
        for y in range(1, BAR_H - 1):
            f = y / BAR_H
            c = (int(235 - 70 * f), int(40 - 20 * f), int(40 - 20 * f), 255)
            for x in range(1, BAR_W - 1):
                img.putpixel((x, y), (min(255, c[0] + 30), c[1] + 50, c[2] + 50, 255) if x == 2 else c)
    else:      # empty: dark lines every 8 pixels, a scale
        for y in range(1, BAR_H - 1):
            for x in range(1, BAR_W - 1):
                img.putpixel((x, y), (60, 60, 60, 255) if (BAR_H - 1 - y) % 8 == 0 else (90, 90, 90, 255))
    frame(img)
    return img


BOLT = [
    "......XXX",
    ".....XXX.",
    "....XXX..",
    "...XXX...",
    "..XXXXXX.",
    ".XXXXXX..",
    "....XXX..",
    "...XXX...",
    "..XXX....",
    "..XX.....",
    ".XX......",
    ".X.......",
]


def bolt():
    img = Image.new('RGBA', (len(BOLT[0]) + 2, len(BOLT) + 2), (0, 0, 0, 0))
    for y, row in enumerate(BOLT):
        for x, ch in enumerate(row):
            if ch == 'X':
                img.putpixel((x + 1, y + 1), (220, 30, 30, 255))
    # a dark outline so it reads on the grey panel
    out = img.copy()
    for y in range(img.size[1]):
        for x in range(img.size[0]):
            if img.getpixel((x, y))[3] == 0 and any(
                    0 <= x + dx < img.size[0] and 0 <= y + dy < img.size[1] and img.getpixel((x + dx, y + dy))[3]
                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                out.putpixel((x, y), (90, 10, 10, 255))
    return out


FUNNEL = ["XXXXXXXXXX", ".XXXXXXXX.", "..XXXXXX..", "...XXXX...", "....XX....", "....XX....", "....XX....",
          "....XX...."]


def funnel():
    """the pull filter's sign next to its slots"""
    img = Image.new('RGBA', (len(FUNNEL[0]), len(FUNNEL)), (0, 0, 0, 0))
    for y, row in enumerate(FUNNEL):
        for x, ch in enumerate(row):
            if ch == 'X':
                img.putpixel((x, y), (70, 70, 78, 255))
    return img


def gauge_art():
    """Small inset horizontal glass tubes. The 4J filler reveals the on texture from the left."""
    palette = {'off': (72, 77, 82), 'W': (34, 106, 215), 'H': (20, 187, 196),
               'O': (241, 184, 58), 'E': (73, 177, 97), 'C': (36, 39, 48),
               'R': (204, 46, 49), 'D': (42, 193, 173)}
    for kind, base in palette.items():
        img = Image.new('RGBA', (100, 12), BACK)
        for y, light in enumerate((9, 44, 15, 0, 0, 0, -5, -11, -19, -29), 1):
            for x in range(1, 99):
                # The unobtrusive quarter marks stay visible over both the liquid and empty glass.
                mark = 64 if x % 25 == 0 and y >= 8 else 0
                value = (light // 3 if kind == 'off' else light) - mark
                img.putpixel((x, y), tuple(max(0, min(255, c + value)) for c in base) + (255,))
        frame(img)
        img.save(os.path.join(HERE, f'gauge_{kind}.png'))


def main():
    gauge_art()
    energy_bar(False).save(os.path.join(HERE, 'energy_off.png'))
    energy_bar(True).save(os.path.join(HERE, 'energy_on.png'))
    bolt().save(os.path.join(HERE, 'bolt.png'))
    funnel().save(os.path.join(HERE, 'funnel.png'))
    print('ok')


if __name__ == '__main__':
    main()
