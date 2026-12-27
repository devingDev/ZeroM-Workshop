"""Verify journal captures against the PC build of the same renderer.

The Vita supplies only its visible page state and a lossless screenshot.
A fresh host process renders those values without executing controller input.
"""
from contextlib import contextmanager
import json
from pathlib import Path
import re
import subprocess

FRAME = re.compile(r'^frame (\d{1,5}) ([0-9A-Fa-f]{16} [0-9A-Fa-f]{16} [01](?: [0-9A-Fa-f]{8})?)$', re.M)
MARKS = re.compile(r'^journal ([0-9A-Fa-f]{16}) (map|guide|list|groups|recipe|process|find|uses) ', re.M)


def display_state(output):
    frame, marks = FRAME.findall(output), MARKS.findall(output)
    if len(frame) != 1 or len(marks) != 1:
        raise SystemExit('Missing or ambiguous journal frame. Check the installed loader.')
    version, state = frame[0]
    return f'{version} {marks[0][0]} {state}'


def records(report, folder):
    """Use only saved screenshots, never file paths supplied by the device."""
    with Path(report).open(encoding='utf8') as stream:
        for n, line in enumerate(stream, 1):
            row = json.loads(line)
            name = row.get('screenshot')
            if not name:
                continue
            if not re.fullmatch(r'game_[0-9_]+\.png', name):
                raise SystemExit(f'Unexpected screenshot name on line {n}.')
            yield folder / name, display_state(row['output'])


@contextmanager
def renderer(exe, env):
    from PIL import Image
    with subprocess.Popen([str(exe), '--frames'], env=env, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE) as process:
        def render(state, size):
            if size not in ((720, 408), (960, 544)):
                raise SystemExit(f'Unsupported journal resolution {size}. Use a full game screenshot.')
            w, h = size
            if len(state.split()) == 5:         # no sixth word: Survival
                state += ' 00000000'
            process.stdin.write(f'{state} {w}\n'.encode('ascii'))
            process.stdin.flush()
            raw = process.stdout.read(w * h * 4)
            if len(raw) != w * h * 4:
                raise SystemExit(f'Renderer rejected the journal state {state}. Check the matching build.')
            return Image.frombytes('RGBA', size, raw).convert('RGB')
        try:
            yield render
        finally:
            process.stdin.close()
            process.wait(timeout=10)
        if process.returncode:
            raise SystemExit(f'Journal renderer exited with status {process.returncode}.')


def pixel_error(actual, expected):
    from PIL import ImageChops
    if actual.size != expected.size:
        return f'{actual.size} vs {expected.size}'
    difference = ImageChops.difference(actual, expected)
    box = difference.getbbox()
    if not box:
        return ''
    r, g, b = difference.crop(box).split()
    changed = ImageChops.lighter(r, ImageChops.lighter(g,b))
    count = changed.width * changed.height - changed.histogram()[0]
    noun = 'pixel' if count == 1 else 'pixels'
    return f'{count} differing {noun} in {box}'


def verify(exe, env, rows, source):
    from PIL import Image
    failures = []
    images = pixels = 0
    with renderer(exe, env) as render:
        for filename, state in rows:
            if not filename.is_file():
                raise SystemExit(f'Missing {filename}')
            with Image.open(filename) as raw:
                image = raw.convert('RGB')
            expected = render(state, image.size)
            error = pixel_error(image, expected)
            if error:
                failures.append(f'{filename.name} {error}')
            images += 1
            pixels += image.width * image.height
    if not images:
        raise SystemExit('No captured frames. Record a walk with dev test journal-vita --proof.')
    if failures:
        print(*failures[:8], sep='\n')
        raise SystemExit(f'{len(failures)}/{images} {source} frames differ. '
                         'Check the first mismatch, plugin versions and local texture sheets.')
    print(f'PASS  {images} {source} frames, {pixels} RGB pixels match a fresh PC replay', flush=True)


def check_previews(exe, env, manifest, folder):
    rows = [row.split('\t') for row in manifest.read_text(encoding='utf8').splitlines()]
    verify(exe, env, ((folder / filename, state) for filename, state in rows), 'PC journal')
