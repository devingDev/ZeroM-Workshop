"""Draws MekanismMod's 16x16 textures into ../assets (original pixel art, free to use).

  python make_textures.py

Blocks use ColoredBlock icon names <iconName>_<colour> (data 0 white, 1 orange, 2 magenta, 3 light_blue):
  zerom_mek_ore_white      Osmium Ore           (block 280, data 0)
  zerom_mek_ore_orange     Block of Osmium      (block 280, data 1)
  zerom_mek_machine_white  Enrichment Chamber   (block 281, data 0)
  zerom_mek_machine_orange Crusher              (block 281, data 1)
  zerom_mek_machine_magenta Energized Smelter   (block 281, data 2)
  zerom_mek_machine_light_blue Heat Generator   (block 281, data 3)
  zerom_mek_machine_yellow Metallurgic Infuser  (block 281, data 4)
Items (items atlas): zerom_osmium_ingot, zerom_osmium_dust, zerom_iron_dust, zerom_gold_dust, zerom_steel_ingot,
  zerom_enriched_carbon / _redstone / _diamond (pellets), zerom_enriched_iron, zerom_steel_dust,
  zerom_infused_alloy, zerom_reinforced_alloy, zerom_basic_circuit, zerom_advanced_circuit, zerom_steel_casing.
Edit the PNGs by hand if you prefer; dev.cmd turns every assets/*.png into include/icon_*.h on the next build.
"""
import os
import random

from PIL import Image
from materials import materials

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets')

OSMIUM = (150, 178, 206)        # pale blue-grey metal
OSMIUM_DARK = (92, 116, 142)
STONE = (125, 125, 125)
STEEL = (88, 92, 98)


def shade(c, f):
    return tuple(max(0, min(255, int(v * f))) for v in c[:3]) + (255,)


def noisy(base, seed, spread=0.12):
    rnd = random.Random(seed)
    img = Image.new('RGBA', (16, 16))
    px = img.load()
    for y in range(16):
        for x in range(16):
            px[x, y] = shade(base, 1 + rnd.uniform(-spread, spread))
    return img


def ore():
    img = noisy(STONE, 280)
    px = img.load()
    rnd = random.Random(7)
    # five flecks of osmium, 2-4 pixels each, with a dark rim pixel
    for cx, cy in ((3, 3), (11, 2), (7, 8), (2, 12), (12, 11)):
        for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1))[: rnd.randint(3, 4)]:
            px[cx + dx, cy + dy] = shade(OSMIUM, rnd.uniform(0.95, 1.15))
        px[min(15, cx + 2), cy + 1] = shade(OSMIUM_DARK, 1.0)
    return img


def metal_block():
    img = noisy(OSMIUM, 281, 0.05)
    px = img.load()
    for i in range(16):
        px[i, 0] = px[0, i] = shade(OSMIUM, 1.2)
        px[i, 15] = px[15, i] = shade(OSMIUM, 0.7)
    for y in range(3, 13):   # inner panel
        px[3, y] = shade(OSMIUM, 0.8)
        px[12, y] = shade(OSMIUM, 1.12)
    for x in range(3, 13):
        px[x, 3] = shade(OSMIUM, 0.8)
        px[x, 12] = shade(OSMIUM, 1.12)
    return img


def panel(base=(106,119,128)):
    img = Image.new('RGBA',(16,16),shade(base,1))
    px = img.load()
    for i in range(16):
        px[i,0] = px[0,i] = shade(base,.61)
        px[i,15] = px[15,i] = shade(base,.44)
    for i in range(1,15):
        px[1,i] = px[i,1] = shade(base,1.19)
        px[14,i] = px[i,14] = shade(base,.85)
    for y in (4,9,12):
        for x in range(2,14):
            px[x,y] = shade(base,.98)
    return img


