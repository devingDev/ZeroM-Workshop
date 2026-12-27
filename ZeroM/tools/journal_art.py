"""Symbols for the journal's picture steps and the machine screens, and the names for all pictures. Our own art, 16 x 16.

python tools/journal_art.py [sheet.png]   the optional sheet shows everything enlarged
Writes MekanismMod/assets/zerom_sign_*.png, MekanismMod/ui/mat_*.png and MekanismMod/src/guide_pictures.h.
"""
import re
import sys
from pathlib import Path
from PIL import Image, ImageDraw

MOD = Path(__file__).resolve().parent.parent / 'MekanismMod'
FIRST_SIGN = 1930      # numbers from 1900 to 1999 are pictures only, never items. The Kitchen has 1900 to 1919
SIGNS = ['water', 'hydrogen', 'oxygen', 'ethylene', 'power', 'mob', 'funnel', 'grass', 'leaves', 'alien', 'warden', 'safe']
FIRST_TIP = 1950
TIPS = ['axe', 'bed', 'craft', 'food', 'magnet', 'map', 'sort']
EXTRA = {'Clay': 337, 'Log': 17, 'Carrot': 391,
         # The Kitchen's foods, metals, tool parts and tools, see KitchenMod/src/dishes.h and metals.h
         'Tomato': 1200, 'Onion': 1201, 'Garlic': 1202, 'Cabbage': 1203, 'Grapes': 1214, 'Orange': 1216, 'Lemon': 1217, 'Banana': 1218,
         'Cherries': 1219, 'TomatoSeeds': 1220, 'CabbageSeeds': 1223, 'Cookbook': 1236, 'Dough': 1240, 'Pasta': 1241, 'Minced': 1242, 'Cheese': 1243,
         'Sauce': 1244, 'Pizza': 1245, 'Slice': 1247, 'Burger': 1249, 'Fries': 1251, 'Spaghetti': 1258, 'Roast': 1257, 'Sushi': 1273,
         'OrangeJuice': 1275, 'GrapeJuice': 1269, 'Lemonade': 1276, 'LemonFish': 1280, 'OrangeChicken': 1281, 'EmberSteel': 1283, 'RoseGold': 1284, 'SlimeSteel': 1285,
         'BlazePowder': 377, 'Slime': 341, 'GlisterMelon': 382, 'LavaBucket': 327, 'Milk': 335, 'Beef': 363, 'Bread': 297, 'Potato': 392,
         'Bottle': 374, 'Sugar': 353, 'IronPickHead': 1286, 'IronSwordBlade': 1287, 'IronHammerHead': 1288, 'IronRod': 1289, 'IronPickaxe': 1320, 'IronSword': 1321,
         'IronHammer': 1322, 'IronAxeHead': 1348, 'IronShovelHead': 1349, 'IronAxe': 1362, 'IronShovel': 1363, 'TraitIron': 1910, 'GoldPickHead': 1290, 'GoldSwordBlade': 1291,
         'GoldHammerHead': 1292, 'GoldRod': 1293, 'GoldPickaxe': 1324, 'GoldSword': 1325, 'GoldHammer': 1326, 'GoldAxeHead': 1350, 'GoldShovelHead': 1351, 'GoldAxe': 1364,
         'GoldShovel': 1365, 'TraitGold': 1911, 'OsmiumPickHead': 1294, 'OsmiumSwordBlade': 1295, 'OsmiumHammerHead': 1296, 'OsmiumRod': 1297, 'OsmiumPickaxe': 1328, 'OsmiumSword': 1329,
         'OsmiumHammer': 1330, 'OsmiumAxeHead': 1352, 'OsmiumShovelHead': 1353, 'OsmiumAxe': 1366, 'OsmiumShovel': 1367, 'TraitOsmium': 1912, 'SteelPickHead': 1298, 'SteelSwordBlade': 1299,
         'SteelHammerHead': 1300, 'SteelRod': 1301, 'SteelPickaxe': 1332, 'SteelSword': 1333, 'SteelHammer': 1334, 'SteelAxeHead': 1354, 'SteelShovelHead': 1355, 'SteelAxe': 1368,
         'SteelShovel': 1369, 'TraitSteel': 1913, 'EmberPickHead': 1302, 'EmberSwordBlade': 1303, 'EmberHammerHead': 1304, 'EmberRod': 1305, 'EmberPickaxe': 1336, 'EmberSword': 1337,
         'EmberHammer': 1338, 'EmberAxeHead': 1356, 'EmberShovelHead': 1357, 'EmberAxe': 1370, 'EmberShovel': 1371, 'TraitEmber': 1914, 'RosePickHead': 1306, 'RoseSwordBlade': 1307,
         'RoseHammerHead': 1308, 'RoseRod': 1309, 'RosePickaxe': 1340, 'RoseSword': 1341, 'RoseHammer': 1342, 'RoseAxeHead': 1358, 'RoseShovelHead': 1359, 'RoseAxe': 1372,
         'RoseShovel': 1373, 'TraitRose': 1915, 'SlimeSPickHead': 1310, 'SlimeSSwordBlade': 1311, 'SlimeSHammerHead': 1312, 'SlimeSRod': 1313, 'SlimeSPickaxe': 1344, 'SlimeSSword': 1345,
         'SlimeSHammer': 1346, 'SlimeSAxeHead': 1360, 'SlimeSShovelHead': 1361, 'SlimeSAxe': 1374, 'SlimeSShovel': 1375, 'TraitSlimeS': 1916,
         'TiPickHead': 1441, 'TiRod': 1444, 'TiPickaxe': 1451, 'TiSword': 1452, 'TiHammer': 1453, 'TiAxe': 1454, 'TiShovel': 1455, 'TraitTi': 1917,
         'MarsPickHead': 1457, 'MarsRod': 1460, 'MarsPickaxe': 1467, 'MarsSword': 1468, 'MarsHammer': 1469, 'MarsAxe': 1470, 'MarsShovel': 1471, 'TraitMars': 1918, 'Obsidian': 49,
         # Beyond, see BeyondMod/src/things.h
         'MoonCheese': 1380, 'Umbrella': 1383, 'PaperEye': 1384, 'RedKey': 1385, 'GravityBoots': 1388, 'Blaster': 1389, 'StarMap': 1390, 'Comet': 1391, 'Idol': 1392, 'Beetle': 1393, 'WarmHeart': 1394, 'WardenEye': 1395, 'FlyHome': 1906, 'FlyMoon': 1907, 'FlyMars': 1908}
