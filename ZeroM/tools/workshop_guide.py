"""Generate the self-contained player reference from the compiled Workshop catalogue."""
from pathlib import Path
import base64
import json
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]

# The block art uses the order of the sixteen data values in the game.
COLOURS = ('white', 'orange', 'magenta', 'light_blue', 'yellow', 'lime', 'pink', 'gray',
           'silver', 'cyan', 'purple', 'blue', 'brown', 'green', 'red', 'black')
BLOCKS = {254: 'pipe', 1048: 'mek_ore', 1049: 'mek_machine', 1050: 'mek_gas', 1051: 'workshop'}
ICONS = {1016: 'backpack', 1017: 'wand', 1018: 'wand_stone', 1020: 'disk_1k', 1021: 'disk_4k', 1022: 'disk_16k', 1023: 'disk_64k',
         1030: 'wireless_grid', 1112: 'basic_circuit', 1113: 'advanced_circuit',
         1142: 'coke', 1143: 'core', 1144: 'helmet', 1145: 'chest', 1146: 'legs', 1147: 'boots',
         1148: 'pick', 1149: 'blade', 1150: 'gravity_unit'}
CHAPTER_ART = {'heat': 'mek_machine_light_blue', 'controller': 'pipe_silver',
               'cable': 'pipe_cyan', 'storage_grid': 'pipe_purple', 'item_pipe': 'pipe_white',
               'universal_pipe': 'pipe_lime', 'drive': 'pipe_green', 'disk': 'disk_1k',
               'importer': 'pipe_blue', 'exporter': 'pipe_brown'}
KITCHEN = {'Cutting Board': 'k_board_top', 'Cooking Pot': 'k_pot_side', 'Stove': 'k_stove_front',
           'Smeltery': 'k_smelter_lit', 'Tool Forge': 'k_forge_side'}
BEYOND = {'Rocket': 'b_rocket', 'Rocket Fuel': 'b_rocket_fuel', 'Titanium': 'b_titanium', 'Ember': 'b_ember', 'Star Core': 'b_star_core', 'Big Torch': 'b_big_torch'}
EXTRA_ART = ('coke', 'coke_oven', 'enriched_iron', 'iron_dust', 'enriched_carbon', 'enriched_redstone',
             'osmium_dirty_dust', 'osmium_slurry', 'osmium_clean_slurry', 'fissile_fuel',
             'nuclear_waste', 'mek_ore_white')


def icon_key(item, variant, name):
    if item in BLOCKS:
        return f'{BLOCKS[item]}_{COLOURS[variant]}'
    if name in KITCHEN:
        return KITCHEN[name]
    if name in BEYOND:
        return BEYOND[name]
    if item >= 1000:
        return ICONS.get(item, name.lower().replace(' ', '_'))
    # Vanilla names and letters in the offline file. Game artwork stays on the Vita.
    return None


def png_uri(path):
    return 'data:image/png;base64,' + base64.b64encode(path.read_bytes()).decode('ascii')


def embedded_art(items):
    keys = set(EXTRA_ART)
    keys.update(item['icon'] for item in items.values() if 'icon' in item)
    art = {}
    for key in sorted(keys):
        filename = CHAPTER_ART.get(key, key)
        folder = 'KitchenMod' if filename.startswith(('k_', 'titanium_', 'mars_steel')) else 'BeyondMod' if filename.startswith('b_') else 'PipezMod' if filename.startswith(('pipe_', 'disk_', 'wireless_', 'backpack', 'wand')) else 'MekanismMod'
        art[key] = png_uri(ROOT / folder / 'assets' / ('zerom_' + filename + '.png'))
    return art


def machine_art():
    ui = ROOT / 'MekanismMod' / 'ui'
    images = {key: png_uri(ui / ('gauge_' + key + '.png')) for key in (*'CRDWHOE', 'off')}
    images['bolt'] = png_uri(ui / 'bolt.png')
    return images


