"""Draws PipezMod's 16x16 block textures into ../assets (original pixel art, free to use).

  python make_textures.py

The block uses ColoredBlock's icon names: <iconName>_<colour>, iconName = "zerom_pipe", so data 0 is
zerom_pipe_white, data 1 zerom_pipe_orange, 2 magenta, 3 light_blue, 4 yellow, 5 lime, 6 pink,
7 gray (Sink), 8 silver (storage controller), 9 cyan (storage cable), 10 purple (grid),
11 blue (importer), 12 brown (exporter), 13 green (disk drive), 14 red (Sink top), 15 black (Waystone, both halves).
dev.cmd turns every assets/*.png into include/icon_*.h on the next build.
"""
import os

from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets')


def shade(c, f):
    return tuple(max(0, min(255, int(v * f))) for v in c[:3]) + (255,)


def pipe_face(rim, body, ring, core, accent=None):
    """A full-block pipe face: riveted frame, a round pipe opening in the middle."""
    img = Image.new('RGBA', (16, 16), body)
    px = img.load()
    for i in range(16):   # frame: light top/left, dark bottom/right (bevel)
        px[i, 0] = px[0, i] = shade(rim, 1.25)
        px[i, 15] = px[15, i] = shade(rim, 0.6)
        if 0 < i < 15:
            px[i, 1] = px[1, i] = rim
            px[i, 14] = px[14, i] = shade(rim, 0.8)
    # body texture: faint diagonal brushed lines
    for y in range(2, 14):
        for x in range(2, 14):
            if (x + y) % 5 == 0:
                px[x, y] = shade(body, 1.08)
    for x, y in ((2, 2), (13, 2), (2, 13), (13, 13)):   # rivets
        px[x, y] = shade(rim, 1.4)
    # the opening: ring of radius ~4.5 around (7.5, 7.5), dark core inside
    for y in range(16):
        for x in range(16):
            d2 = (x - 7.5) ** 2 + (y - 7.5) ** 2
            if d2 <= 2.6 ** 2:
                px[x, y] = core
            elif d2 <= 3.6 ** 2:
                px[x, y] = shade(ring, 0.75 if (x + y) > 15 else 1.0)   # inner ring edge, lit top-left
            elif d2 <= 4.6 ** 2:
                px[x, y] = shade(ring, 1.2 if (x + y) < 15 else 0.85)
    if accent:   # extracting pipe: four arrow marks pointing outwards from the opening
        for x, y in ((7, 3), (8, 3), (7, 12), (8, 12), (3, 7), (3, 8), (12, 7), (12, 8)):
            px[x, y] = accent
        for x, y in ((6, 4), (9, 4), (6, 11), (9, 11), (4, 6), (4, 9), (11, 6), (11, 9)):
            px[x, y] = shade(accent, 0.8)
    return img


def conduits():
    # The centre eight texels form the shaft. A narrow end collar meets
    # the next block cleanly on both vertical and horizontal runs.
    materials = {'white':(141,159,170), 'orange':(221,123,42),
                 'magenta':(188,54,46), 'light_blue':(50,146,208),
                 'yellow':(179,106,204), 'lime':(42,193,169),
                 'pink':(225,101,148), 'cyan':(65,122,147)}
    for name, base in materials.items():
        img = Image.new('RGBA',(16,16))
        for x in range(16):
            for y in range(16):
                edge = min(x,y,15-x,15-y)
                if edge < 3:
                    color = [(31,40,52),(79,93,111),(45,57,68)][edge]
                else:
                    color = base
                factor = 1.12 if min(x,y) in (1,4) else .78 if max(x,y) in (11,14) else 1
                img.putpixel((x,y),shade(color,factor))
        yield 'zerom_pipe_'+name,img


