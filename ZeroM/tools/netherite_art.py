"""Workshop's original Netherite art. Build RGBA headers without game files.

The silhouettes are on a 16-pixel inventory grid. Use the same cool steel and
warm copper in the inventory and on the model. Armor faces follow the game's
64 x 32 UV layout. No game textures or locally extracted PNGs enter the build.
"""
from pathlib import Path
import tempfile

PALETTE = dict(zip('.01234567cogh', (
    '00000000', '17141f', '282332', '3b3547', '50465e', '6c607a',
    '918599', 'b7acbb', 'dfd9cf', '885047', 'd27845', 'ffbe68', '643c34')))


def grid(w=16, h=16, color='.'):
    return [[color] * w for _ in range(h)]


def stamp(a, x, y, rows):
    for j, row in enumerate(rows.split()):
        for i, c in enumerate(row):
            if c != '.':
                a[y+j][x+i] = c


def edge(a):
    # A one-pixel keyline keeps the item readable on sand and light menus.
    result = [r[:] for r in a]
    for y, row in enumerate(a):
        for x, cell in enumerate(row):
            if cell == '.':
                continue
            for i, j in ((x-1,y), (x+1,y), (x,y-1), (x,y+1)):
                if a[j][i] == '.':
                    result[j][i] = '0'
    return result


# Offsets are for the lit metal, before the keyline.
ICONS = {
    'ingot': (1, 4, """
        .......76544
        .....76655443
        ...7665554432
        .765554444322
        6555444432221
        45664322211c1
        34432221cc1
        .2211111
        ..110"""),
    'scrap': (2, 3, """
        .......5c
        ...c..64hc
        ..54h54c1
        .642cc21.5o
        5431h2..4c2
        3c11...541
        .10.5o421
        ..1432h1
        ...3c1"""),
    'sword': (2, 1, """
        ..........76
        .........754
        ........7543
        .......75431
        ......75431
        .....75431
        .4..75431
        .5275431
        ..5c331
        ...4go
        ....c543
        ......31"""),
    'shovel': (7, 1, """
        ....654
        ...75432
        ..754432
        .7544321
        6544321
        443321
        .oc11
        .h1"""),
    'pickaxe': (2, 1, """
        ..76554
        65444454..o
        ...322454gc1
        .....324532
        ......cc453
        .....h1.3431
        ....h1...341
        ..........41
        ..........41
        ..........3"""),
    'axe': (3, 1, """
        ..6654...o
        .765545.oh1
        76544345c1
        654432343
        5443224o4
        431..oc132
        2...c1..531
        ....1....32"""),
    'hoe': (3, 1, """
        .6654....o
        7544354.oh1
        641..345c1
        31....544
        1....oc13
        ....c1"""),
    'helmet': (2, 2, """
        ...765555
        .7655444433
        654443333332
        544333323322
        433345543221
        54ooc22coo32
        321..22..112
        432..1....32
        3421.....231
        .31.......1"""),
    'chestplate': (1, 1, """
        .654......543
        76543....54332
        55443c..c43332
        433324oo432222
        544535cc534431
        32245322344321
        ..3433223343
        ..4323co3222
        ..3443223341
        ..2324443221
        ..3432223331
        ..1cc1oo1cc1
        ...22111121"""),
    'leggings': (2, 1, """
        .6555554443
        542222222231
        3cccoogoccc1
        544322223442
        433222111332
        332221113322
        54321..14332
        33221..13222
        54532..14332
        43321..13321
        33221..13221
        43211..13231
        22111..12111"""),
    'boots': (1, 4, """
        ..55443..54443
        ..43221..43221
        ..2ccc1..2ccc1
        ..44321..44321
        ..33221..33221
        .543221.543221
        65433215543321
        43222113322211
        11111111111111"""),
}


def item(name):
    a = grid()
    if name in ('sword', 'hoe', 'axe', 'shovel', 'pickaxe'):
        # Straight ash handle with a brass ferrule.
        for i in range(1, 6 if name == 'sword' else 10):
            a[15-i][i] = 'c' if i % 3 else 'o'
            a[15-i][i+1] = 'h'
        a[14][1] = '5'
        a[13][1] = '3'
    stamp(a, *ICONS[name])
    return edge(a)


