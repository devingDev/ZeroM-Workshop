"""Make the Netherite pictures from your own copy of Minecraft: Java Edition 1.16.5.

  python tools/netherite_art.py PATH\\TO\\1.16.5.jar
  python tools/netherite_art.py --placeholders

The jar lies in .minecraft/versions/1.16.5 after the launcher has installed that version. The pictures are Mojang's:
they go to NetheriteMod/assets, git ignores them there, and they must not be published. The next build turns them
into headers.

Without them dev.cmd draws plain placeholders of its own, so that a fresh copy builds and passes its tests. Real
pictures are never replaced by placeholders.
"""
import os
import sys
import zipfile

ITEMS = ('ingot', 'scrap', 'sword', 'pickaxe', 'axe', 'shovel', 'hoe', 'helmet', 'chestplate', 'leggings', 'boots')
FILES = {f'item/netherite_{i}.png': f'netherite_{i}.png' for i in ITEMS}
FILES.update({f'block/ancient_debris_{s}.png': f'ancient_debris_{s}.png' for s in ('side', 'top')})
FILES.update({f'models/armor/netherite_layer_{n}.png': f'netherite_layer_{n}.png' for n in (1, 2)})


OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'NetheriteMod', 'assets')


def placeholders(out=OUT):
    """Draw a simple tile for every picture that is missing. Returns how many."""
    missing = [n for n in FILES.values() if not os.path.exists(os.path.join(out, n))]
    if not missing:
        return 0
    from PIL import Image, ImageDraw
    os.makedirs(out, exist_ok=True)
    for name in missing:
        armour = 'layer' in name
        size = (64, 32) if armour else (16, 16)
        block = name.startswith('ancient')
        img = Image.new('RGBA', size, (86, 62, 58, 255) if block else (70, 62, 72, 255) if armour else (0, 0, 0, 0))
        d = ImageDraw.Draw(img)
        if not armour:
            shade = 90 + 11 * (sorted(FILES.values()).index(name) % 12)
            d.rectangle((2, 2, 13, 13), fill=(70, 62, 72, 255), outline=(shade, 90, 150, 255))
            d.line((5, 10, 10, 5), fill=(shade, 200, 200, 255))
        img.save(os.path.join(out, name))
    return len(missing)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = OUT
    if sys.argv[1] == '--placeholders':
        print(f'{placeholders()} placeholders in {out}')
        return
    os.makedirs(out, exist_ok=True)
    with zipfile.ZipFile(sys.argv[1]) as jar:
        for src, name in FILES.items():
            data = jar.read('assets/minecraft/textures/' + src)
            with open(os.path.join(out, name), 'wb') as f:
                f.write(data)
    print(f'{len(FILES)} pictures in {out}')


if __name__ == '__main__':
    main()