def sink_faces():
    """Enamel sides with a water drop and a recessed basin viewed from above."""
    palette = {
        '#': '#f7fbf9', '.': '#dbe6e7', '-': '#c5d5da', '+': '#adbec6',
        '=': '#859ca9', 'x': '#506877', 'o': '#224d74', 'b': '#236da4',
        'w': '#318ec7', 't': '#51b3e3', 's': '#99e0f6',
    }

    def face(*rows):
        assert len(rows) == 16 and all(len(row) == 16 for row in rows)
        img = Image.new('RGBA', (16, 16))
        colors = {symbol: tuple(bytes.fromhex(rgb[1:])) + (255,) for symbol, rgb in palette.items()}
        img.putdata([colors[cell] for row in rows for cell in row])
        return img

    return {
        'zerom_pipe_gray': face(
            '.##############-',
            '#..............+',
            '++++++++++++++++',
            '.--------------+',
            '#......oo......+',
            '#......ob......+',
            '#.....otto.....+',
            '#....otstwo....+',
            '#...ot#ttwbo...+',
            '#...otsttwbo...+',
            '#...obttwwbo...+',
            '#....obbbbo....+',
            '#.....oooo.....+',
            '.--------------+',
            '-++++++++++++++=',
            '================',
        ),
        'zerom_pipe_red': face(
            '.##############-',
            '#...xxx==xxx...+',
            '#..=#-x#.x#-=..+',
            '#..+xxx#-xxx+..+',
            '#.=xxx.#-x===-.+',
            '#.xobb.#-xbbb=.+',
            '#.xbww=++xwww=.+',
            '#.xbwwbooowwt=.+',
            '#.xwttwwwwtts=.+',
            '#.xws#stttttt=.+',
            '#.xwsttttttst=.+',
            '#.xwttttts#tt=.+',
            '#.=wtttttttts-.+',
            '#.-=ssssssss-..+',
            '#..............+',
            '-++++++++++++++=',
        ),
    }


def backpack():
    """Leather backpack (items atlas): top loop, flap with a teal clasp, front pocket."""
    art = ['................',
           '......dddd......',
           '.....d....d.....',
           '...oooooooooo...',
           '..ohhhhhhhhhho..',
           '..ohllllllllmo..',
           '..ollllllllmmo..',
           '.oolllltcllmmoo.',
           'osoddddccddddoso',
           'osolllmccmllmoso',
           'osommmmmmmmmdoso',
           'osomddddddddmoso',
           'osomdhllllmdmoso',
           '.oomdllllmmdmoo.',
           '..omddddddddmo..',
           '...oooooooooo...']
    ink = {'.': (0, 0, 0, 0), 'o': (58, 34, 20, 255), 'd': (92, 56, 32, 255), 'm': (124, 78, 44, 255),
           'l': (152, 98, 56, 255), 'h': (184, 126, 76, 255), 's': (110, 68, 38, 255),
           't': (150, 255, 244, 255), 'c': (60, 190, 196, 255)}
    img = Image.new('RGBA', (16, 16))
    for y, row in enumerate(art):
        assert len(row) == 16, (y, row)
        for x, ch in enumerate(row):
            img.putpixel((x, y), ink[ch])
    return img


def wand():
    """Builder's Wand (items atlas): wooden stick, gold collars and a teal pearl."""
    art = ['................',
           '...........ooo..',
           '..........otcco.',
           '.........ogcccko',
           '.........oggckko',
           '........oyogkko.',
           '.......oygyogo..',
           '.......ogyooo...',
           '......osogo.....',
           '.....osmoo......',
           '....osmo........',
           '...osmo.........',
           '..oyyo..........',
           '.oygo...........',
           '.ogo............',
           '..o.............']
    ink = {'.': (0, 0, 0, 0), 'o': (48, 30, 20, 255), 's': (164, 116, 66, 255), 'm': (112, 74, 40, 255),
           'y': (255, 226, 104, 255), 'g': (222, 160, 44, 255), 't': (190, 255, 248, 255),
           'c': (78, 214, 210, 255), 'k': (34, 138, 150, 255)}
    img = Image.new('RGBA', (16, 16))
    for y, row in enumerate(art):
        assert len(row) == 16, (y, row)
        for x, ch in enumerate(row):
            img.putpixel((x, y), ink[ch])
    return img


def stone_wand():
    """Square stone cap, two ochre bindings and a short oak handle."""
    rows = ( '................',
             '..........oooo..',
             '.........ohhhho.',
             '........ohssshso',
             '........ohsssmso',
             '........osmssmmo',
             '.......owommmmo.',
             '......owawoogo..',
             '.....otawoo.....',
             '....otbwoo......',
             '...otboo........',
             '..otboo.........',
             '.owwoo..........',
             '.oaoo...........',
             '..oo............',
             '................')
    ink = {'.': (0, 0, 0, 0), 'o': (43, 36, 34, 255), 'h': (219, 224, 214, 255),
           's': (147, 155, 151, 255), 'm': (82, 91, 94, 255), 'g': (64, 71, 72, 255),
           'w': (245, 201, 117, 255), 'a': (173, 111, 54, 255),
           't': (170, 125, 76, 255), 'b': (104, 67, 39, 255)}
    img = Image.new('RGBA', (16, 16))
    assert len(rows) == 16 and all(len(row) == 16 for row in rows)
    img.putdata([ink[c] for row in rows for c in row])
    return img