def machine(accent, icon):
    """steel casing with osmium corners and a coloured status window holding a small symbol"""
    img = panel()
    px = img.load()
    for i in range(16):
        px[i, 0] = px[0, i] = shade(STEEL, 1.35)
        px[i, 15] = px[15, i] = shade(STEEL, 0.6)
    for x, y in ((1, 1), (14, 1), (1, 14), (14, 14), (2, 1), (1, 2), (13, 1), (14, 2), (1, 13), (2, 14), (13, 14), (14, 13)):
        px[x, y] = shade(OSMIUM, 1.0)
    for y in range(4, 12):   # window
        for x in range(4, 12):
            px[x, y] = shade(accent, 0.45)
    for i in range(4, 12):
        px[i, 3] = px[3, i] = shade(STEEL, 0.7)
        px[i, 12] = px[12, i] = shade(STEEL, 1.2)
    for x, y in icon:
        px[x, y] = shade(accent, 1.15)
    return img


TIER_COLOURS = [(90, 220, 90), (200, 40, 40), (40, 200, 210)]   # Mekanism: basic green, advanced red, elite aqua


def factory(accent, icon, tier):
    """a machine with tier-coloured bands top and bottom (block 281 data 5..13: factories)"""
    img = machine(accent, icon)
    px = img.load()
    for x in range(3, 13):
        px[x, 1] = px[x, 14] = shade(TIER_COLOURS[tier], 1.0)
        px[x, 2] = px[x, 13] = shade(TIER_COLOURS[tier], 0.7)
    return img


# small symbols in the 8x8 window (coordinates 4..11)
SYM_ENRICH = [(7, 5), (8, 5), (6, 6), (9, 6), (6, 7), (9, 7), (7, 8), (8, 8), (5, 9), (10, 9), (5, 10), (10, 10)]   # crystal
SYM_CRUSH = [(5, 5), (6, 5), (9, 5), (10, 5), (5, 6), (10, 6), (6, 8), (7, 8), (8, 8), (9, 8), (7, 9), (8, 9), (7, 10), (8, 10)]
SYM_SMELT = [(7, 5), (8, 6), (7, 7), (6, 8), (7, 8), (8, 8), (9, 8), (5, 9), (6, 9), (7, 9), (8, 9), (9, 9), (10, 9), (5, 10), (10, 10)]
SYM_INFUSE = [(5, 5), (6, 5), (9, 5), (10, 5), (5, 6), (10, 6), (6, 7), (9, 7), (7, 8), (8, 8), (7, 9), (8, 9), (6, 10), (7, 10), (8, 10), (9, 10)]
# Bubbles over two electrodes, then a blue flame.
SYM_SPLIT = [(5, 6), (5, 7), (5, 8), (5, 9), (6, 10), (7, 10), (8, 10), (9, 10),
             (10, 9), (10, 8), (10, 7), (10, 6), (7, 8), (8, 6), (7, 5)]
SYM_GAS = [(8, 5), (7, 6), (8, 6), (6, 7), (7, 7), (9, 7), (5, 8), (6, 8),
           (9, 8), (10, 8), (5, 9), (6, 9), (8, 9), (10, 9), (6, 10), (7, 10), (8, 10), (9, 10)]
SYM_BIO = [(9, 5), (10, 5), (8, 6), (9, 6), (10, 6), (7, 7), (8, 7), (9, 7), (6, 8), (7, 8), (8, 8), (6, 9), (7, 9),
           (5, 10)]   # leaf
SYM_HEAT = [(6, 5), (9, 5), (5, 6), (8, 6), (6, 7), (9, 7), (5, 8), (8, 8), (5, 10), (6, 10), (7, 10), (8, 10), (9, 10), (10, 10)]


def casing():
    img = noisy(STEEL, 1114, 0.05)
    px = img.load()
    for i in range(16):
        px[i, 0] = px[0, i] = shade(STEEL, 1.35)
        px[i, 15] = px[15, i] = shade(STEEL, 0.6)
    for y in range(4, 12):
        for x in range(4, 12):
            px[x, y] = shade((150, 190, 220), 0.55 if (x + y) % 3 else 0.7)   # glass window
    for i in range(3, 13):
        px[i, 3] = px[3, i] = shade(OSMIUM, 0.9)
        px[i, 12] = px[12, i] = shade(OSMIUM, 1.1)
    return img