# Blocks of Beyond: name -> item, aux
BLOCKS = {'BigOven': (1051, 1), 'CheeseOre': (1062, 2), 'TitaniumOre': (1062, 3), 'RustyOre': (1062, 6), 'EmberOre': (1062, 7), 'PinkGrass': (1062, 8), 'Checker': (1062, 9),
          'PoolTile': (1062, 10), 'Wallpaper': (1062, 11), 'DreamEye': (1062, 14), 'RedDoor': (1028, 1), 'Gift': (1028, 5), 'Crate': (1028, 6), 'Vault': (1028, 7), 'Altar': (1028, 8), 'MoonDust': (1062, 0), 'MarsSand': (1062, 4)}
LETTER = {'H': '101 101 111 101 101', 'O': '111 101 101 101 111', 'E': '111 100 110 100 111'}


def shade(c, f, a=0):
    return tuple(max(0, min(255, int(v * f + a))) for v in c) + (255,)


def drop():
    im, c = Image.new('RGBA', (16, 16)), (46, 122, 230)
    for y in range(1, 15):
        half = (y - 1) * 0.62 if y < 8 else (max(0, 27 - (y - 9.2) ** 2)) ** 0.5
        for x in range(16):
            d = abs(x - 7.5)
            if d > half: continue
            f = .5 if d > half - 1.1 or y == 14 else 1.35 if x < 7 and y > 7 and d > half - 2.6 else 1
            im.putpixel((x, y), shade(c, f))
    return im


def gas(c, letter):
    """A round flask of gas with its letter."""
    im = Image.new('RGBA', (16, 16))
    for y in range(16):
        for x in range(16):
            r = ((x - 7.5) ** 2 + (y - 7.5) ** 2) ** 0.5
            if r > 7.4: continue
            im.putpixel((x, y), shade(c, .42 if r > 6.3 else 1.25 if x + y < 9 else .78 if x + y > 20 else 1))
    for j, row in enumerate(LETTER[letter].split()):
        for i, bit in enumerate(row):
            if bit == '1':
                for k in range(2): im.putpixel((5 + i * 2 + k, 5 + j if j < 5 else 9), (255, 255, 255, 255))
    return im