def waystone():
    """Data 15 and its top half 14: a dressed stone pillar. The two halves share
    this sprite, so the glowing rune repeats and the line runs up to the tip."""
    rows = ('eeedddcggcdddeee', 'eedddcccccccddee', 'edddccbggbccddde', 'eddccbbbbbbccdde',
            'edccbbbggbbbccde', 'kkkkkkkkkkkkkkkk', 'edcbbaaggaabbcde', 'edcbagttttgabcde',
            'edcbgtaggatgbcde', 'edcbgtgttgtgbcde', 'edcbgtgttgtgbcde', 'edcbgtaggatgbcde',
            'edcbagttttgabcde', 'edcbbaaggaabbcde', 'kkkkkkkkkkkkkkkk', 'edccbbbggbbbccde')
    colors = {'a': (142, 148, 158), 'b': (126, 132, 143), 'c': (110, 116, 128), 'd': (95, 101, 113),
              'e': (80, 85, 97), 'k': (62, 67, 79), 'g': (52, 168, 176), 't': (138, 244, 236)}
    img = Image.new('RGBA', (16, 16))
    img.putdata([colors[c] + (255,) for row in rows for c in row])
    return img


def main():
    os.makedirs(OUT, exist_ok=True)
    steel = (120, 128, 136, 255)
    textures = {
        # data 0: item pipe (steel, glassy blue-grey opening)
        'zerom_pipe_white': pipe_face(rim=steel, body=(84, 90, 97, 255), ring=(170, 178, 186, 255),
                                      core=(28, 34, 42, 255)),
        'zerom_pipe_pink': pipe_face(rim=steel, body=(65, 57, 76, 255), ring=(235, 102, 150, 255),
                                     core=(53, 16, 36, 255), accent=(255, 204, 114, 255)),
        # data 1: extracting pipe (steel frame, orange ring + arrows)
        'zerom_pipe_orange': pipe_face(rim=steel, body=(84, 90, 97, 255), ring=(226, 132, 38, 255),
                                       core=(40, 22, 8, 255), accent=(250, 170, 60, 255)),
    }
    # data 8: storage controller (dark frame, glowing cyan core, status lights)
    ctrl = pipe_face(rim=(70, 76, 84, 255), body=(46, 50, 58, 255), ring=(90, 200, 220, 255), core=(160, 245, 255, 255))
    px = ctrl.load()
    for x, y, c in ((3, 3, (80, 230, 90, 255)), (12, 3, (80, 230, 90, 255)), (3, 12, (230, 180, 60, 255)),
                    (12, 12, (230, 70, 60, 255))):
        px[x, y] = c
    for y in range(6, 10):   # bright centre
        for x in range(6, 10):
            if (x - 7.5) ** 2 + (y - 7.5) ** 2 <= 2.2:
                px[x, y] = (230, 255, 255, 255)
    textures['zerom_pipe_silver'] = ctrl
    # data 9: storage cable (dark casing, cyan glass line through the middle)
    cable = Image.new('RGBA', (16, 16), (52, 56, 64, 255))
    px = cable.load()
    for i in range(16):
        px[i, 0] = px[0, i] = (96, 102, 110, 255)
        px[i, 15] = px[15, i] = (34, 36, 42, 255)
    for y in range(16):
        for x in range(16):
            d2 = (x - 7.5) ** 2 + (y - 7.5) ** 2
            if d2 <= 2.0 ** 2:
                px[x, y] = (170, 250, 255, 255)
            elif d2 <= 3.3 ** 2:
                px[x, y] = (70, 190, 210, 255)
            elif d2 <= 4.2 ** 2:
                px[x, y] = (30, 90, 105, 255)
    textures['zerom_pipe_cyan'] = cable

    def device(screen, arrow=None):
        """storage device face: dark frame, a screen or an arrow"""
        img = Image.new('RGBA', (16, 16), (46, 50, 58, 255))
        px = img.load()
        for i in range(16):
            px[i, 0] = px[0, i] = (96, 102, 110, 255)
            px[i, 15] = px[15, i] = (30, 32, 38, 255)
            if 0 < i < 15:
                px[i, 1] = px[1, i] = (70, 76, 84, 255)
                px[i, 14] = px[14, i] = (40, 44, 50, 255)
        if screen:   # 3x3 grid of cyan cells
            for cy in range(3):
                for cx in range(3):
                    for y in range(3):
                        for x in range(3):
                            v = 200 if (x, y) == (0, 0) else 150
                            px[3 + cx * 4 + x, 3 + cy * 4 + y] = (60, v, 230, 255)
        if arrow:    # 'in': arrow pointing to the centre (importer), 'out': away from it (exporter)
            col, dark = arrow[1], tuple(int(c * 0.6) for c in arrow[1][:3]) + (255,)
            for y in range(4, 12):
                px[7, y] = px[8, y] = col
            tip = range(3) if arrow[0] == 'out' else range(3)
            ty = 4 if arrow[0] == 'out' else 11
            step = 1 if arrow[0] == 'out' else -1
            for k in tip:
                for x in range(7 - k, 9 + k):
                    px[x, ty + step * k] = col
            for (x, y) in ((3, 3), (12, 3), (3, 12), (12, 12)):
                px[x, y] = dark
        return img

    textures['zerom_pipe_purple'] = device(screen=True)                              # data 10: grid
    textures['zerom_pipe_blue'] = device(False, ('in', (90, 200, 120, 255)))         # data 11: importer
    textures['zerom_pipe_brown'] = device(False, ('out', (230, 150, 60, 255)))       # data 12: exporter
    # data 13: disk drive (device frame, 3 rows of 2 disk bays with green lights)
    drive = device(False)
    px = drive.load()
    for row in range(3):
        for col in range(2):
            x0, y0 = 3 + col * 5, 3 + row * 4
            for y in range(y0, y0 + 3):
                for x in range(x0, x0 + 4):
                    px[x, y] = (24, 26, 30, 255) if y == y0 + 1 else (66, 72, 80, 255)
            px[x0 + 3, y0 + 1] = (90, 230, 100, 255) if (row + col) % 3 else (230, 180, 60, 255)
    textures['zerom_pipe_green'] = drive
    textures['zerom_pipe_black'] = waystone()
    # storage disks (items atlas): dark casing, coloured label by tier, metal shutter, status light
    for tier, col in (('1k', (200, 205, 210, 255)), ('4k', (235, 200, 60, 255)), ('16k', (90, 220, 230, 255)),
                      ('64k', (80, 210, 110, 255))):
        img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
        px = img.load()
        for y in range(1, 15):
            for x in range(2, 14):
                edge = x in (2, 13) or y in (1, 14)
                px[x, y] = (30, 32, 38, 255) if edge else (56, 60, 68, 255)
        for y in range(3, 7):          # label
            for x in range(4, 12):
                px[x, y] = col if y > 3 else shade(col, 1.25)
        for y in range(9, 13):         # shutter
            for x in range(6, 11):
                px[x, y] = (150, 156, 164, 255) if x != 8 else (110, 116, 124, 255)
        px[4, 12] = shade(col, 1.2)    # light
        textures['zerom_disk_' + tier] = img
    # wireless grid (items atlas): handheld terminal, grid screen, antenna
    img = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    px = img.load()
    for y in range(4, 16):
        for x in range(3, 12):
            edge = x in (3, 11) or y in (4, 15)
            px[x, y] = (28, 30, 36, 255) if edge else (60, 64, 74, 255)
    cells = [(90, 200, 230, 255), (70, 150, 200, 255), (110, 220, 160, 255)]
    for gy in range(3):                # 3x3 screen cells
        for gx in range(3):
            for y in range(6 + gy * 2, 7 + gy * 2):
                for x in range(5 + gx * 2, 6 + gx * 2):
                    px[x, y] = cells[(gx + gy) % 3]
    for y in range(5, 12):             # screen frame
        px[4, y] = px[10, y] = (20, 22, 26, 255)
    for x in range(4, 11):
        px[x, 5] = px[x, 11] = (20, 22, 26, 255)
    px[5, 13] = (200, 60, 60, 255)     # buttons
    px[7, 13] = px[9, 13] = (150, 156, 164, 255)
    for y in range(0, 4):              # antenna
        px[12, y] = (150, 156, 164, 255)
    px[12, 0] = (230, 80, 80, 255)
    px[11, 4] = (150, 156, 164, 255)
    textures['zerom_wireless_grid'] = img
    textures['zerom_backpack'] = backpack()
    textures['zerom_wand'] = wand()
    textures['zerom_wand_stone'] = stone_wand()
    textures.update(conduits())
    textures.update(sink_faces())
    for name, img in textures.items():
        path = os.path.join(OUT, name + '.png')
        img.save(path)
        print(path)


if __name__ == '__main__':
    main()
