"""Local build and test commands for dev.cmd. The project list lives in build_all.sh."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import contextlib
import io
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / 'tools'


def projects(names):
    source = (TOOLS / 'build_all.sh').read_text(encoding='utf8')
    available = {name: (Path(folder), file) for name, folder, file in
                 re.findall(r'^([a-z0-9]+):([^:\s]+):([^:\s]+)$', source, re.M)}
    unknown = set(names) - available.keys()
    if unknown or not available:
        raise SystemExit('Unknown project. Choose from ' + ', '.join(available))
    return {name: available[name] for name in dict.fromkeys(names or available)}


def generate(folder):
    # One interpreter for all icons and movies. Replace only complete headers.
    import png2c
    import fui_screen
    count = 0
    if folder.name == 'NetheriteMod':
        import netherite_art
        return netherite_art.generate(folder)
    for kind, glob, prefix, generate_one in (
            ('assets', '*.png', 'icon_', png2c.convert),
            ('ui', '*.json', 'screen_', fui_screen.main)):
        for src in sorted((folder / kind).glob(glob)):
            dst = folder / 'include' / (prefix + src.stem + '.h')
            deps = [src, TOOLS / ('png2c.py' if kind == 'assets' else 'fui_screen.py')]
            if kind == 'ui':
                deps.extend([TOOLS / 'fui.py', *src.parent.glob('*.png')])
            if dst.exists() and dst.stat().st_mtime_ns >= max(p.stat().st_mtime_ns for p in deps):
                continue
            dst.parent.mkdir(exist_ok=True)
            with tempfile.TemporaryDirectory(dir=dst.parent) as tmp:
                out = Path(tmp) / dst.name
                with contextlib.redirect_stdout(io.StringIO()):
                    result = generate_one([str(src), str(out)])
                if result:
                    raise SystemExit('Generation failed for ' + str(src))
                out.replace(dst)
            count += 1
    return count


def test_mekanism():
    for folder, output in projects([]).values():      # a fresh copy has no generated headers yet
        if output.endswith('mod.suprx'):
            generate(folder)
    import json
    import fui
    from fui_screen import Screen, embedded_screens, override_name
    node = shutil.which('node')
    if node:
        subprocess.run([node, 'MekanismMod/tests/workshop_route.js'], check=True)
    else:
        print('SKIP  offline HTML tests (install Node.js 18+ to run these)')
    ui = Path('MekanismMod/ui')
    names = set()
    layouts = {}
    gauges = {}
    factory_lanes = 0
    expanded = 0
    for path in ui.glob('*.json'):
        spec = json.loads(path.read_text(encoding='utf8'))
        for name, canonical, movie, packed in embedded_screens(spec, str(ui.resolve())):
            override = override_name(spec['names'], name + 'Vita.fui')
            data = Screen(dict(spec, name=override), str(ui.resolve())).build()
            parsed = fui.load(data)
            if name in names or fui.save(parsed) != data or parsed['name'] != name + 'Vita.swf':
                raise SystemExit('Invalid movie ' + name)
            if name == canonical:
                if movie in layouts or len(movie) != 6 or not movie.startswith('ZmWks'):
                    raise SystemExit('Invalid shared screen name ' + movie)
                layouts[movie] = packed
            # Expanding the one header field must restore the exact per-machine movie.
            restored = fui.load(layouts[movie])
            if restored['name'] != movie + 'Vita.swf':
                raise SystemExit('Incorrect internal movie name for ' + name)
            restored['name'] = parsed['name']
            if fui.save(restored) != data:
                raise SystemExit('Layout alias changed screen for ' + name)
            expanded += len(data)
            rows = spec.get('gauges', {}).get(name, '')
            if rows:
                gauges[name[-1]] = rows
            controls = [entry['name'] for entry in parsed['eventNames']]
            events = {controls[e['name']]: e for e in parsed['events'] if e['name'] >= 0}
            if events['FurnaceFire']['ty'] + 76 > events['inventoryLabel']['ty']:
                raise SystemExit(f'{name} energy meter overlaps inventory')
            if name[-1] in 'ABCDEFGHI':
                if events['FurnaceArrow']['tx'] >= -32:
                    raise SystemExit(f'{name} original furnace arrow obscures a lane')
                factory_lanes += 3 + 2 * ((ord(name[-1]) - ord('A')) % 3)
                for i in range(7):
                    arrow = events.get(f'Lane{i}', {})
                    if (tuple(arrow.get(k) for k in 'abcd') != (0., .625, -.625, 0.) or
                            arrow['tx'] - 10 != events['Inputs']['tx'] + (i + .5) * 24 or
                            arrow['ty'] < events['Inputs']['ty'] + 25 or
                            arrow['ty'] + 20 >= events['Outputs']['ty']):
                        raise SystemExit(f'{name} lane {i} arrow misplaced or missing')
            if spec.get('captions'):
                visible = ('Fuel',) if name[-1] in '3J' else ('Fuel', 'Ingredient') if name[-1] == '8' else (
                    ('Ingredient', 'Result') if name[-1] in 'KNOZ7' else ('Fuel', 'Ingredient', 'Result'))
                for slot in ('Fuel', 'Ingredient', 'Result'):
                    shown = slot in visible
                    if ((events[slot]['tx'] >= 0) != shown or (slot + 'Role' in events) != shown):
                        raise SystemExit(f'{name} has an incorrect {slot} slot or caption')
                    if shown and events[slot+'Role']['ty'] + 16 > events[slot]['ty']:
                        raise SystemExit(f'{name} caption overlaps {slot}')
                if ('PowerRate' in events) != (name[-1] in '3J'):
                    raise SystemExit('Missing or unexpected generator rate on ' + name)
            for i in range(len(rows)):
                if any(controls.count(k + str(i)) != 1 for k in ('Gauge', 'Volume', 'Material')):
                    raise SystemExit('Missing gauge control on ' + name)
            names.add(name)
    if gauges != {'4': 'CRD', '5': 'HOE', '7': 'W', 'K': 'WHO', 'L': 'EH', 'M': 'W', 'T': 'O',
                  'U': 'H', 'V': 'HO', 'W': 'W', 'Y': 'WHE', 'Z': 'W',
                  'P': 'P', 'Q': 'P', 'R': 'P', 'S': 'P'}:
        raise SystemExit('Unexpected resource or meter order on machine screens')
    print(f'PASS  {factory_lanes} factory arrows fit between rows, clear energy and inventory labels', flush=True)
    print(f'PASS  {sum(map(len, gauges.values()))} gauges on {len(gauges)} screens, '
          f'{len(layouts)} layouts, {expanded} -> {sum(map(len, layouts.values()))} embedded bytes', flush=True)
    if names != {'ZmMek' + c for c in '012345678ABCDEFGHIJKLMNOPQRSTUVWXYZ'}:
        raise SystemExit('Missing or unexpected machine screen')
    print(f'PASS  {len(names)} unique FUI screens rebuilt byte for byte', flush=True)
    test_cpp()


def journal_env(atlas):
    env = os.environ.copy()
    if atlas:
        env['WORKSHOP_ATLAS'] = str(atlas)
    else:
        env.pop('WORKSHOP_ATLAS', None)
        print('No local atlas dumps. Rendering fallback material symbols.', flush=True)
    return env


def render_journal(exe, tmp, atlas):
    """Render the actual Vita overlay on the host, with optional console texture dumps."""
    from PIL import Image
    import workshop_frames
    out = ROOT.parent / 'ZeroM-RE' / 'out' / 'workshop-qa' / 'journal'
    env = journal_env(atlas)
    subprocess.run([str(exe), str(tmp)], check=True, env=env)
    images = sorted(tmp.glob('workshop-preview-*.rgba'))
    if not images:
        raise SystemExit('No journal frames were produced')
    out.mkdir(parents=True, exist_ok=True)
    for frame in images:
        size = tuple(map(int, frame.stem.rsplit('-', 1)[-1].split('x')))
        if size not in ((720, 408), (960, 544)) or frame.stat().st_size != 4 * size[0] * size[1]:
            raise SystemExit('Invalid journal frame ' + frame.name)
        Image.frombytes('RGBA', size, frame.read_bytes()).save(out / (frame.stem + '.png'))
    workshop_frames.check_previews(exe, env, tmp / 'frames.tsv', out)
    for name in ('frames.tsv','pages.tsv'):
        shutil.copyfile(tmp / name, out / name)
    print(f'PASS  {len(images)} journal previews in {out}', flush=True)


def test_cpp(mode='normal', sync_guide=False, frame_report=None):
    import registry_fixture
    import workshop_guide
    targets = projects([])
    sanitize = mode == 'sanitize'
    if not sanitize or os.name == 'nt':
        for folder, output in targets.values():
            if output.endswith('mod.suprx'):
                generate(folder)
    if sanitize and os.name == 'nt':
        # Generate headers with Windows Pillow. Ubuntu needs only Python and g++.
        subprocess.run(['wsl', '-d', 'Ubuntu', '--', 'python3', 'tools/dev_build.py',
                        'test', 'sanitize'], check=True)
        return
    compiler = shutil.which('g++')
    if not compiler:
        raise SystemExit('The offline C++ tests need g++ on PATH (MSYS2 UCRT64 on Windows).')
    flags = ['-std=c++11', '-Wall', '-Wno-unused-function', '-pthread']
    flags += (['-O1', '-g', '-no-pie', '-fno-omit-frame-pointer', '-D_GLIBCXX_ASSERTIONS',
               '-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if sanitize else ['-O2'])
    atlas = ROOT.parent / 'ZeroM-RE' / 'refs' / 'atlas'
    if not all((atlas / (k + '_atlas.bmp')).is_file() for k in ('items','blocks')):
        atlas = None
    with tempfile.TemporaryDirectory() as tmp:
        registry_fixture.prepare(Path(tmp), targets)
        sources = ('ZeroM-base/tests/devprofile.cpp', 'ZeroM-base/tests/devscratch.cpp',
                       'ZeroM-base/tests/devshot.cpp', 'ZeroM-base/tests/task_queue.cpp',
                       'ZeroM-base/tests/devrequest.cpp', 'ZeroM-base/tests/workshop_hud.cpp',
                       'ZeroM-base/tests/devtarget.cpp', 'ZeroM-base/tests/devui.cpp',
                       'ZeroM-base/tests/devlook.cpp', 'ZeroM-base/tests/minimap.cpp', 'ZeroM-base/tests/shadow_tiles.cpp', 'ZeroM-base/tests/land_sort.cpp', 'ZeroM-base/tests/view_planes.cpp', 'ZeroM-base/tests/anvil_limit.cpp', 'ZeroM-base/tests/sight.cpp', 'ZeroM-base/tests/number_text.cpp', 'ZeroM-base/tests/slot_name.cpp', 'ZeroM-base/tests/unseen_mobs.cpp', 'ZeroM-base/tests/terrain.cpp', 'ZeroM-base/tests/atlas_tiles.cpp',
                       'ZeroM-base/tests/registries.cpp', 'ZeroM-base/tests/mod_discovery.cpp',
                       'ZeroM-base/tests/workshop_services.cpp', 'ZeroM-base/tests/pack_index.cpp',
                       'ZeroM-base/tests/native_slots.cpp', 'ZeroM-base/tests/native_store.cpp',
                       'ZeroM-base/tests/workshop_atlas.cpp', 'ZeroM-base/tests/shared_crops.cpp',
                       'PipezMod/tests/workshop_recipes.cpp', 'PipezMod/tests/storage.cpp', 'PipezMod/tests/waystones.cpp', 'PipezMod/tests/backpack.cpp', 'PipezMod/tests/wand.cpp',
                       'ExtrasMod/tests/sorting.cpp', 'ExtrasMod/tests/magnet.cpp', 'ExtrasMod/tests/food_info.cpp', 'ExtrasMod/tests/item_text.cpp',
                       'ExtrasMod/tests/movement.cpp', 'ExtrasMod/tests/nap.cpp', 'ExtrasMod/tests/harvest.cpp', 'KitchenMod/tests/crops.cpp', 'KitchenMod/tests/dishes.cpp', 'KitchenMod/tests/metals.cpp', 'KitchenMod/tests/orchard.cpp', 'BeyondMod/tests/places.cpp', 'BeyondMod/tests/ray.cpp', 'BeyondMod/tests/torch.cpp', 'MekanismMod/tests/solar.cpp', 'MekanismMod/tests/oven.cpp', 'MekanismMod/tests/reactor.cpp', 'MekanismMod/tests/foundry.cpp', 'MekanismMod/tests/sounds.cpp', 'ExtrasMod/tests/comfort.cpp', 'ExtrasMod/tests/hands.cpp', 'ExtrasMod/tests/volumes.cpp', 'ExtrasMod/tests/tree.cpp', 'ExtrasMod/tests/keep_inventory.cpp',
                       'MekanismMod/tests/quick_craft.cpp', 'MekanismMod/tests/game_recipes.cpp', 'MekanismMod/tests/pictures.cpp', 'MekanismMod/tests/autocraft.cpp', 'MekanismMod/tests/autocraft_game.cpp', 'MekanismMod/tests/quick_adapter.cpp',
                       'MekanismMod/tests/machines.cpp', 'MekanismMod/tests/workshop.cpp')
        if mode == 'journal':
            sources = [s for s in sources if Path(s).stem in ('workshop_atlas','workshop')]
        if frame_report:
            sources = [s for s in sources if Path(s).stem == 'workshop']

        def compile_test(source):
            exe = Path(tmp) / (Path(source).stem + '.exe')
            extra = {'shared_crops': ['-Icommon/include'], 'registries': ['-Wno-comment'], 'backpack': ['-Wno-invalid-offsetof']}.get(exe.stem, [])
            # Compilers started together can pick the same scratch names on Windows.
            own = Path(tmp) / ('cc_' + exe.stem)
            own.mkdir()
            subprocess.run([compiler, *flags, *extra, '-I.', '-I', tmp, source, '-o', str(exe)], check=True,
                           env={**os.environ, 'TMP': str(own), 'TEMP': str(own), 'TMPDIR': str(own)})
            return exe
        # Compile side by side, then run in the listed order as before.
        with ThreadPoolExecutor(max(1, min(6, (os.cpu_count() or 2) - 1))) as pool:
            programs = list(pool.map(compile_test, sources))
        for exe in programs:
            if frame_report:
                import workshop_frames
                frames = workshop_frames.records(frame_report, VITA.parents[1] / 'shots')
                workshop_frames.verify(exe, journal_env(atlas), frames, 'Vita journal')
                return
            if exe.stem == 'workshop':
                workshop_guide.check_index(exe, sync_guide)
                subprocess.run([sys.executable, 'MekanismMod/tests/workshop_walk.py', str(exe)], check=True)
            if exe.stem == 'devshot':
                if sanitize:
                    # The normal run uses Pillow to decode and compare every
                    # pixel. Here check the encoder's bounds without Pillow.
                    src, dst = exe.with_suffix('.rgba'), exe.with_suffix('.qoi')
                    src.write_bytes(bytes(range(256)) * (960 * 544 * 4 // 256))
                    for w, h in ((7,13), (720,408), (960,544)):
                        for half in ('0','1'):
                            subprocess.run([str(exe), str(w), str(h), half, str(src), str(dst)], check=True)
                    print('PASS  six instrumented full and half frame encodes', flush=True)
                else:
                    subprocess.run([sys.executable, 'ZeroM-base/tests/devshot.py', str(exe)], check=True)
            elif exe.stem == 'workshop_atlas' and mode == 'journal' and atlas:
                subprocess.run([str(exe), str(atlas / 'items_atlas.bmp'), str(atlas / 'blocks_atlas.bmp')], check=True)
            elif exe.stem == 'workshop' and mode == 'journal':
                render_journal(exe, Path(tmp), atlas)
            else:
                subprocess.run([str(exe)], check=True)


# Checked on the EU 1.84 build with dev run "blockids". ID 262 conflicts
# with the wireless item. Never recycle assignments when mods are disabled.
PINNED = dict(DEBRIS=253, PIPEZ=254, ORES=280, MACHINES=281, INDUSTRY=282, WORKSHOP=283,
              CROPS_A=284, CROPS_B=285, CROPS_C=286, CROPS_D=287, KITCHEN=288, TREES=289, FORGE=290, BEYOND=294, BEYOND_TALL=260)
POOL = (*range(284,291),294,260,261)
HEADER = ROOT / 'common/include/zerom_blocks.h'


def block_ids(args, path=HEADER):
    used = {}
    for line in path.read_text().splitlines():
        if not line.startswith('#define'):
            continue
        match = re.fullmatch(r'#define ZM_BLOCK_([A-Z][A-Z0-9_]*) ([1-9][0-9]*)', line)
        if not match:
            raise SystemExit(f'Invalid block reservation {line}')
        name, number = match.groups()
        number = int(number)
        if name in used or number in used.values() or (number not in POOL and PINNED.get(name) != number):
            raise SystemExit(f'Unsafe or duplicate block reservation {line}')
        used[name] = number
    if not PINNED.items() <= used.items():
        raise SystemExit('Existing block assignments changed')
    free = [n for n in POOL if n not in used.values()]
    if args is None:
        return used
    if len(args) == 2 and args[0] == 'reserve' and re.fullmatch('[A-Za-z][A-Za-z0-9_]*',args[1]):
        name = args[1].upper()
        if name not in used:
            if not free:
                raise SystemExit('No unassigned block families remain')
            used[name] = free.pop(0)
            with path.open('a') as f:
                f.write(f'#define ZM_BLOCK_{name} {used[name]}\n')
    elif args:
        raise SystemExit('Usage: dev ids [reserve FAMILY]')
    for name, number in used.items():
        item = number if number < 256 else number + 768
        print(f'ZM_BLOCK_{name:<18} block {number}  item {item}')
    print(f'{len(free)} free families (up to {16*len(free)} variants)')


def test_ids():
    with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()):
        path = Path(tmp) / HEADER.name
        shutil.copyfile(HEADER,path)
        original = block_ids(None,path)
        free = [n for n in POOL if n not in original.values()]
        for number in free:
            request = ['reserve',f'test_{number}']
            block_ids(request,path)
            block_ids(request,path)
            assert block_ids(None,path)[request[1].upper()] == number
        for invalid in ('', '#define ZM_BLOCK_CONFLICT 283', '#define ZM_BLOCK_WIRELESS 262'):
            with path.open('a') as f:
                print(invalid,file=f)
            try:
                block_ids(['reserve','overflow'] if not invalid else None,path)
            except SystemExit:
                pass
            else:
                raise AssertionError('invalid reservation accepted')
            if invalid:
                shutil.copyfile(HEADER,path)
    print("PASS  stable block reservations, pool exhaustion and colliding IDs")


# Package the loader and the same eight ModKit-built plugins that run on the device.
WORKSHOP = ('zerom', 'mekanism', 'pipez', 'extras', 'kitchen', 'beyond', 'gamemode', 'netherite')
WORKSHOP_OUT = ROOT.parent / 'ZeroM-RE' / 'out' / 'zerom'
WORKSHOP_ARCHIVE = ROOT / 'Workshop-93-Tester.zip'


READER = 'zeromkit.suprx'


def modkit():
    """The ModKit release and a source checkout use the same layout."""
    kit = Path(os.environ.get('ZEROM_MODKIT') or ROOT.parent.parent / 'ZeroM-ModKit').resolve()
    if not (kit / 'modkit.py').is_file() or not (kit / 'runtime/mod.cpp').is_file():
        raise SystemExit('Extract ZeroM-ModKit 1.6 beside ZeroM-Workshop or set ZEROM_MODKIT to its folder.')
    for key in ('zerom_workshop_keys.h', 'zerom_packs.h', 'zerom_content.h', 'zerom_native.h', 'zerom_crops.h',
                'workshop_ids.h', 'workshop_recipes.h', 'pipez_api.h'):
        ours = ROOT / 'common/include' / key
        theirs = kit / 'sdk/common/include' / key
        if not theirs.is_file() or ours.read_bytes() != theirs.read_bytes():
            raise SystemExit('Workshop and ModKit need matching headers. Check ' + key)
    return kit


def build_player():
    kit = modkit()
    targets = projects(WORKSHOP)
    for folder, _ in targets.values():
        generate(folder)
    subprocess.run(['wsl', '-d', 'Ubuntu', '--', 'bash', 'tools/build_all.sh', 'zerom'], check=True)
    run = [sys.executable, '-B', str(kit / 'modkit.py')]
    subprocess.run(run + ['build', 'runtime'], cwd=kit, check=True)
    subprocess.run(run + ['workshop', str(ROOT)], cwd=kit, check=True)
    for name, (_, plugin) in targets.items():
        if name != 'zerom':
            shutil.copyfile(kit / 'out/reference' / plugin, WORKSHOP_OUT / plugin)
    shutil.copyfile(kit / 'out' / READER, WORKSHOP_OUT / READER)
    record_release()


def release_inputs():
    """Fingerprint build inputs and products, excluding tests and guide edits."""
    from hashlib import sha256
    result = {}
    kit = modkit()
    for part in ('sdk', 'runtime', 'shared', 'tools'):
        for src in (kit / part).rglob('*'):
            if src.is_file() and src.suffix in ('.h', '.c', '.cpp', '.hpp', '.json', '.py', '.inc'):
                result['kit/' + src.relative_to(kit).as_posix()] = sha256(src.read_bytes()).hexdigest()
    for part in ('modkit.py', 'editor/catalog.json', 'editor/workshop.json'):
        result['kit/' + part] = sha256((kit / part).read_bytes()).hexdigest()
    result[READER] = sha256((WORKSHOP_OUT / READER).read_bytes()).hexdigest()
    targets = projects(WORKSHOP)
    import netherite_art
    netherite_art.generate(targets['netherite'][0], check=True)
    result['tools/netherite_art.py'] = sha256((TOOLS / 'netherite_art.py').read_bytes()).hexdigest()
    for folder in [Path('common'), Path('GameMod')] + [t[0] for t in targets.values()]:
        for path in folder.rglob('*'):
            if folder.name == 'NetheriteMod' and path.suffix == '.png':
                continue  # No local images enter the public build.
            if path.is_file() and 'tests' not in path.parts and path.suffix in (
                    '.cpp', '.c', '.h', '.hpp', '.inc', '.S', '.png', '.yml', '.json', '.txt'):
                result[path.as_posix()] = sha256(path.read_bytes()).hexdigest()
    for _, filename in targets.values():
        result[filename] = sha256((WORKSHOP_OUT / filename).read_bytes()).hexdigest()
    return result


def record_release():
    import json
    target = WORKSHOP_OUT / 'Workshop-build.json'
    with tempfile.TemporaryDirectory(dir=WORKSHOP_OUT) as tmp:
        stamp = Path(tmp) / target.name
        stamp.write_text(json.dumps(release_inputs(), sort_keys=True, indent=2),encoding='utf8')
        stamp.replace(target)


def release_payload():
    import json
    from hashlib import sha256
    stamp = WORKSHOP_OUT / 'Workshop-build.json'
    rebuild = 'Run Build-Tester.cmd from the repository root first.'
    if not stamp.is_file():
        raise SystemExit(rebuild)
    expected = json.loads(stamp.read_text(encoding='utf8'))
    current = release_inputs()
    if expected != current:
        changed = sorted(k for k in expected.keys() | current.keys() if expected.get(k) != current.get(k))
        raise SystemExit('Workshop build changed (' + ', '.join(changed[:5]) + '). ' + rebuild)
    payload = {}
    archive_files = projects(WORKSHOP)
    archive_files['reader'] = (None, READER)
    for name, (_, filename) in archive_files.items():
        data = (WORKSHOP_OUT / filename).read_bytes()
        if sha256(data).hexdigest() != expected[filename] or data[:4] != b'SCE\0':
            raise SystemExit(f'Invalid or changed plugin {filename}. ' + rebuild)
        from tester_check import check
        check(data, filename)
        prefix = 'ur0/tai/' if name == 'zerom' else 'ux0/zerom/'
        payload[prefix + filename] = data
    for name in ['WORKSHOP.md', 'WORKSHOP_ROUTE.html', 'MIXED-PACKS.md', 'QUICK-START.txt']:
        payload[name] = (ROOT / 'docs' / name).read_bytes()
    payload['LICENSE-Mekanism.txt'] = (ROOT / 'MekanismMod' / 'sounds' / 'LICENSE.txt').read_bytes()  # for its machine sounds
    payload['LICENSE-libdl.txt'] = (ROOT / 'vita-rss-libdl' / 'LICENSE.md').read_bytes()
    payload['README.txt'] = (ROOT / 'docs' / 'WORKSHOP_README.txt').read_bytes()
    payload['SHA256SUMS.txt'] = ''.join(
        f'{sha256(data).hexdigest()}  {name}\n' for name, data in sorted(payload.items())).encode('ascii')
    return payload


def check_archive(path, payload):
    from zipfile import ZipFile
    with ZipFile(path) as archive:
        if sorted(archive.namelist()) != sorted(payload):
            raise ValueError('Wrong Workshop archive contents')
        for name, expected in payload.items():
            if archive.read(name) != expected:
                raise ValueError('Archive mismatch for ' + name)


def package_workshop(args):
    from hashlib import sha256
    from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED, BadZipFile
    if args not in (['workshop'], ['workshop', '--check']):
        raise SystemExit('Usage: dev package workshop [--check]')
    try:
        payload = release_payload()
        if '--check' not in args:
            # Reproducible member metadata. Keep the existing release intact
            # until the complete replacement passes a byte-for-byte check.
            with tempfile.TemporaryDirectory(dir=WORKSHOP_ARCHIVE.parent) as tmp:
                path = Path(tmp) / WORKSHOP_ARCHIVE.name
                with ZipFile(path, 'w') as archive:
                    for name, content in sorted(payload.items()):
                        info = ZipInfo(name, date_time=(2026, 12, 20, 0, 0, 0))
                        info.create_system = 3
                        info.external_attr = 0o100644 << 16
                        archive.writestr(info, content, ZIP_DEFLATED, 9)
                check_archive(path, payload)
                path.replace(WORKSHOP_ARCHIVE)
        check_archive(WORKSHOP_ARCHIVE, payload)
    except (OSError, BadZipFile, ValueError) as exc:
        raise SystemExit(f'Workshop package failed: {exc}') from exc
    print(f'PASS  {len(payload)} archive members verified against the Workshop build and guides')
    print(f'{sha256(WORKSHOP_ARCHIVE.read_bytes()).hexdigest()}  {WORKSHOP_ARCHIVE.name}')



def main():
    os.chdir(ROOT)
    block_ids(None)
    args = sys.argv[1:]
    if args == ['test','journal']:
        test_cpp('journal')
    elif args == ['test','mekanism']:
        test_ids()
        test_mekanism()
    elif args == ['build']:
        build_player()
    elif args and args[0] == 'package':
        package_workshop(args[1:])
    else:
        raise SystemExit('Use Build-Tester.cmd from the repository root.')

if __name__ == '__main__':
    main()
