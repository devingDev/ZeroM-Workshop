"""Build a container screen (.fui) for the Vita from a short JSON description.

  python tools/fui_screen.py <screen.json> <name>Vita.fui   one screen selected by its movie name
  python tools/fui_screen.py <screen.json> <out.h>        C header with every screen of "names" (or "name"):
                                                          arrays SCREEN_<name>, for a mod to embed
dev.cmd builds every <mod>/ui/*.json into <mod>/include/screen_<json name>.h.

The file is made from scratch: our pictures (PNG files next to the JSON) plus the game's own parts by name
(slot lists, labels, progress bars, the panel; imported from skinInGame / skinGraphicsInGame /
skinLabels like the game's screens do). Nothing of the game's files is copied.

JSON:
{
 "name": "ZmMek4",                      the movie name: the file is <name>Vita.fui
 "names": ["ZmMek0", "ZmMek1"],         or several screens with the same layout
 "layoutPrefix": "ZmWks",              embed each distinct layout once under this prefix
 "document": "fourj.documents.FurnaceMenu",   the game's screen class (it finds its controls by name)
 "size": [260, 290],                    panel size (the game's furnace panel; the inventory sits at the bottom)
 "gauges": {"ZmMekK": "WHO"},           rows with a material label, liquid bar and value, in display order
 "laneArrows": true,                    a downward progress arrow per column between Inputs and Outputs
 "gaugeTop": 139, "gaugeRoom": 0,       top y and rows already covered by the panel height
 "captions": true,                      caption each visible furnace slot with its role
 "singleInput": ["ZmMekK"],             omit unused fuel slot, centre the working pair
 "title": "Furnace_text",               name of the title label (default)
 "elements": [
  {"name": "Ingredient", "slots": [columns, rows], "size": 34, "at": [x, y]},
  {"name": "Ingredient_Label", "label": "left|right|center", "width": 110, "at": [x, y]},
  {"name": "FurnaceArrow", "part": "fourj.ProgressBars.FJ_FurnaceArrow_Small", "at": [x, y], "scale": [1, 1]},
  {"name": "FurnaceFire", "bar": "FJ_FurnaceFlame_Small", "off": "off.png", "on": "on.png", "at": [x, y]},
        a progress bar with our own pictures: the game's class for that bar fills "on" over "off"
  {"image": "bolt.png", "at": [x, y], "scale": [1, 1]}
 ]
}
Elements without a name are only pictures. The inventory (3 x 9), the hotbar, their label, the title and the
cursor are added in the game's places.
"""
import base64, io, json, os, struct, sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fui

IMPORTS = ['skinGraphicsInGame.swf', 'skinInGame.swf', 'skinLabels.swf']
SLOT_LIST = 'fourj.listClasses.FJ_SlotList'
LABEL = 'fourj.Labels.FJ_Label_SmallBlack'
CURSOR = 'fourj.Cursor.FJ_Cursor_Small'
PANEL = 'FJ_panel9Grid_16'
SLOT_LIST_BASE = 50.0   # FJ_SlotList is 50 x 50 at scale 1
PANEL_BASE = 48.0       # FJ_panel9Grid_16 is 48 x 48 at scale 1
LABEL_BASE = 172.0      # FJ_Label_SmallBlack's width at scale 1
STAGE = (720.0, 408.0)
ALIGN = {'left': None, 'right': '3', 'center': '2'}


def png_size(blob):
    assert blob[:8] == b'\x89PNG\r\n\x1a\n', 'not a PNG'
    return struct.unpack('>II', blob[16:24])


def event(kind, obj, depth, name=-1, at=(0, 0), scale=(1, 1), flags=5, render=0):
    return {'flags': flags, 'renderFlags': render, 'objectType': kind, 'blend': 0, 'depth': depth, 'object': obj,
            'clipDepth': 0, 'name': name, 'a': float(scale[0]), 'b': 0.0, 'c': 0.0, 'd': float(scale[1]),
            'tx': float(at[0]), 'ty': float(at[1]), 'rMul': 0.0, 'gMul': 0.0, 'bMul': 0.0, 'aMul': 0.0,
            'rAdd': 0.0, 'gAdd': 0.0, 'bAdd': 0.0, 'aAdd': 0.0, 'color': 0}


