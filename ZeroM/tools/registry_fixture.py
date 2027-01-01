"""Compile the pack's real registration code without linking Vita or Minecraft.

The SDK-only entrypoints also install game hooks. Keep just their data tables,
registration loops and loader functions. Refuse to silently skip a new call.
"""
from pathlib import Path
import re


def read(path):
    return path.read_text(encoding='utf8')


def section(text, start, stop):
    begin = text.index(start)
    return text[begin:text.index(stop, begin)]


def loader_tables():
    src = Path('ZeroM-base/src')
    strings = read(src / 'gamemodloader.c')
    icons = read(src / 'itemicons.c')
    images = read(src / 'modtextures.c')
    return '\n'.join((
        section(strings, '#define MAX_STRINGS', '/* mod API v6:'),
        section(icons, '#define NAME_LEN', 'typedef struct { uint32_t raw'),
        section(icons, 'static int sameName(', 'static int atlasType('),
        # Use native pointer widths for the fixture's image, leaving the algorithm intact.
        section(icons, 'static void expandImage(', '/* The atlas image can come')
            .replace('img, 0x28', 'img, width').replace('img, 0x2C', 'img, height'),
        section(icons, '#define V_INSET_MOVT', 'static SceUID patchUids'),
        section(images, '#define MAX_IMAGES', '/* Game image allocation'),
        section(images, 'int registerImage(', '/* called by the getImageResource'),
        section(images, 'int registerArmorModel(', 'tai_hook_ref_t *armorloc_ref'),
    ))


CALL = re.compile(r'(?:->\s*register(String|ItemIcon(?:Ex)?|Image|ArmorModel)|\baddStaticIcon)\s*\(')


def fixture(name, folder):
    if name == 'kitchen':   # its registrations are a header without game calls: run it as it is
        return 'namespace kitchen {\n#include "KitchenMod/src/register.h"\nstatic void run(Registry *z) { z->owner = "kitchen"; ' \
               'crops::registerAll(z, [z](const uint16_t *name, const uint8_t *pixels, int type) { ' \
               'return z->registerStaticIcon(name, pixels, type); }, snprintf); }\n}'
    if name == 'beyond':
        return '#include "BeyondMod/src/register.h"\nnamespace beyond {\nstatic void run(Registry *z) { z->owner = "beyond"; ' \
               'registerAll(z, [z](const uint16_t *name, const uint8_t *pixels, int type) { ' \
               'return z->registerStaticIcon(name, pixels, type); }); }\n}'
    src = folder / 'src'
    texts = {p.name: read(p) for p in src.iterdir() if p.suffix in ('.cpp', '.c', '.h', '.inc')}
    declarations, loops = [], []
    for filename, text in sorted(texts.items()):
        calls = [m for m in CALL.finditer(text) if m[1] != 'ArmorModel']
        if not calls:
            continue
        if filename not in ('main.cpp', 'debris.cpp'):
            raise ValueError(f'Add {src / filename} to the registry fixture')
        for header in re.findall(r'#include "(icon_\w+\.h|netherite_icons\.h)"', text):
            declarations.append(f'#include "{folder.as_posix()}/include/{header}"')
        declarations.extend(re.findall(r'enum\s*:\s*uint32_t\s*\{\s*STR_[^}]*\};|'
                                       r'static const uint32_t STR_[^;]+;', text))
        # Take the whole block, including table loops and conditional registrations.
        start = text.rfind('\n', 0, calls[0].start())
        stop = text.index('\n', text.index(';', calls[-1].end()))
        loops.append(text[start:stop])
    main = texts['main.cpp']
    if name == 'mekanism':
        declarations.append('#include "MekanismMod/src/workshop_art.h"')
        loops.append(section(main, 'for (int id = MEKA_HELM;', 'void **claySlots ='))
    elif name == 'netherite':
        declarations += [section(main, 'struct ToolDef {', 'static const int INGOT_ID'),
                         'static void *armor[NUM_ARMOR];',
                         'static void *makeArmor(const ArmorDef &a) { return ourItem(a.id); }']
        create = section(main, 'static void onItemsReady(void *)', 'void *debrisItem =')
        loops.append('int ar = 0;\n' + section(create, 'for (int i = 0; i < NUM_ARMOR;', 'LOG('))
    body = '\n'.join(loops)
    if sorted(CALL.findall(body)) != sorted(CALL.findall('\n'.join(texts.values()))):
        raise ValueError(f'Not all {name} registrations were included')
    if 'addStaticIcon(' in body:
        body = 'auto addStaticIcon = [z](const uint16_t *name, const uint8_t *pixels, int type) { ' \
               'return z->registerStaticIcon(name, pixels, type); };\n' + body
    return '\n'.join([f'namespace {name} {{', *declarations,
                      'static void run(Registry *z) {',
                      f'z->owner = "{name}";',
                      'Registry *zmData = z, *zm = z; bool ownTextures = false;',
                      body, '(void)zmData; (void)zm; (void)ownTextures;', '}', '}'])


def prepare(tmp, targets):
    modules = {name: folder for name, (folder, output) in targets.items()
               if output.endswith('mod.suprx')}
    pack = ['mekanism', 'pipez', 'kitchen', 'beyond']
    parts = [fixture(name, folder) for name, folder in modules.items()]
    parts.append('static void checkPack(Registry &api) {')
    for group, label in ((pack, 'Workshop'), ([n for n in modules if n not in pack], f'all {len(modules)} mods')):
        parts.extend(f'{name}::run(&api);' for name in group)
        parts.append(f'report("{label}");')
    parts.append('}')
    (tmp / 'loader_tables.inc').write_text(loader_tables(), encoding='utf8')
    (tmp / 'mod_registrations.inc').write_text('\n'.join(parts), encoding='utf8')