def processing_art():
    # One illuminated pictogram per machine. Tier bands stay visible at a distance.
    result = {}
    for i, (suffix, accent, glyph) in enumerate([
        ('yellow', (95, 231, 112), '...##./..##../.####./..##../.##.../.#....'),
        ('lime', (238, 83, 75), '...##./..##../.####./..##../.##.../.#....'),
        ('pink', (56, 222, 242), '...##./..##../.####./..##../.##.../.#....'),
        ('gray', (207, 130, 255), '...##./..##../.####./..##../.##.../.#....'),
        ('silver', (92, 205, 245), '..##../.#..#./#....#/#....#/.####./..##..'),
        ('cyan', (248, 181, 80), '....##/...##./..###./.###../..#.../#.....'),
        ('purple', (193, 143, 244), '.####./..##../..##../.#..#./######/.####.'),
        ('blue', (80, 165, 248), '..##../.####./..##../....../##..##/..##..'),
        ('brown', (85, 236, 196), '..##../.#..#./#....#/.#..#./..##../..##..'),
    ]):
        symbol = [(5+x, 5+y) for y, row in enumerate(glyph.split('/'))
                  for x, c in enumerate(row) if c == '#']
        img = machine(accent, symbol)
        if i < 4:
            for y in (2, 13):
                for x in range(3, 13):
                    img.putpixel((x,y), shade(accent, 1 if y == 2 else .7))
        result['zerom_mek_gas_' + suffix] = img

    result['zerom_mek_gas_green'] = machine((150,240,79), [(5,5),(6,6),(7,7),(8,7),(9,6),(10,5),
        (5,10),(6,9),(7,8),(8,8),(9,9),(10,10),(8,4),(8,11)])
    for suffix, color in [('red',(65,165,255)),('black',(233,138,253))]:
        glyph = [(x,y) for x in range(5,11) for y in range(4,12)
                 if y in (4,11) or x in (5,10) or (y>=8 if suffix=='red' else (x+y)%3==0)]
        result['zerom_mek_gas_'+suffix] = machine(color,glyph)
    tool = Image.new('RGBA',(16,16))
    for i in range(9):
        for k in range(3):
            tool.putpixel((2+i,12-i+k),shade((35,209,194) if i < 6 else OSMIUM,1.2-.25*k))
    for x,y in [(8,3),(9,2),(10,1),(11,1),(8,4),(9,4),(10,5),(11,6),(12,6),(13,5),(14,4),(14,3)]:
        tool.putpixel((x,y),shade(OSMIUM,1.25))
    result['zerom_configurator'] = tool
    return result