def rows(text, colors):
    im = Image.new('RGBA', (16, 16))
    for y, line in enumerate(text.split()):
        for x, ch in enumerate(line):
            if ch != '.': im.putpixel((x, y), colors[ch] + (255,))
    return im


BOLT = rows('''................ .........dd..... ........dyd..... .......dyyd..... ......dylyd..... .....dylyd...... ....dylyydddd... ...dylyyyyyd....
 ....dddyyyd..... ......dyyd...... .....dyyd....... .....dyd........ ....dyd......... ....dd.......... ................ ................''',
            {'d': (120, 66, 10), 'y': (250, 190, 40), 'l': (255, 236, 130)})
MOB = rows('''................ ..dddddddddddd.. ..dhhhghhghhgd.. ..dhgghhgghggd.. ..dgghgggghggd.. ..dgkkgggkkggd.. ..dgkkgggkkggd.. ..dggggmmggggd..
 ..dgggsmmsgggd.. ..dggmmmmmmggd.. ..dgsmssssmsgd.. ..dgggggggsggd.. ..dssgsggssgsd.. ..dddddddddddd.. ................ ................''',
           {'d': (24, 48, 26), 'h': (134, 190, 112), 'g': (100, 160, 84), 's': (70, 122, 60), 'k': (20, 24, 22), 'm': (44, 84, 42)})
FUNNEL = rows('''................ ................ .dddddddddddddd. .dllmmmmmmmmsd.. ..dllmmmmmmsd... ...dlmmmmmsd.... ....dlmmmsd..... .....dlmsd......
 .....dlmsd...... .....dlmsd...... .....dlmsd...... .....dlsd....... .....ddd........ ................ ................ ................''',
              {'d': (40, 44, 54), 'l': (226, 230, 238), 'm': (160, 168, 182), 's': (104, 112, 128)})
GRASS = rows('''................ ................ ....a......b.... ....a..a...b..a. .a..ab.a..ab..a. .b..ab.b..ab.a.. .bb.ab.ba.ab.a.. ..b.bb.ba.ab.b..
 ..ba.b.bb.a.ab.. ..bb.babb.abab.. ...b.bab.aabb... ...ba.bb.abbb... ...bbabbabbcb... ..cbbcbbbcbbcb.. .ccbccbcbccbccc. ................''',
             {'a': (134, 196, 78), 'b': (92, 158, 52), 'c': (56, 108, 36)})
LEAVES = rows('''ddbbddabbddbbadd dbaabdbaabdbaabd baabbcbabbcaabbc babbcdabbcdbbbcd dbbcdbbbcdbbcbbd ddcdbaabcdbaabcd dbbdbabbcdbabbcd baabdbbcddabbcdb
 babbcdcdbbdbcdba dbbcdbbdbaabddab ddcdbaabbabbcdbb dbbdbabbcbbcdbdc baabcbbcddcdbaab babbcdcdbbdbaabb dbbcdbbdbaabbbbc ddcddbbcbbbcdccd''',
              {'a': (120, 190, 80), 'b': (80, 148, 52), 'c': (56, 112, 38), 'd': (34, 72, 26)})
# The aliens of the Moon, see alien() in beyond_art.py: narrow chin, great slanted eyes
ALIEN = rows('''................ ....dddddddd.... ...dhhhhhhggd... ..dhhgggggggsd.. ..dhgggggggggsd. ..dkkgggggkkgd.. ..dkkkgggkkkgd.. ..dkckkgkkckgd..
 ..dskkkgkkksgd.. ...dskkgkksgd... ...dgggggggsd... ....dggmmgsd.... ....dsggggsd.... .....dssssd..... ......dddd...... ................''',
             {'d': (30, 48, 32), 'h': (184, 222, 172), 'g': (143, 191, 138), 's': (108, 150, 104), 'k': (11, 15, 22), 'c': (91, 214, 232), 'm': (74, 108, 72)})