def debris(top):
    a = grid(color='h')
    if top:
        # A cut through three folded ore bands.
        for j in range(16):
            for i in range(16):
                x, y = abs(2*i-15), abs(2*j-15)
                d = max(x, y, (x+y+4)//2)
                band = min(d // 2, 9)
                a[j][i] = ('c5c136c12h' if i+j < 15 else 'h3h023h01h')[band]
        stamp(a, 6, 6, '54cc 3cho c2h1 h111')
    else:
        for x in range(16):
            offset = (0,0,0,1,1,1,0,0,0,-1,-1,-1,0,0,1,1)[x]
            for y in range(16):
                a[y][x] = '12hc543211ch432h'[(y + offset) % 16]
        stamp(a, 1, 4, '65...3 4h...2 .11')
        stamp(a, 9, 10, '...cc .c543 432hc 2h1')
    return a

def armor(leggings):
    a = grid(64, 32)

    def box(x, y, w, h, color):
        for row in a[y:y+h]:
            row[x:x+w] = [color]*w

    def plate(x, y, w, h, light):
        box(x, y, w, h, '2')
        box(x, y, w, h-1, '3' if light else '2')
        box(x, y, w, 1, '5' if light else '4')
        box(x, y+1, 1, h-2, '4' if light else '3')
        box(x+w-1, y, 1, h, '1')

    if leggings:
        box(16, 20, 24, 3, '1')
        box(16, 21, 24, 1, 'c')
        stamp(a, 22, 20, '3443 4go2 3221')
        box(4, 16, 8, 4, '2')
        for x in range(0, 16, 4):
            plate(x, 20, 4, 5, x == 4)
            plate(x, 25, 4, 4, x == 4)
        stamp(a, 4, 25, '4553 5442 3cc2 2111')
    else:
        # Open visor. Cover the crown and sides, leave eyes and mouth free.
        box(8, 0, 8, 8, '3')
        box(9, 1, 6, 6, '4')
        for x in (0, 16, 24):
            plate(x, 8, 8, 8, x == 24)
            box(x, 11, 8, 1, 'c')
        stamp(a, 8, 8, '65555443 54444432 43cooc32 31.11.12 2......1 3......2 42....23 21....12')
        box(20, 16, 16, 4, '2')
        for x, w in ((16,4), (20,8), (28,4), (32,8)):
            plate(x, 20, w, 6, w == 8)
            plate(x, 26, w, 3, w == 8)
            plate(x, 29, w, 3, False)
        stamp(a, 20, 20, '54111145 43511534 343cc343 434oo434 34344343 223cc322 43322334 23433432')
        # One sleeve and one boot UV set. The engine mirrors them.
        box(44, 16, 8, 4, '4')
        box(4, 16, 8, 4, '2')
        for x in range(0, 16, 4):
            plate(40+x, 20, 4, 4, x == 4)
            plate(40+x, 24, 4, 2, False)
            box(40+x, 24, 4, 1, 'c')
            plate(40+x, 28, 4, 3, x == 4)
            plate(x, 26, 4, 6, x == 4)
            box(x, 27, 4, 1, 'c')
            box(x, 31, 4, 1, '1')
    return a


def textures():
    result = {'netherite_' + k: item(k) for k in ICONS}
    result.update(ancient_debris_top=debris(True), ancient_debris_side=debris(False),
                  netherite_layer_1=armor(False), netherite_layer_2=armor(True))
    return result


def header(key, rows):
    name = key.upper()
    w, h = (64, 32) if 'layer_' in key else (16, 16)
    if len(rows) != h or any(len(row) != w for row in rows):
        raise ValueError('Wrong dimensions for ' + key)
    lines = ['/* Original Workshop sprites. See tools/netherite_art.py. */',
             '#pragma once', f'#define {name}_W {w}', f'#define {name}_H {h}',
             f'static const unsigned char {name}[{w} * {h} * 4] = {{']
    for row in rows:
        data = bytes.fromhex(''.join(PALETTE[c] + ('ff' if c != '.' else '') for c in row))
        lines.extend('    ' + ', '.join(f'0x{b:02X}' for b in data[i:i+64]) + ','
                     for i in range(0, len(data), 64))
    return ('\n'.join(lines) + '\n};\n').encode('ascii')


def generate(folder, check=False):
    count = 0
    include = Path(folder) / 'include'
    for key, rows in textures().items():
        path = include / f'icon_{key}.h'
        source = header(key, rows)
        if path.is_file() and path.read_bytes() == source:
            continue
        if check:
            raise ValueError('Rebuild Netherite with the Workshop artwork: ' + key)
        with tempfile.TemporaryDirectory(dir=include) as tmp:
            stage = Path(tmp) / path.name
            stage.write_bytes(source)
            stage.replace(path)
        count += 1
    return count