class Screen:
    def __init__(self, spec, folder):
        self.spec, self.folder = spec, folder
        self.bitmap_ids = {}
        self.d = {'signature': 0x46554901, 'fileLength': 0, 'name': spec.get('movie', spec['name']) + 'Vita.swf',
                  'stage': [0.0, STAGE[0], 0.0, STAGE[1]], 'imageBytes': 0}
        for k in fui.ORDER:
            self.d[k] = []
        self.d['imports'] = [{'name': n} for n in IMPORTS]

    def ref(self, name):
        refs = self.d['references']
        for i, r in enumerate(refs):
            if r['name'] == name:
                return i
        refs.append({'symbol': 0xFFFFFFFF, 'name': name, 'import': 0})
        return len(refs) - 1

    def name(self, text):
        names = self.d['eventNames']
        names.append({'name': text})
        return len(names) - 1

    def bitmap(self, file):
        """the game reads its pictures as B,G,R,A: red and blue are swapped here"""
        if file in self.bitmap_ids:
            return self.bitmap_ids[file]
        img = Image.open(os.path.join(self.folder, file)).convert('RGBA')
        r, g, b, a = img.split()
        out = io.BytesIO()
        Image.merge('RGBA', (b, g, r, a)).save(out, 'PNG', optimize=True)
        blob = out.getvalue()
        w, h = png_size(blob)
        sym = len(self.d['symbols'])
        self.d['symbols'].append({'name': 'zm_' + os.path.splitext(file)[0], 'type': 'bitmap',
                                  'object': len(self.d['bitmaps'])})
        self.d['bitmaps'].append({'symbol': sym, 'type': 0, 'width': w, 'height': h,
                                  'data': base64.b64encode(blob).decode(), 'jpegSize': 0, 'texture': 0})
        index = len(self.d['bitmaps']) - 1
        self.bitmap_ids[file] = index
        return index

    def timeline(self, frames, actions=(), symbol=None):
        """frames: list of (frame name, [events]); returns the timeline index"""
        d = self.d
        t = {'symbol': 0xFFFFFFFF, 'frameIndex': len(d['frames']), 'frameCount': len(frames),
             'actionIndex': len(d['actions']), 'actionCount': len(actions),
             'xMin': 0.0, 'xMax': 0.0, 'yMin': 0.0, 'yMax': 0.0}
        for fname, evs in frames:
            d['frames'].append({'name': fname, 'eventIndex': len(d['events']), 'eventCount': len(evs)})
            d['events'].extend(evs)
        d['actions'].extend(actions)
        d['timelines'].append(t)
        index = len(d['timelines']) - 1
        if symbol:
            t['symbol'] = len(d['symbols'])
            d['symbols'].append({'name': symbol, 'type': 'timeline', 'object': index})
        return index

    def build(self):
        spec = self.spec
        w, h = spec.get('size', [260, 290])
        movie = spec['name']
        rows = spec.get('gauges', {}).get(movie, '')
        if len(rows) > 3 or len(set(rows)) != len(rows) or any(k not in 'WHOERCDP' for k in rows):
            raise ValueError(f'{movie} has invalid gauge rows {rows!r}')
        h += max(0, len(rows) - spec.get('gaugeRoom', 0)) * 18
        main, actions = [], []
        depth = [1]

        def place(kind, obj, name=None, at=(0, 0), scale=(1, 1)):
            depth[0] += 1
            main.append(event(kind, obj, depth[0], self.name(name) if name else -1, at, scale))

        def act(kind, target, value):
            actions.append({'type': kind, 'pad': 0, 'frame': -1, 'target': target, 'value': value})

        # timelines are numbered in creation order: the document must be timeline 0? (the game's files have it
        # first); build the parts first into a list and the document last, then move it to the front.
        background = self.timeline([('', [event('reference', self.ref(PANEL), 1, scale=(w / PANEL_BASE,
                                                                                         h / PANEL_BASE))])])
        main.append(event('timeline', background, 1, self.name('BackgroundPanel'), (3, 0)))

        def slots(name, cols, rows, size, at):
            place('reference', self.ref(SLOT_LIST), name, at, (cols * size / SLOT_LIST_BASE,
                                                               rows * size / SLOT_LIST_BASE))
            act(17, name, 'false')
            act(16, name, str(size))

        def label(name, width, align, at):
            place('reference', self.ref(LABEL), name, at, (width / LABEL_BASE, 1))
            if ALIGN.get(align):
                act(5, name, ALIGN[align])
                for k in (6, 7, 9, 8):
                    act(k, name, 'false')

        elements = list(spec['elements'])
        for i, kind in enumerate(rows):
            y = spec['gaugeTop'] + 18 * i
            # The burner has no item slots, so its bank starts beside the
            # power bar. Keep room for both "Hydrogen" and "16,000 mB".
            compact = y < 118 and movie not in spec.get('passive', ())
            left = 30 if compact else 15
            if y + 16 > h - 151 or h > STAGE[1]:
                raise ValueError(f'{movie} gauge would overlap inventory or overflow the stage')
            elements.extend([
                {'image': f'mat_{kind}.png', 'at': [left - 1, y + 1], 'scale': [0.875, 0.875]},
                {'name': f'Material{i}', 'label': 'left', 'width': 58, 'at': [left + 13, y]},
                {'name': f'Gauge{i}', 'bar': 'FJ_FurnaceArrow_Small',
                 'symbol': f'zerom.row{i}.FJ_FurnaceArrow_Small',
                 'on': 'gauge_R.png' if kind == 'P' else f'gauge_{kind}.png',
                 'off': 'gauge_off.png', 'at': [left + 71, y + 2],
                 'scale': [0.82 if compact else 0.92, 1]},
                {'name': f'Volume{i}', 'label': 'right', 'width': 68, 'at': [181, y]}])

        for e in elements:
            at = e.get('at', [0, 0])
            name = e.get('name')
            if movie in spec.get('singleInput', ()):
                if name == 'Fuel':
                    at = [-400, -400]
                elif name in ('Ingredient', 'FurnaceArrow', 'Result'):
                    at = [{'Ingredient': 65, 'FurnaceArrow': 115, 'Result': 163}[name], at[1]]
            # Retain hidden furnace controls. The original menu still resolves them by name.
            if movie in spec.get('passive', ()):
                if e.get('image') == 'bolt.png':
                    continue
                if e.get('name') == 'FurnaceFire':
                    at = [-400, -400]
            if movie in spec.get('noArrow', ()) and e.get('name') == 'FurnaceArrow':
                at = [-400, -400]
            if 'slots' in e:
                size = e.get('size', 34)
                slots(name, e['slots'][0], e['slots'][1], size, at)
                if spec.get('captions') and name in ('Ingredient', 'Result', 'Fuel', 'Filter') and at[0] >= 0:
                    width = 60 if name == 'Result' else 50
                    label(name + 'Role', width, 'center', (at[0] + (size - width) / 2, 36))
            elif 'label' in e:
                label(e['name'], e.get('width', 110), e['label'], at)
            elif 'part' in e:
                place('reference', self.ref(e['part']), e.get('name'), at, e.get('scale', (1, 1)))
            elif 'bar' in e:
                on = self.bitmap(e['on'])
                filler = self.timeline([('', [event('bitmap', on, 1)])])
                off = self.bitmap(e['off'])
                bar = self.timeline([('', [event('bitmap', off, 1),
                                           event('timeline', filler, 2, self.name('ProgressBarFiller'))])],
                                    symbol=e.get('symbol', 'zerom.ProgressBars.' + e['bar']))
                place('timeline', bar, e.get('name'), at, e.get('scale', (1, 1)))
            elif 'image' in e:
                place('bitmap', self.bitmap(e['image']), e.get('name'), at, e.get('scale', (1, 1)))
            else:
                raise SystemExit(f'unknown element {e}')

        if spec.get('laneArrows'):
            by_name = {e['name']: e for e in elements if 'name' in e}
            inputs, outputs = by_name['Inputs'], by_name['Outputs']
            x, top = inputs['at']
            size = inputs['size']
            gap = outputs['at'][1] - top - size
            if (inputs['slots'] != outputs['slots'] or inputs['slots'][1] != 1 or
                    size != outputs['size'] or x != outputs['at'][0] or min(size, gap) < 22):
                raise ValueError(f'{movie} needs aligned factory rows with space for arrows')
            # Rotate the native 32 x 32 progress control about its centre. This
            # keeps its mask and filler together as the lane fills downward.
            part = self.ref(by_name['FurnaceArrow']['part'])
            cy = top + size + gap / 2
            for i in range(inputs['slots'][0]):
                cx = x + (i + 0.5) * size
                place('reference', part, f'Lane{i}', (cx + 10, cy - 10))
                main[-1].update(a=0., b=0.625, c=-0.625, d=0.)

        # the game's parts of every container screen
        inv_y = h - 129
        label(spec.get('title', 'Furnace_text'), 234, None, (15, 9))
        label('inventoryLabel', 234, None, (15, inv_y - 21.5))
        slots('inventoryList', 9, 3, 26, (15, inv_y))
        slots('hotbarList', 9, 1, 26, (15, inv_y + 89))
        place('reference', self.ref(CURSOR), 'cursor', (20, 20))

        panel = self.timeline([('', main)], actions, symbol='Panel')
        # the document: the panel slides in and out (the game's frames: Slide_Left, Open, Slide_Right, Closed)
        x0, y0 = (STAGE[0] - w) / 2, (STAGE[1] - h) / 2
        frames = [('Initial', [event('timeline', panel, 1, self.name('MainPanel'), (x0, y0), render=128)])]
        for k in range(1, 15):
            frames.append(('Slide_Left' if k == 1 else 'Open' if k == 14 else '',
                           [event('shape', 0, 1, at=(x0 - 180 * k / 14, y0), flags=4)]))
        frames += [('Slide_Right', [])] + [('', [])] * 4
        for k in range(20, 35):
            frames.append(('Closed' if k == 34 else '', [event('shape', 0, 1, at=(x0 - 168 + 12 * (k - 20), y0),
                                                                flags=4)]))
        stops = [{'type': 30, 'pad': 0, 'frame': f, 'target': '', 'value': ''} for f in (1, 15, 35)]
        doc = self.timeline(frames, stops, symbol=spec.get('document', 'fourj.documents.FurnaceMenu'))
        self.document_first(doc)
        return fui.save(self.d)

    def document_first(self, doc):
        """the game's files have the document as timeline 0: move it there and renumber"""
        d = self.d
        order = [doc] + [i for i in range(len(d['timelines'])) if i != doc]
        new = {old: i for i, old in enumerate(order)}
        d['timelines'] = [d['timelines'][i] for i in order]
        for e in d['events']:
            if e['objectType'] == 'timeline':
                e['object'] = new[e['object']]
        for s in d['symbols']:
            if s['type'] == 'timeline':
                s['object'] = new[s['object']]


