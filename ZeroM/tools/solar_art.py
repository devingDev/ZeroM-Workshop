"""Pictures of the solar tiers and the Block of Titanium, recoloured from the Solar Panel and the Block of Steel. Our own art.

python tools/solar_art.py [sheet.png]
"""
import sys
from pathlib import Path
from PIL import Image

ART = Path(__file__).resolve().parent.parent / 'MekanismMod' / 'assets'
FRAME, LIGHT, CELL, GAP = (0xAE, 0xB9, 0xC2), (0x4F, 0x86, 0xD0), (0x23, 0x4A, 0x8C), (0x12, 0x23, 0x47)
# the colours of the circuits and cubes: red, then turquoise. Titanium is nearly white with a clear blue
TIERS = {'blue': ((0xC8, 0x5A, 0x3C), (0xF0, 0x8A, 0x6A), (0xA2, 0x36, 0x2E), (0x4A, 0x14, 0x18)),
         'brown': ((0x3E, 0x6E, 0x7C), (0x7C, 0xF0, 0xE8), (0x1E, 0x96, 0xA6), (0x0C, 0x3C, 0x4A)),
         'green': ((0xF2, 0xF6, 0xFC), (0xBE, 0xE6, 0xFF), (0x62, 0xA8, 0xE4), (0x2C, 0x52, 0x8A))}


def main():
    made = []
    base = Image.open(ART / 'zerom_workshop_silver.png').convert('RGB')
    for name, colours in TIERS.items():
        swap = dict(zip((FRAME, LIGHT, CELL, GAP), colours))
        im = Image.new('RGBA', (16, 16))
        for i in range(256): im.putpixel((i % 16, i // 16), swap[base.getpixel((i % 16, i // 16))] + (255,))
        for x, y in ((0, 0), (15, 0), (0, 15), (15, 15)): im.putpixel((x, y), colours[3] + (255,))      # studs, so a tier shows from its edge too
        made.append((f'zerom_workshop_{name}.png', im))
    steel, im = Image.open(ART / 'zerom_mek_ore_yellow.png').convert('RGB'), Image.new('RGBA', (16, 16))
    for i in range(256):
        r, g, b = steel.getpixel((i % 16, i // 16))
        v = min(1, max(0, ((r + g + b) / 3 - 40) / 170))
        im.putpixel((i % 16, i // 16), (int(96 + 156 * v), int(122 + 132 * v), int(160 + 95 * v), 255))
    made.append(('zerom_mek_ore_lime.png', im))
    for name, im in made: im.save(ART / name)
    if len(sys.argv) > 1:
        sheet = Image.new('RGB', (150 * 6, 150), (60, 64, 76))
        for i, n in enumerate(('zerom_workshop_silver.png', *(n for n, _ in made[:3]), 'zerom_workshop_cyan.png', made[3][0])):
            sheet.paste(Image.open(ART / n).convert('RGB').resize((140, 140), 0), (5 + i * 150, 5))
        sheet.save(sys.argv[1])


if __name__ == '__main__':
    main()
