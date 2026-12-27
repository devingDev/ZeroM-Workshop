"""4J FUI screen files (Minecraft PS Vita UI: FurnaceMenuVita.fui, skinInGame.fui, ...) <-> JSON.

  python tools/fui.py dump  <file.fui> [out.json]   readable JSON (bitmaps as base64 PNG/JPEG data)
  python tools/fui.py build <file.json> <out.fui>   back to a .fui
  python tools/fui.py check <file.fui>...           dump + build must give the same bytes

Layout (refs/mcwiiu-reconstructed game/ui/fuiFile.cpp; little endian on the Vita): a 0x98 header
(signature, file length, data length, name[64], 15 counts, stage rect), then fixed-size records in
this order: timelines, actions, shapes, shape components, verts, frames, events, event names,
references, edit texts, font names, symbols, import assets, bitmaps, then the image bytes.
A timeline is a movie clip: frames hold events that place objects (shape, timeline, bitmap,
reference = a symbol of an imported file, edit text, code-drawn rect) with a matrix, depth and name.
"""
import base64, json, struct, sys

HEADER = '<III64s15I4f'
COUNTS = ['timelines', 'eventNames', 'actions', 'shapes', 'shapeComponents', 'verts', 'frames', 'events',
          'references', 'editTexts', 'symbols', 'bitmaps', 'imageBytes', 'fontNames', 'imports']
OBJECT_TYPES = {0: 'none', 1: 'shape', 2: 'timeline', 3: 'bitmap', 4: 'reference', 5: 'edittext', 6: 'codegenrect'}
OBJECT_IDS = {v: k for k, v in OBJECT_TYPES.items()}


def cstr(b):
    return b.split(b'\0', 1)[0].decode('latin-1')


def pad(s, n):
    b = s.encode('latin-1')
    assert len(b) < n, (s, n)
    return b + b'\0' * (n - len(b))


def raw(b):
    """bytes after the string's 0 that are not 0 (4J's tool leaves junk there): kept so the file rebuilds"""
    end = b.find(b'\0')
    tail = b[end + 1:] if end >= 0 else b''
    return tail.hex() if tail.strip(b'\0') else None


def withtail(s, n, tail):
    b = pad(s, n)
    if tail:
        t = bytes.fromhex(tail)
        k = len(s.encode('latin-1')) + 1
        b = b[:k] + t + b[k + len(t):]
    return b[:n]


# record formats: (name, struct format, fields)
REC = {
    'timelines': ('<I4H4f', ['symbol', 'frameIndex', 'frameCount', 'actionIndex', 'actionCount',
                              'xMin', 'xMax', 'yMin', 'yMax']),
    'actions': ('<BBh64s64s', ['type', 'pad', 'frame', 'target', 'value']),
    'shapes': ('<II I4f', ['symbol', 'componentIndex', 'componentCount', 'xMin', 'xMax', 'yMin', 'yMax']),
    'shapeComponents': ('<II I6f II', ['fill', 'color', 'bitmap', 'a', 'b', 'c', 'd', 'tx', 'ty',
                                       'vertexOffset', 'vertexCount']),
    'verts': ('<2f', ['x', 'y']),
    'frames': ('<64sII', ['name', 'eventIndex', 'eventCount']),
    'events': ('<4B3Hh6f8fI', ['flags', 'renderFlags', 'objectType', 'blend', 'depth', 'object', 'clipDepth',
                              'name', 'a', 'b', 'c', 'd', 'tx', 'ty',
                              'rMul', 'gMul', 'bMul', 'aMul', 'rAdd', 'gAdd', 'bAdd', 'aAdd', 'color']),
    'eventNames': ('<64s', ['name']),
    'references': ('<I64sI', ['symbol', 'name', 'import']),
    'editTexts': ('<I4fifIB3s4fBBBB256s', ['symbol', 'xMin', 'xMax', 'yMin', 'yMax', 'font', 'fontScale',
                                            'color', 'align', 'pad', 'leftMargin', 'rightMargin', 'indent', 'leading',
                                            'wordWrap', 'multiline', 'password', 'readOnly', 'text']),
    'fontNames': ('<i256s', ['font', 'name']),
    'symbols': ('<64sII', ['name', 'type', 'object']),
    'imports': ('<64s', ['name']),
    'bitmaps': ('<I6Ii', ['symbol', 'type', 'width', 'height', 'imageOffset', 'imageSize', 'jpegSize',
                          'texture']),
}
ORDER = ['timelines', 'actions', 'shapes', 'shapeComponents', 'verts', 'frames', 'events', 'eventNames',
         'references', 'editTexts', 'fontNames', 'symbols', 'imports', 'bitmaps']