# The Mars Warden, see warden() in beyond_art.py: rusty plates, one great eye
WARDEN = rows('''................ ..dddddddddddd.. ..dhhhhhhhhhhd.. ..dhrrrrrrrrsd.. ..drkkkkkkkksd.. ..drkbbbbbbksd.. ..drkbwwccbksd.. ..drkbwcccbksd..
 ..drkbbbbbbksd.. ..drkkkkkkkksd.. ..drrrrrrrrssd.. ..drkrkrkrkssd.. ..drkrkrkrkssd.. ..dssssssssssd.. ..dddddddddddd.. ................''',
              {'d': (58, 29, 18), 'h': (196, 122, 76), 'r': (142, 74, 43), 's': (106, 54, 32), 'k': (26, 14, 10), 'b': (47, 127, 196), 'c': (127, 214, 255), 'w': (242, 253, 255)})
ART = {'water': drop(), 'hydrogen': gas((20, 176, 190), 'H'), 'oxygen': gas((226, 164, 40), 'O'), 'ethylene': gas((66, 168, 90), 'E'),
       'power': BOLT, 'mob': MOB, 'funnel': FUNNEL, 'grass': GRASS, 'leaves': LEAVES, 'alien': ALIEN, 'warden': WARDEN}


def safe():                 # the monster, crossed out
    im = MOB.copy().convert('RGBA')
    for i in range(1, 15):
        for w, c in ((0, (232, 60, 60)), (1, (232, 60, 60)), (2, (110, 16, 24))):
            if i + w < 16: im.putpixel((i + w, i), c + (255,))
    return im


ART['safe'] = safe()


def macro(name, item, aux=0):
    code = item << 5 | aux
    text = ''.join('\\\\' if c == 92 else chr(c) for c in (48 + (code >> 12), 48 + (code >> 6 & 63), 48 + (code & 63)))
    return f'#define P_{name} "\\001" "{text}"'


def main():
    for name, im in ART.items(): im.save(MOD / 'assets' / f'zerom_sign_{name}.png')
    own = {'W': 'zerom_sign_water', 'H': 'zerom_sign_hydrogen', 'O': 'zerom_sign_oxygen', 'E': 'zerom_sign_ethylene', 'P': 'zerom_sign_power',
           'C': 'zerom_enriched_carbon', 'R': 'zerom_enriched_redstone', 'D': 'zerom_enriched_diamond'}
    for kind, file in own.items(): Image.open(MOD / 'assets' / f'{file}.png').convert('RGBA').save(MOD / 'ui' / f'mat_{kind}.png')
    data = (MOD / 'src/workshop_recipe_data.h').read_text(encoding='utf8')
    items = [(n, int(i), int(a) if a.isdigit() else 0) for n, i, a in re.findall(r'^\s+X\((\w+),\s*(\d+),\s*(\d+|WORKSHOP_ANY),', data, re.M) if int(i)]
    lines = ['// Written by tools/journal_art.py from the item table. A picture inside a guide text, see common/include/page_pictures.h.',
             '#pragma once', *(macro(*i) for i in items), *(macro(n, i) for n, i in EXTRA.items()), *(macro(n, *i) for n, i in BLOCKS.items()),
             *(macro('Sign' + n.title(), FIRST_SIGN + k) for k, n in enumerate(SIGNS)),
             *(macro('Tip' + n.title(), FIRST_TIP + k) for k, n in enumerate(TIPS)),
             f'enum {{ GUIDE_SIGNS = {FIRST_SIGN}, GUIDE_SIGN_COUNT = {len(SIGNS)}, GUIDE_TIPS = {FIRST_TIP}, GUIDE_TIP_COUNT = {len(TIPS)} }};']
    (MOD / 'src/guide_pictures.h').write_text('\n'.join(lines) + '\n', encoding='utf8', newline='\n')
    if len(sys.argv) > 1:
        sheet = Image.new('RGB', (len(ART) * 136, 136), (21, 32, 48))
        for i, im in enumerate(ART.values()):
            big = im.resize((128, 128), Image.NEAREST)
            sheet.paste(big, (i * 136 + 4, 4), big)
        sheet.save(sys.argv[1])


main()