def machine_diagram(fields, card, items):
    """Decode the two passes and three gauge rows exported by workshopMachine()."""
    name = card['name']
    if len(fields) != 32 or 'machine' not in card or 'diagram' in card:
        raise ValueError('Unexpected machine diagram for ' + name)
    powered, left, centre, right, *triples, guide_runs = fields
    if powered not in ('0', '1') or not centre or not right or int(guide_runs) < 1:
        raise ValueError('Invalid machine layout for ' + name)

    slots, meters, linked = [], [], set()
    for i in range(0, len(triples), 3):
        title, a, b = triples[i:i+3]
        slot = i < 18
        source, amount = (int(b), int(a)) if slot else (int(a), int(b))
        if not 0 <= source <= len(card['parts']) or (not title and (source or amount)):
            raise ValueError('Invalid machine input link for ' + name)
        if source:
            linked.add(source)
        if slot:
            if title and (title not in items or amount < 1):
                raise ValueError('Invalid slot for ' + name)
            slots.append(dict(item=title, count=amount, source=source) if title else None)
        elif title:
            meters.append(dict(name=title, change=amount, source=source))
    passes = [slots[:3]]
    if any(slots[3:]):
        passes.append(slots[3:])
    if (len(linked) != len(card['parts']) or any(not row[1] or not row[2] or
            (not left and row[0]) for row in passes)):
        raise ValueError('Incomplete machine diagram for ' + name)
    return dict(powered=bool(int(powered)), labels=[left, centre, right], passes=passes, meters=meters,
                guideRuns=int(guide_runs))


def check_index(exe, sync, guide=None):
    """Use the host application's catalogue. Never parse a C++ initializer."""
    items = {}
    order = []
    process_row = 0
    aliases = {name: key for key, name in CHAPTER_ART.items()}
    rows = subprocess.check_output([str(exe), '--catalogue']).decode('utf8').splitlines()
    for line in rows:
        kind, name, *fields = line.split('\t')
        if kind == 'I':
            item, variant, hint, source = fields
            if name in items:
                raise ValueError('Ambiguous item ' + name)
            items[name] = dict(name=name, hint=hint) if hint else dict(name=name)
            if source:
                items[name]['source'] = source
            icon = icon_key(int(item), int(variant), name)
            if icon:
                items[name]['icon'] = aliases.get(icon, icon)
            continue
        card = items[name]
        if kind == 'D':
            card['diagram'] = machine_diagram(fields, card, items)
            continue
        if 'parts' in card:
            raise ValueError('Ambiguous recipe for ' + name)
        order.append(name)
        if kind == 'R':
            amount, group, row, shapeless, station, note, cells, *ingredients = fields
            card.update(group=group, row=int(row), station=station, cells=cells)
            if int(shapeless):
                card['shapeless'] = True
            if note:
                card['note'] = note
        elif kind == 'P':
            amount, machine, steps, tip, *ingredients = fields
            process_row += 1
            card.update(group='Processing', row=process_row, machine=machine, steps=steps, note=tip)
        else:
            raise ValueError('Unexpected catalogue record ' + kind)
        parts = []
        for i in range(0, len(ingredients), 3):
            key, count, batches = ingredients[i:i + 3]
            parts.append([key, int(count), int(batches)])
        card.update(amount=int(amount), parts=parts)

    if any('machine' in item and 'diagram' not in item for item in items.values()):
        raise ValueError('Missing machine diagrams. Rebuild the Workshop catalogue exporter.')
    if guide is None:
        guide = ROOT / 'docs' / 'WORKSHOP_ROUTE.html'
    html = guide.read_text(encoding='utf8')
    start = '// BEGIN GENERATED CATALOGUE\n'
    end = '// END GENERATED CATALOGUE'
    if html.count(start) != 1 or html.count(end) != 1:
        raise SystemExit('Expected one recipe catalogue in ' + str(guide))
    before, old = html.split(start)
    old, after = old.split(end)
    order.extend(name for name, item in items.items() if 'parts' not in item)
    records = [json.dumps(items[key], separators=(',', ':')).replace('<', r'\u003c') for key in order]
    art = embedded_art(items)
    data = 'const art = ' + json.dumps(art, indent=2) + '\n'
    data += 'const machineArt = ' + json.dumps(machine_art(), indent=2) + '\n'
    data += 'const catalogue = [\n' + ',\n'.join(records) + '\n]\n'
    if old != data:
        if not sync:
            raise SystemExit('Offline recipes changed. Run dev test journal --sync-guide.')
        with tempfile.TemporaryDirectory(dir=guide.parent) as tmp:
            updated = Path(tmp) / guide.name
            updated.write_bytes((before + start + data + end + after).encode('utf8'))
            updated.replace(guide)
    print(f'PASS  {len(items)} offline items match the journal catalogue, {len(art)} embedded mod icons', flush=True)