STR_LEN = {'name': 64, 'target': 64, 'value': 64, 'text': 256}


def strlen(kind, field):
    return 256 if kind == 'fontNames' and field == 'name' else STR_LEN[field]


def load(data):
    sig, flen, dlen, name, *rest = struct.unpack_from(HEADER, data, 0)
    counts = dict(zip(COUNTS, rest[:15]))
    out = {'signature': sig, 'fileLength': flen, 'name': cstr(name), 'stage': list(rest[15:])}
    if raw(name):
        out['nameTail'] = raw(name)
    assert dlen + 0x98 == len(data), (dlen, len(data))
    pos = 0x98
    for kind in ORDER:
        fmt, fields = REC[kind]
        size = struct.calcsize(fmt)
        recs = []
        for i in range(counts[kind]):
            vals = struct.unpack_from(fmt, data, pos)
            pos += size
            r = {}
            for f, v in zip(fields, vals):
                if f == 'pad':   # padding: 4J's tool leaves junk there, kept so the file rebuilds
                    r[f] = v.hex() if isinstance(v, bytes) else v
                elif isinstance(v, bytes):
                    r[f] = cstr(v)
                    if raw(v):
                        r[f + 'Tail'] = raw(v)
                else:
                    r[f] = v
            if kind == 'symbols':
                r['type'] = OBJECT_TYPES.get(r['type'], r['type'])
            if kind == 'events':
                r['objectType'] = OBJECT_TYPES.get(r['objectType'], r['objectType'])
            recs.append(r)
        out[kind] = recs
    images = data[pos:]
    assert len(images) == counts['imageBytes'], (len(images), counts['imageBytes'])
    for b in out['bitmaps']:
        b['data'] = base64.b64encode(images[b['imageOffset']:b['imageOffset'] + b['imageSize']]).decode()
    out['imageBytes'] = len(images)   # with the padding between pictures
    return out


def save(doc):
    """doc -> .fui bytes. Bitmap offsets/sizes are recomputed unless the raw image block is given."""
    body = b''
    counts = {k: len(doc.get(k, [])) for k in ORDER}
    images = bytearray()
    for b in doc.get('bitmaps', []):   # a picture keeps its offset (vanilla files); new ones go at the end
        blob = base64.b64decode(b['data'])
        at = b.get('imageOffset')
        if at is None or at < len(images):
            at = len(images) + (-len(images) % 4)
        images += b'\0' * (at - len(images))
        images[at:at + len(blob)] = blob
        b['imageOffset'], b['imageSize'] = at, len(blob)
    images += b'\0' * (doc.get('imageBytes', 0) - len(images))
    images = bytes(images)
    counts['imageBytes'] = len(images)
    for kind in ORDER:
        fmt, fields = REC[kind]
        for r in doc.get(kind, []):
            vals = []
            for f in fields:
                v = r[f]
                if kind == 'symbols' and f == 'type' or kind == 'events' and f == 'objectType':
                    v = OBJECT_IDS.get(v, v)
                if f == 'pad':
                    v = bytes.fromhex(v) if isinstance(v, str) else v
                elif f in STR_LEN and isinstance(v, str):
                    v = withtail(v, strlen(kind, f), r.get(f + 'Tail'))
                vals.append(v)
            body += struct.pack(fmt, *vals)
    head = struct.pack(HEADER, doc.get('signature', 0x46554901), doc.get('fileLength', 0), len(body) + len(images),
                       withtail(doc['name'], 64, doc.get('nameTail')), *[counts[k] for k in COUNTS],
                       *doc['stage'])
    return head + body + images


def main(a):
    if len(a) >= 2 and a[0] == 'dump':
        doc = load(open(a[1], 'rb').read())
        text = json.dumps(doc, indent=1)
        if len(a) > 2:
            open(a[2], 'w').write(text)
        else:
            print(text)
    elif len(a) == 3 and a[0] == 'build':
        open(a[2], 'wb').write(save(json.load(open(a[1]))))
    elif len(a) >= 2 and a[0] == 'check':
        bad = 0
        for p in a[1:]:
            data = open(p, 'rb').read()
            try:
                again = save(json.loads(json.dumps(load(data))))
                ok = again == data
            except Exception as e:
                ok, again = False, repr(e).encode()
            if not ok:
                bad += 1
                print('DIFFERS', p, len(data), len(again))
        print(f'{len(a) - 1 - bad}/{len(a) - 1} files rebuild byte for byte')
        return 1 if bad else 0
    else:
        print(__doc__)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