def embedded_screens(spec, folder):
    """Alias identical movies inside a group, leaving external per-machine files independent.

    The only field we may ignore is the 64-byte movie name after the first two words.
    A different element, image, frame, action or symbol always gets a separate layout.
    """
    prefix = spec.get('layoutPrefix')
    layouts = {}
    for name in spec.get('names') or [spec['name']]:
        movie = prefix + name[-1] if prefix else name
        data = Screen(dict(spec, name=name, movie=movie), folder).build()
        key = data[:8] + data[72:] if prefix else data
        canonical, path = layouts.setdefault(key, (name, movie))
        yield name, canonical, path, data


def override_name(names, output):
    """An external movie must match the requested machine, even in a shared layout."""
    filename = os.path.basename(output)
    suffix = 'Vita.fui'
    if not filename.endswith(suffix):
        return names[0]  # retain generic preview exports
    selected = filename[:-len(suffix)]
    if selected not in names:
        raise ValueError(f'{filename} requires one of {", ".join(names)} in the input layout')
    return selected


def main(a):
    if len(a) != 2:
        print(__doc__)
        return 2
    spec = json.load(open(a[0]))
    folder = os.path.dirname(os.path.abspath(a[0]))
    names = spec.get('names') or [spec['name']]
    if not a[1].endswith('.h'):
        try:
            name = override_name(names, a[1])
        except ValueError as exc:
            print(exc, file=sys.stderr)
            return 2
        data = Screen(dict(spec, name=name), folder).build()
        open(a[1], 'wb').write(data)
        print(f'{a[1]}: {len(data)} bytes')
        return 0
    src = os.path.relpath(a[0]).replace(chr(92), '/')
    out = [f'/* Generated by tools/fui_screen.py from {src}. Do not edit; edit the JSON. */', '#pragma once']
    for n, canonical, path, data in embedded_screens(spec, folder):
        rows = spec.get('gauges', {}).get(n, '')
        out.append(f'static const char GAUGES_{n}[] = "{rows}";')
        out.append(f'#define MOVIE_{n} u"{path}"')
        if n != canonical:
            out.append(f'#define SCREEN_{n} SCREEN_{canonical}')
            continue
        out.append(f'static const unsigned char SCREEN_{n}[{len(data)}] __attribute__((aligned(4))) = {{')
        for i in range(0, len(data), 24):
            out.append('    ' + ', '.join(f'0x{b:02X}' for b in data[i:i + 24]) + ',')
        out.append('};')
    with open(a[1], 'w', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print(f'{a[1]}: {", ".join(names)}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