def workshop_art():
    from PIL import ImageDraw
    ink, steel, edge, light, glow = '#101923', '#324458', '#637f99', '#bfd7e4', '#23f3cf'

    def canvas(size=(16,16)):
        image = Image.new('RGBA', size)
        return image, ImageDraw.Draw(image)

    oven, d = canvas()
    d.rectangle((0,0,15,15), fill='#332b2a')
    for y in range(0,16,4):
        for x in range(-4 if y%8 else 0,16,8):
            d.rectangle((x,y,x+6,y+2), fill='#955640')
            d.line((x,y,x+5,y),fill='#c67a56')
    brick = oven.copy()
    d.rounded_rectangle((2,3,13,14),radius=3,fill=ink,outline='#d89a62')
    for x,y in [(4,10),(6,8),(8,11),(10,7)]:
        d.rectangle((x,y,x+1,12),fill='#fa5824')
        d.line((x,y+2,x,12),fill='#ffcb46')
    d.line((3,12,12,12),fill=steel)
    reactor = panel((79,91,98))
    d = ImageDraw.Draw(reactor)
    d.rectangle((2,3,13,12),fill=ink,outline=edge)
    for x in (4,7,10):
        d.rectangle((x,5,x+1,10),fill='#b8da5d')
        d.point((x,5),fill='#edffc1')
    d.line((4,13,11,13),fill='#e9af39')
    builder = panel((100,128,145))
    d = ImageDraw.Draw(builder)
    d.rectangle((2,3,13,12),fill=ink,outline=light)
    for x in (4,7,10):
        d.line((x,5,x,9),fill='#64d5fb')
        d.line((x,10,x+1,10),fill='#faaf2c')
    housing = panel((100,128,145))
    d = ImageDraw.Draw(housing)
    d.line((2,11,13,11),fill='#3a5669')
    d.line((2,12,13,12),fill='#88d8e8')
    # A recessed greenhouse window set in the same plain steel as the sides.
    cloche = panel()
    d = ImageDraw.Draw(cloche)
    d.rounded_rectangle((2,2,13,13),radius=2,fill=ink)
    d.rounded_rectangle((3,3,12,11),radius=1,fill='#285058')
    d.line((4,3,11,3),fill='#65989d')
    d.line((3,5,4,4,5,4),fill='#bddfda')
    d.line((4,12,11,12),fill='#995c39')
    for x,y in ((5,8),(8,5),(11,7)):
        d.line((x,y+1,x,11),fill='#a5bf59')
        d.point((x-1,10),fill='#6f9c4a')
        d.point((x,y-1),fill='#fff5a2')
        d.line((x-1,y,x,y+1),fill='#f7cd53')
        d.line((x-1,y+1,x,y+2),fill='#db9430')
    d.line((9,6,9,7),fill='#ffd869')
    d.point((9,9),fill='#8ab753')
    # A cage window with two eyes behind the bars.
    farm = panel()
    d = ImageDraw.Draw(farm)
    d.rounded_rectangle((2,2,13,13),radius=2,fill=ink)
    d.rectangle((3,3,12,12),fill='#2b1c2c')
    d.ellipse((4,4,11,12),fill='#4c6b3c')
    d.rectangle((5,6,6,7),fill='#ff5a4a')
    d.rectangle((9,6,10,7),fill='#ff5a4a')
    d.line((6,10,9,10),fill='#1c2a18')
    for x in (4,8,12):
        d.line((x,3,x,12),fill='#8fa3b0')
    d.line((3,13,12,13),fill='#d56bd0')
    # A rounded headstone in a stone wall: a cross and two lines of worn writing.
    grave, d = canvas()
    for y in range(16):
        for x in range(16):
            v = 112 + ((x*7 + y*13 + x*y) % 5) * 4
            d.point((x,y),fill=(v,v,v))
    d.rounded_rectangle((3,1,12,15),radius=4,fill='#8f959b',outline='#4a4f55')
    d.rectangle((3,12,12,15),fill='#8f959b')
    d.line((3,8,3,15),fill='#4a4f55')
    d.line((12,8,12,15),fill='#4a4f55')
    d.line((5,3,9,2),fill='#b4bac0')
    d.rectangle((7,3,8,8),fill='#3b4046')
    d.rectangle((6,4,9,5),fill='#3b4046')
    d.line((5,10,10,10),fill='#5d646b')
    d.line((6,12,9,12),fill='#5d646b')
    d.line((1,15,14,15),fill='#5a7a3a')
    d.point((2,14),fill='#6f9448')
    d.point((13,14),fill='#6f9448')
    # Solar panels from above: cells in a frame. The strong one has a small star in the middle.
    def cells(frame, dark, mid, light, star=False):
        img, d = canvas()
        d.rectangle((0,0,15,15),fill=dark,outline=frame)
        for x in (1,6,11):
            for y in (1,6,11):
                d.rectangle((x,y,x+3,y+3),fill=mid)
                d.line((x,y,x+3,y),fill=light)
                d.point((x,y+1),fill=light)
        d.line((3,12,12,3),fill=light)
        if star:
            d.polygon([(7,3),(9,6),(12,7),(9,9),(8,12),(6,9),(3,8),(6,6)],fill='#ffd257',outline='#b86a14')
            d.rectangle((7,7,8,8),fill='#fff8dc')
        return img
    solar = cells('#aeb9c2','#122347','#234a8c','#4f86d0')
    star = cells('#e0b04a','#25143f','#4a2c80','#8a62cc',True)
    # The Space Drill from the side: the head with its warning stripes, two legs, the bit between them.
    # The game cuts legs and bit out of this picture where they stand, see DRILL_PARTS in solar.inc.
    rig, d = canvas()
    d.rectangle((0,0,15,15),fill='#59636d')
    d.rectangle((0,0,15,6),fill='#8b97a3',outline='#4a535c')
    d.line((1,1,14,1),fill='#c3ccd4')
    for x in range(1,15):
        for y in (3,4):
            d.point((x,y),fill='#f2b632' if (x+y)//2 % 2 else '#23262b')
    d.rectangle((13,2,13,2),fill='#5bd6e8')
    for x in (0,14):
        d.rectangle((x,7,x+1,15),fill='#8b97a3')
        d.line((x,7,x,15),fill='#c3ccd4')
        d.line((x,11,x+1,11),fill='#59636d')
    for y in range(7,12):
        for x in range(5,11):
            d.point((x,y),fill=('#e6edf2','#aeb9c2','#6d7882')[(x+y*2) % 3])
    for y in range(12,16):
        d.point((7,y),fill='#e6edf2')
        d.point((8,y),fill='#8b97a3')
    card, d = canvas()
    d.rounded_rectangle((2,1,13,14),radius=2,fill='#d9c9a3',outline='#5a3f2a')
    d.rectangle((4,3,11,9),fill='#3a2a3c',outline='#8a6a48')
    d.rectangle((6,5,6,6),fill='#ff5a4a')
    d.rectangle((9,5,9,6),fill='#ff5a4a')
    d.line((6,8,9,8),fill='#b7a48c')
    for x, color in ((4,'#c77b3b'),(6,'#cdd6db'),(8,'#f5c542'),(10,'#58e0d8')):
        d.rectangle((x,11,x+1,12),fill=color)
    result = dict(zerom_workshop_pink=farm, zerom_workshop_gray=grave, zerom_mob_card=card, zerom_workshop_yellow=housing, zerom_workshop_orange=panel(),
                  # the ovens come from tools/oven_art.py
                  zerom_workshop_light_blue=panel((79,91,98)),
                  zerom_workshop_lime=cloche, zerom_workshop_silver=solar, zerom_workshop_cyan=star, zerom_workshop_purple=rig,
                  zerom_mek_ore_magenta=panel((79,91,98)), zerom_mek_gas_orange=reactor,
                  zerom_mek_gas_magenta=builder,
                  zerom_mek_gas_light_blue=machine((191,212,74),SYM_BIO))
    # Coal Coke: the outline of the game's coal in warm grey, speckled, lit from the top left. The pixels are our own
    coke = canvas()[0]
    speck = random.Random(23)
    spans = {2: (5, 7), 3: (4, 8), 4: (3, 9), 5: (3, 10), 6: (3, 11), 7: (2, 12), 8: (2, 12), 9: (2, 13), 10: (2, 13), 11: (2, 13), 12: (3, 12), 13: (4, 11), 14: (5, 7)}
    inside = lambda x, y: y in spans and spans[y][0] <= x <= spans[y][1]
    for y, (first, last) in spans.items():
        for x in range(first, last + 1):
            shine = 142 - 7.0 * max(0, x - 5) - 5.0 * max(0, y - 4) + speck.choice((-18, -8, 0, 0, 7, 18))
            if not all(inside(x + u, y + v) for u, v in ((1, 0), (-1, 0), (0, 1), (0, -1))): shine = 34
            coke.putpixel((x, y), tuple(int(max(34, shine) * k) for k in (1.0, .97, .92)) + (255,))
    result['zerom_coke'] = coke
    core, d = canvas()
    for r,c in [(7,ink),(6,edge),(5,steel),(4,ink),(3,glow),(1,'white')]:
        d.polygon([(7,7-r),(7+r,7),(7,7+r),(7-r,7)],fill=c)
    result['zerom_core'] = core
    for name, boxes in {
            'helmet': [(2,2,13,12),(5,10,10,14)],
            'chest': [(3,3,12,14),(0,2,4,7),(11,2,15,7)],
            'legs': [(2,1,13,5),(2,4,6,14),(9,4,13,14)],
            'boots': [(3,4,6,13),(9,4,12,13),(1,10,6,14),(9,10,14,14)]}.items():
        im,d = canvas()
        for a,b,c,e in boxes:
            d.rectangle((a,b,c,e),fill=steel,outline=ink)
            d.line((a+1,b+1,c-1,b+1),fill=light)
            d.line((a+1,b+2,a+1,e-1),fill=edge)
            d.line((a+1,e-2,c-1,e-2),fill=glow)
        if name=='helmet':
            d.rectangle((3,5,12,9),fill=ink)
            d.line([(3,6),(7,7),(8,7),(12,6)],fill=glow,width=2)
        if name=='chest':
            d.polygon([(7,5),(11,8),(7,12),(4,8)],fill=glow,outline=ink)
        result['zerom_'+name]=im
    for name in ['pick','blade']:
        im,d=canvas()
        d.line((1,14,12,3),fill=ink,width=4)
        d.line((1,14,12,3),fill=edge,width=2)
        if name=='pick':
            d.line([(4,2),(9,2),(13,6),(13,11)],fill=ink,width=4)
            d.line([(4,1),(9,1),(14,6),(14,11)],fill=glow,width=2)
            d.rectangle((9,3,11,5),fill=light)
        else:
            d.polygon([(4,9),(12,1),(15,0),(14,4),(7,11)],fill=light,outline=ink)
            d.line((6,9,14,1),fill=glow,width=2)
            d.line((2,7,8,13),fill=steel,width=3)
            d.line((2,7,8,13),fill=glow)
        result['zerom_'+name]=im
    # Standard 64x32 armour UVs, with a recessed visor and layered shin plates.
    for layer in [1,2]:
        im,d=canvas((64,32))
        def plate(x,y,w,h):
            d.rectangle((x,y,x+w-1,y+h-1),fill=steel,outline=ink)
            d.line((x+1,y+1,x+w-2,y+1),fill=edge)
            d.line((x+1,y+h-3,x+w-2,y+h-3),fill=glow)
        for x in range(0,16,4):
            plate(x,20,4,12)
            if layer==1:
                d.rectangle((x,20,x+3,25),fill=(0,0,0,0))
            else:
                plate(x,24,4,5)
        for x,w in [(16,4),(20,8),(28,4),(32,8)]:
            plate(x,20,w,12)
        if layer==1:
            for x in range(40,56,4):
                plate(x,20,4,12)
                plate(x,20,4,5)
            for x in range(0,32,8):
                plate(x,8,8,8)
            for x in (8,16):
                plate(x,0,8,8)
            d.rectangle((8,11,15,13),fill=ink)
            d.line((8,12,15,12),fill=glow)
            d.polygon([(23,21),(27,24),(23,28),(20,24)],fill=glow,outline=ink)
            d.line((35,22,35,27),fill=glow,width=2)
        result['zerom_suit_'+str(layer)] = im
    return result


def main():
    os.makedirs(OUT, exist_ok=True)
    out = {
        'zerom_mek_ore_white': ore(),
        'zerom_mek_ore_orange': metal_block(),
        'zerom_mek_machine_white': machine((110, 200, 120), SYM_ENRICH),
        'zerom_mek_machine_orange': machine((220, 150, 60), SYM_CRUSH),
        'zerom_mek_machine_magenta': machine((230, 90, 60), SYM_SMELT),
        'zerom_mek_machine_light_blue': machine((240, 70, 40), SYM_HEAT),
        'zerom_mek_machine_yellow': machine((230, 200, 70), SYM_INFUSE),
        'zerom_mek_machine_black': machine((65, 194, 243), SYM_SPLIT),
        'zerom_mek_gas_white': machine((100, 130, 252), SYM_GAS),
        'zerom_mek_machine_red': machine((120, 200, 70), SYM_BIO),
        'zerom_mek_machine_lime': factory((110, 200, 120), SYM_ENRICH, 0),
        'zerom_mek_machine_pink': factory((110, 200, 120), SYM_ENRICH, 1),
        'zerom_mek_machine_gray': factory((110, 200, 120), SYM_ENRICH, 2),
        'zerom_mek_machine_silver': factory((220, 150, 60), SYM_CRUSH, 0),
        'zerom_mek_machine_cyan': factory((220, 150, 60), SYM_CRUSH, 1),
        'zerom_mek_machine_purple': factory((220, 150, 60), SYM_CRUSH, 2),
        'zerom_mek_machine_blue': factory((230, 90, 60), SYM_SMELT, 0),
        'zerom_mek_machine_brown': factory((230, 90, 60), SYM_SMELT, 1),
        'zerom_mek_machine_green': factory((230, 90, 60), SYM_SMELT, 2),
        'zerom_steel_casing': casing(),
    }
    out.update(materials())
    out.update(processing_art())
    out.update(workshop_art())
    for name, img in out.items():
        img.save(os.path.join(OUT, name + '.png'))
    print('wrote', len(out), 'textures to', os.path.normpath(OUT))


if __name__ == '__main__':
    main()
