"""Compare live Vita journal navigation against the compiled host catalogue."""
import argparse
from collections import Counter, deque
import contextlib
import datetime
import json
from pathlib import Path
import re
import workshop_frames


class Catalogue:
    def __init__(self, rows):
        self.route = []
        self.chapters = {}
        self.projects = {}
        self.tips = {}
        self.groups = {}
        self.processes = {}
        self.supplies = {}
        self.index = {}
        self.examples = {}
        self.finder = {}
        materials = set()
        for row in rows:
            parts = row.strip().split('\t')
            if parts[0] == 'F' and len(parts) >= 2 and all(parts):
                _, item, *uses = parts
                if item in self.finder or len(set(uses)) != len(uses) or item in uses:
                    raise SystemExit('Duplicate name or use. Run dev test journal.')
                self.finder[item] = uses
                continue
            if parts[0] == 'E' and len(parts) == 3 and all(parts):
                _, title, product = parts
                if title in self.examples:
                    raise SystemExit('Duplicate guide example. Run dev test journal.')
                self.examples[title] = product
                continue
            if parts[0] == 'B' and len(parts) == 3 and all(parts):
                _, material, machine = parts
                if material in self.index:
                    raise SystemExit('Duplicate processing entry. Run dev test journal.')
                self.index[material] = machine
                continue
            if parts[0] == 'M' and len(parts) == 5 and all(parts):
                _, parent, index, material, machine = parts
                rows_by_parent = self.processes.setdefault(parent, {})
                if (index not in ('0', '1', '2', '3', '4') or int(index) in rows_by_parent
                        or material in materials):
                    raise SystemExit('Invalid processing guide. Run dev test journal.')
                materials.add(material)
                rows_by_parent[int(index)] = (material, machine)
                continue
            if parts[0] == 'S' and len(parts) == 4 and all(parts):
                _, product, part, station = parts
                supplies = self.supplies.setdefault(product, {})
                if part in supplies or product == part or len(supplies) >= 3:
                    raise SystemExit('Invalid process input. Run dev test journal.')
                supplies[part] = None if station == '-' else station
                continue
            if len(parts) != 3 or parts[0] not in ('Q', 'P', 'R', 'T', 'U') or not all(parts):
                raise SystemExit('Invalid host catalogue. Run dev test journal.')
            kind, section, name = parts
            if kind in 'TU':
                # Food, Tools and Tips sit behind the last chapter and are not part of the route.
                self.chapters.setdefault(section, []).append(name)
                (self.projects if kind == 'U' else self.tips).setdefault(section, []).append(name)
            elif kind == 'R':
                self.groups.setdefault(section, []).append(name)
            else:
                self.chapters.setdefault(section, []).append(name)
                if kind == 'Q':
                    self.route.append(name)
                else:
                    self.projects.setdefault(section, []).append(name)
        for groups in (self.groups, self.chapters):
            titles = [title for section in groups.values() for title in section]
            if not titles or len(set(titles)) != len(titles):
                raise SystemExit('Missing or ambiguous titles. Run dev test journal.')
        if any(not set(names).intersection(self.route + [t for names in self.tips.values() for t in names]) for names in self.chapters.values()):
            raise SystemExit('A chapter has no main goal. Run dev test journal.')
        recipes = {title for names in self.groups.values() for title in names}
        for parent, links in self.processes.items():
            if parent not in recipes or any(machine not in recipes for _, machine in links.values()):
                raise SystemExit('Processing guide links to an unknown recipe. Run dev test journal.')
        self.machines = {item: station for links in self.processes.values() for item, station in links.values()}
        if self.index:
            if (recipes.intersection(self.index) or set(self.index.values()) - recipes or
                    not self.machines.items() <= self.index.items() or 'Processing' in self.groups or
                    set(self.supplies) != set(self.index)):
                raise SystemExit('Processing index does not match the recipes. Run dev test journal.')
            self.machines = self.index
            self.groups['Processing'] = list(self.index)
            materials = set(self.index)
        guides = {title for names in self.chapters.values() for title in names}
        if self.examples.keys() - guides or set(self.examples.values()) - self.index.keys():
            raise SystemExit('Unknown guide or example product. Run dev test journal.')
        if self.finder:
            outputs = recipes | self.index.keys()
            if outputs - self.finder.keys() or any(set(x) - outputs for x in self.finder.values()):
                raise SystemExit('Missing finder results. Run dev test journal.')
        for product, supplies in self.supplies.items():
            if product not in materials or any(source and (source not in recipes or item in materials)
                                              for item, source in supplies.items()):
                raise SystemExit('Invalid input source. Run dev test journal.')


def cycle(items, item, skip=0):
    names = list(items)
    i = (names.index(item) + skip) % len(names)
    return names[i:] + names[:i]


def section_of(sections, title):
    for section, names in sections.items():
        if title in names:
            return section
    raise SystemExit(f'Unexpected title {title!r}. Check installed files against the local build.')


def read_page(out, state, view, expected):
    """Fail closed on a stale player, native menu, unrecognized view or wrong card."""
    tick = re.search(r'^tick: ([\d.]+) s ago$', state, re.M)
    hp = re.search(r'^player: pos .+ dim 0 hp ([\d.]+) slot ', state, re.M)
    if (re.findall(r'UIScene_\w+', state) != ['UIScene_HUD'] or 'Dialog' in state
            or not tick or not hp or float(tick[1]) > 1 or float(hp[1]) <= 0):
        raise SystemExit('Expected a live Overworld HUD.\n' + state)
    reports = list(re.finditer(r'^journal [0-9A-Fa-f]{16} (\w+) \[([^\]\n]+)\] *(.*)$', out, re.M))
    if len(reports) != 1:
        raise SystemExit(f'Missing or ambiguous journal report {out!r}.')
    m = reports[0]
    if m[1] != view or (expected and m[2] not in expected):
        raise SystemExit(f'Expected {view} {expected or ""}, got {out!r}. No more input sent.')
    if view == 'recipe':
        valid = ((expected[m[2]],) if isinstance(expected, dict) else
                 ('Ready', 'Bag + storage', 'Items missing', 'Still missing', 'Bag full', 'Tags protected'))
        if m[3] not in valid:
            raise SystemExit(f'Expected {valid}, got {out!r}.')
    if view == 'list' and not re.fullmatch(r'\d+ ready(?: \+ storage)?|Processing', m[3]):
        raise SystemExit(f'Unexpected recipe list result {out!r}.')
    if view == 'find' and m[3] != 'A-Z':
        raise SystemExit(f'Expected name index, got {out!r}.')
    if view == 'uses' and m[3] != expected[m[2]]:
        raise SystemExit(f'Expected uses of {expected[m[2]]}, got {out!r}.')
    if view == 'process' and m[3] != expected[m[2]]:
        raise SystemExit(f'Processing guide expected {expected}, got {out!r}.')
    return m[2]


def resumed_page(data, out, state):
    """Recognize only a direct, live Quick Craft bookmark before opening the list."""
    report = re.search(r'^journal [0-9A-Fa-f]{16} (recipe|process|find|uses) \[([^\]\n]+)\] *(.*)$', out, re.M)
    if not report:
        return False
    if not workshop_frames.display_state(out).endswith(' 1'):
        raise SystemExit('Not a direct Quick Craft bookmark. Stop and close all overlays.')
    view, title, focus = report.groups()
    if view == 'recipe':
        allowed = [x for group, items in data.groups.items() if group != 'Processing' for x in items]
    elif view == 'process':
        allowed = {x: focus for x in data.index if focus == data.index[x] or focus in data.supplies[x]}
    elif view == 'uses':
        allowed = {x: focus for x in data.finder.get(focus, ())}
    else:
        allowed = list(data.finder)
    if title not in allowed:
        raise SystemExit('Unknown bookmarked card or ingredient. Check the installed catalogue.')
    read_page(out, state, view, allowed)
    return True


def check_supplies(data, step, product, confirm, back):
    for part, source in data.supplies.get(product, {}).items():
        step('down', 'process', {product: part})
        if part in data.machines:
            station = data.machines[part]
            step(confirm, 'process', {part: station})
            step(confirm, 'recipe', [station])
            step(back, 'process', {part: station})
            step(back, 'process', {product: part})
        elif source:
            step(confirm, 'recipe', [source])
            step(back, 'process', {product: part})
        else:
            step(confirm, 'process', {product: part})


def finder_steps(items, current, target):
    """Shortest D-pad/shoulder path, including wraps and the two partial pages."""
    def initial(name):
        s = name.removeprefix('mB ')
        return s[0] if 'A' <= s[0] <= 'Z' else '#'

    names = list(items)
    letters = {}
    for i, name in enumerate(names):
        letters.setdefault(initial(name), i)
    order = list(letters)
    start, end = names.index(current), names.index(target)
    count = len(names)
    todo, parent = deque([start]), {start: None}
    while end not in parent:
        i = todo.popleft()
        k = order.index(initial(names[i]))
        for key, to in (('down', (i + 1) % count), ('up', (i - 1) % count),
                        ('right', letters[order[(k + 1) % len(order)]]),
                        ('left', letters[order[k - 1]]),
                        ('r', min(i + 7, count - 1) if i < count - 1 else 0),
                        ('l', max(0, i - 7) if i else count - 1)):
            if to not in parent:
                parent[to] = (i, key)
                todo.append(to)
    path = []
    while end != start:
        prev, key = parent[end]
        path.append((key, names[end]))
        end = prev
    return reversed(path)


def find_target(data, name, via):
    """Resolve exact names before opening the console connection."""
    aliases = {key.removeprefix('mB ').casefold(): key for key in data.finder}

    def resolve(query):
        key = query.strip().casefold().removeprefix('mb ')
        if key not in aliases:
            raise SystemExit(f'Unknown item {query!r}. Check the name or run dev test journal.')
        return aliases[key]

    goal = resolve(name)
    part = resolve(via) if via is not None else None
    if not any(goal in group for group in data.groups.values()):
        raise SystemExit(f'{goal} is a gathered material. Choose a product and use --via "{goal}".')
    if part and goal not in data.finder[part]:
        raise SystemExit(f'{goal} has no use listed for {part}.')
    return goal, part


def find_trip(data, step, targets, circle=False):
    """Visit one or more products in a single trip through Find."""
    confirm, back = ('circle', 'cross') if circle else ('cross', 'circle')
    step(None, 'closed')
    start = step('select+triangle', 'list')
    step('start', 'find', [start])
    current = start
    for goal, part in targets:
        visit_product(data, step, current, goal, part, confirm, back)
        current = part or goal
    step(back, 'list', [start])
    step(back, 'closed')


def visit_product(data, step, current, goal, part, confirm, back):
    for key, title in finder_steps(data.finder, current, part or goal):
        step(key, 'find', [title])
    if part:
        uses = data.finder[part]
        step('square', 'uses', {uses[0]: part})
        for key, title in finder_steps(uses, uses[0], goal):
            step(key, 'uses', {title: part})
    if goal in data.index:
        focus = part if part in data.supplies[goal] else data.index[goal]
        step(confirm, 'process', {goal: focus})
    else:
        step(confirm, 'recipe', [goal])
    if part:
        step(back, 'uses', {goal: part})
    step(back, 'find', [part or goal])
    print(f'PASS  Found {goal}' + (f' via {part}' if part else ''), flush=True)


def check_finder(data, step, current, confirm, back):
    """Walk names in the saved order, then exercise both directions of a use."""
    if ('Crusher' not in data.finder.get('Basic Control Circuit', ()) or
            'Basic Control Circuit' not in data.finder.get('Redstone', ()) or
            'Basic Control Circuit' not in data.index):
        raise SystemExit('Missing Crusher or circuit links. Run dev test journal.')
    start = step('start', 'find', [current])
    names = cycle(data.finder, start)
    for i, name in enumerate(names):
        if i:
            step('down', 'find', [name])
        if name == 'Basic Control Circuit':
            uses = data.finder[name]
            step('square', 'uses', {uses[0]: name})
            for part in uses[1:uses.index('Crusher')+1]:
                step('down', 'uses', {part: name})
            step(confirm, 'recipe', ['Crusher'], variant='from-uses')
            step(confirm, 'process', {name: data.index[name]}, variant='from-uses')
            step(back, 'recipe', ['Crusher'])
            # Start on a card means Uses for this exact part. Both Back
            # presses must restore the selected circuit in the Crusher.
            step('start', 'uses', {uses[0]: name})
            step(back, 'recipe', ['Crusher'])
            step(back, 'uses', {'Crusher': name})
            step(back, 'find', [name])
        elif name == 'Redstone':
            uses = data.finder[name]
            step(confirm, 'uses', {uses[0]: name})
            for key, item in finder_steps(uses, uses[0], 'Basic Control Circuit'):
                step(key, 'uses', {item: name})
            step(confirm, 'process', {'Basic Control Circuit': name}, variant='from-uses')
            step('start', 'uses', {uses[0]: name})
            step(back, 'process', {'Basic Control Circuit': name}, variant='from-uses')
            step(back, 'uses', {'Basic Control Circuit': name})
            step('up', 'uses', {uses[uses.index('Basic Control Circuit') - 1]: name})
            step(back, 'find', [name])
        elif name == 'Crusher':
            ordered = list(data.finder)
            if ordered.index(name) + 7 < len(ordered):
                step('r', 'find', [ordered[ordered.index(name)+7]])
                step('l', 'find', [name])
    step('down', 'find', [start])
    step(back, 'list', [start])
    print(f'PASS  {len(names)} names, {len(data.finder["Redstone"])} Redstone uses, '
          'page jumps, machine input and highlighted Crusher circuit', flush=True)


def walk(data, step, circle=False):
    """Use Square only for verified navigation shortcuts. Never craft."""
    confirm, back = ('circle', 'cross') if circle else ('cross', 'circle')
    examples = set()

    def visit(button, allowed):
        title = step(button, 'guide', allowed)
        if title in data.examples and title not in examples:
            product = data.examples[title]
            machine = {product: data.index[product]}
            step('square', 'process', machine, variant=('slots', title))
            step('r', 'process', machine, variant=('tip', title))
            step(back, 'guide', [title])
            examples.add(title)
        return title

    step(None, 'closed')
    step('select+r', 'map')
    first = step('up', 'map', data.route)
    current = visit(confirm, [first])
    for title in cycle(data.route, first)[1:]:
        current = visit('right', [title])
    print(f'PASS  {len(data.route)} main goals in order', flush=True)

    for chapter in cycle(data.chapters, section_of(data.chapters, current), 1):
        current = visit('r', data.chapters[chapter])
        if chapter in data.tips:
            for title in cycle(data.tips[chapter], current)[1:]:
                current = visit('right', [title])
        projects = data.projects.get(chapter)
        if projects:
            if current not in projects:
                current = visit('down', projects)
            for title in cycle(projects, current)[1:]:
                visit('right', [title])
            print(f'PASS  {chapter} guide, {len(projects)} ' + ('more pages' if chapter in data.tips else 'projects'), flush=True)

    if examples != data.examples.keys():
        raise SystemExit('Missed example guides: ' + str(data.examples.keys() - examples))
    if examples:
        print(f'PASS  {len(examples)} quest diagrams, tips and returns', flush=True)

    current = step('select+triangle', 'list')
    if data.finder:
        check_finder(data, step, current, confirm, back)
    group = section_of(data.groups, current)
    # R always selects the first recipe in the next group, even from the
    # middle of a remembered list. Open each group through its list.
    checked = 0
    for key in cycle(data.groups, group, 1):
        names = data.groups[key]
        step('r', 'list', names[:1])
        if key == 'Processing':
            if len(names) > 7:
                step('square', 'list', [names[7]])
                step('r', 'list', next(iter(data.groups.values()))[:1])
                step('l', 'list', names[:1])
            for i, title in enumerate(names):
                if i:
                    step('down', 'list', [title])
                machine = data.index[title]
                step(confirm, 'process', {title: machine}, variant='index')
                step('r', 'process', {title: machine}, variant='tip')
                step('l', 'process', {title: machine}, variant='index')
                step(confirm, 'recipe', [machine])
                step(back, 'process', {title: machine}, variant='index')
                check_supplies(data, step, title, confirm, back)
                step(back, 'list', [title])
            step('triangle', 'recipe', [data.index[names[-1]]])
            step(back, 'list', names[-1:])
            print(f'PASS  {len(names)} processing pages and machine shortcuts', flush=True)
            continue
        for i, title in enumerate(names):
            step('right' if i else confirm, 'recipe', [title])
            row = 0
            for target, (product, machine) in sorted(data.processes.get(title, {}).items()):
                while row < target:
                    step('down', 'recipe', [title])
                    row += 1
                step(confirm, 'process', {product: machine}, variant='ingredient')
                step(confirm, 'recipe', [machine])
                step(back, 'process', {product: machine}, variant='ingredient')
                if not data.index:
                    check_supplies(data, step, product, confirm, back)
                step(back, 'recipe', [title])
                checked += 1
        step(back, 'list', names[-1:])
        if '16k Storage Disk' in names:
            # All four tiers share the guide. Returning must preserve the
            # one the player selected, even though 1k is its default.
            disk = names.index('16k Storage Disk')
            for j in range(len(names)-2, disk-1, -1):
                step('up', 'list', [names[j]])
            step('triangle', 'guide', ['Make a Storage Disk'])
            step(back, 'list', [names[disk]])
            step('triangle', 'guide', ['Make a Storage Disk'])
            step('triangle', 'recipe', [names[disk]])
            step(back, 'list', [names[disk]])
            print('PASS  16k disk kept its tier through the shared guide', flush=True)
        print(f'PASS  {key} list and {len(names)} recipes', flush=True)
    if group == 'Processing':
        step('r', 'list', next(iter(data.groups.values()))[:1])
    step(back, 'closed')
    if checked:
        print(f'PASS  {checked} material guides, machine links and returns', flush=True)
        print(f'PASS  {sum(map(len, data.supplies.values()))} process inputs and their sources', flush=True)


def read_inventory(out, state):
    """Compare occupied server slots with the independently sampled client hotbar."""
    bags = re.findall(r'^bag:(.*)$', out, re.M)
    bars = re.findall(r'^hotbar:(.*)$', state, re.M)
    if len(bags) != 1 or len(bars) != 1:
        raise SystemExit('Need one complete inventory and one hotbar for each step.')
    slots = set()
    totals, protected = Counter(), {}
    hotbar = ['0'] * 9
    for entry in bags[0].split():
        m = re.fullmatch(r'(\d+)=(\d+)x(\d+):(-?\d+)(\*?)', entry)
        if not m:
            raise SystemExit(f'Invalid bag slot {entry!r}.')
        slot, item, count, aux = map(int, m.groups()[:4])
        if slot in slots or slot >= 40 or item < 1 or not 1 <= count <= 64:
            raise SystemExit(f'Unexpected slot or stack {entry!r}.')
        slots.add(slot)
        if slot >= 36 or m[5]:
            protected[slot] = entry
        else:
            totals[item,aux] += count
        if slot < 9:
            hotbar[slot] = f'{item}x{count}' + (f':{aux}' if aux else '')
    if hotbar != bars[0].split():
        raise SystemExit(f'Hotbar mismatch. Server {" ".join(hotbar)}\nClient{bars[0]}')
    return totals, protected


def group_moves(groups, current, target):
    """Take the shorter way round the group list and land on its first row."""
    section = section_of(groups, current)
    if section == target:
        if groups[target][0] != current:
            yield 'l', cycle(groups, target, -1)[0]
            yield 'r', target
        return
    names = list(groups)
    start = names.index(section)
    distance = (names.index(target)-start) % len(names)
    if distance*2 > len(names):
        distance -= len(names)
    direction = 1 if distance > 0 else -1
    for offset in range(1, abs(distance)+1):
        yield 'r' if direction == 1 else 'l', names[(start+direction*offset) % len(names)]


def storage_trip(data, send, circle=False):
    """Spend four known batches in a prepared disposable world, with no input retries."""
    confirm, back = ('circle', 'cross') if circle else ('cross', 'circle')
    controller, cable, grid, table = 'Storage Controller', 'Storage Cable', 'Storage Grid', 'Crafting Table'
    if (data.groups.get('Storage', [])[:3] != [controller,cable,grid]
            or table not in data.groups.get('Basics', [])):
        raise SystemExit('Unexpected crafting catalogue. Check the build and run dev test journal.')
    out, state = send(None, 'closed', None)
    read_page(out, state, 'closed', None)
    bag, protected = read_inventory(out, state)
    wood = {key: n for key, n in bag.items() if key[0] == 5 and 0 <= key[1] < 6}
    iron, dust, gold, glass, bench = (265,0), (331,0), (266,0), (20,0), (58,0)
    if (bag[iron] < 7 or bag[dust] < 7 or bag[gold] < 1 or bag[glass] < 5
            or sum(wood.values()) != 4 or len(wood) < 2 or bag[bench]):
        raise SystemExit('Start away from storage with 7 iron, 7 redstone, 1 gold ingot, 5 glass, '
                         'exactly 4 mixed planks and no table in your bag. Use plain materials.')
    marks = int(re.search(r'^journal ([0-9A-Fa-f]{16}) ', out, re.M)[1], 16)

    def step(button, view, expected=None, change=None, credit=0):
        nonlocal marks
        out, state = send(button, view, expected)
        name = read_page(out, state, view, expected)
        current, fixed = read_inventory(out, state)
        if change:
            bag.update(change)
        if +bag != current or -bag or fixed != protected:
            raise SystemExit(f'Inventory changed unexpectedly at {name}. Missing {bag-current}, '
                             f'extra {current-bag}. Check protected slots in the report.')
        after = int(re.search(r'^journal ([0-9A-Fa-f]{16}) ', out, re.M)[1], 16)
        if (after & (marks | credit)) != (marks | credit):
            raise SystemExit(f'Lost or missing progress at {name}. Expected {marks|credit:016X}, got {after:016X}.')
        marks = after
        if change:
            print(f'PASS  {name}, one batch, inventory and hotbar match, marks {marks:016X}', flush=True)
        return name

    current = step('select+triangle', 'list')
    for button, key in group_moves(data.groups, current, 'Storage'):
        step(button, 'list', data.groups[key][:1])

    step(confirm, 'recipe', {controller:'Ready'})
    step('square', 'recipe', {controller:'Crafted!'}, {iron:-4, dust:-4, gold:-1, (254,8):1}, 1<<21)
    step('right', 'recipe', {cable:'Ready'})
    step('square', 'recipe', {cable:'Crafted!'}, {glass:-2, dust:-1, (254,9):8}, 1<<32)
    for button in ('right','down','down'):
        step(button, 'recipe', {grid:'Items missing'})
    step(confirm, 'recipe', {table:'Ready'})
    step('square', 'recipe', {table:'Crafted!'}, {bench:1, **{key:-n for key,n in wood.items()}})
    step(back, 'recipe', {grid:'Ready'})
    step('square', 'recipe', {grid:'Crafted!'}, {bench:-1, iron:-3, glass:-3, dust:-2, (254,10):1}, 1<<22)
    step(back, 'list', [grid])
    step(back, 'closed')
    print('PASS  Controller, eight cables and Grid. Returned to play with all three discoveries.', flush=True)


def frame_key(view, title, expected, variant=None):
    # A product has a separate focus for every selectable supply. Repeated
    # returns to the same selection still require the normal text checks.
    focus = expected.get(title) if view in ('process', 'uses') and isinstance(expected, dict) else None
    return (view, title, focus, variant) if variant else (view, title, focus)


def capture_page(view, expected, seen, variant=None):
    if view == 'closed':
        return False
    return not expected or any(frame_key(view, title, expected, variant) not in seen for title in expected)


def main(vita, folder, argv, craft=False):
    name = 'craft-vita' if craft else 'journal-vita'
    task = ('Make a Controller, eight cables and a Grid in a prepared disposable Overworld.' if craft else
            'Check every guide and card in a safe, stationary disposable Overworld.')
    p = argparse.ArgumentParser(prog='dev test ' + name, description=(
        task + ' Start in the HUD with all overlays closed. The world continues to run.'))
    if craft:
        p.add_argument('--spend', required=True, action='store_true',
                       help='spend 7 iron, 7 redstone, 1 gold ingot, 5 glass and 4 mixed planks')
    else:
        p.add_argument('--find', metavar='PRODUCT', action='extend', nargs='+',
                       help='check only these crafts or processes in one visit to Find')
        p.add_argument('--via', metavar='ITEM', help='open --find from this ingredient or machine in Uses')
    p.add_argument('--circle', action='store_true', help='use Circle to confirm and Cross to go back')
    p.add_argument('--shots', action='store_true', help='save every open view, including repeats')
    p.add_argument('--proof', action='store_true', help='capture distinct pages and compare every pixel against the PC renderer')
    args = p.parse_args(argv)
    catalogue = folder / 'journal' / 'pages.tsv'
    if not catalogue.is_file():
        raise SystemExit('Run dev test journal first to generate the expected titles.')
    data = Catalogue(catalogue.read_text(encoding='utf8').splitlines())
    targets = []
    if not craft:
        if args.via is not None and args.find is None:
            p.error('--via requires --find')
        if args.find is not None:
            targets = [find_target(data, product, args.via) for product in args.find]
    prefix = 'craft' if craft else 'find' if targets else 'journal'
    report = folder / f'{prefix}-{datetime.datetime.now():%Y%m%d-%H%M%S-%f}.jsonl'
    print(f'Report {report}', flush=True)
    bags = []
    seen = set()
    with contextlib.closing(vita.Vita()) as v, report.open('x', encoding='utf8') as log:
        previous = None

        def send(button, view, expected, variant=None, *, from_bookmark=False):
            opening = (not from_bookmark and button == 'select+triangle' and view == 'list'
                       and (not previous or previous[0] == 'closed'))
            if not craft and button == 'square':
                slots = (previous and previous[0] == 'guide' and previous[1] in data.examples
                         and variant == ('slots', previous[1]) and view == 'process')
                uses = (previous and previous[0] == 'find' and data.finder.get(previous[1])
                        and view == 'uses' and set(expected.values()) == {previous[1]})
                page = previous and previous[0] == 'list' and previous[1] in data.index and view == 'list'
                if not slots and not uses and not page:
                    raise SystemExit('Square requires a verified quest, finder or processing list.')
            delay = 710 if craft and button == 'square' else 170
            lines = [f'press {button} 145', f'wait {delay}'] if button else []
            if craft or view == 'closed':
                lines.append('bag')
            proof = args.proof and view != 'closed'
            metadata = proof or opening or (craft and view != 'closed') or (variant and view == 'process')
            lines += ['journal frame' if metadata else 'journal', 'state']
            if (args.shots and view != 'closed') or (proof and (craft or capture_page(view, expected, seen, variant))):
                lines.append('shot')
            status = vita.zerom_script(v, lines)
            if not status.startswith('ok'):
                raise SystemExit(f'{status}\n{vita.game_state(v)}')
            out = vita.result_text(v, status, vita.OUT_FILE).strip().replace('\r','')
            state = vita.result_text(v, status, vita.STATE_FILE).strip().replace('\r','')
            shot = Path(vita.game_frame(v, status)).name if 'shot' in lines else ''
            print(json.dumps(dict(button=button, output=out, state=state, screenshot=shot)),
                  file=log, flush=True)
            if metadata:
                snapshot = workshop_frames.display_state(out)
                if variant and view == 'process':
                    cursor = int(snapshot.split()[2], 16)
                    tip = variant == 'tip' or (isinstance(variant, tuple) and variant[0] == 'tip')
                    if (cursor >> 30 & 3) != (3 if tip else 2):
                        raise SystemExit(f'Wrong processing view for {variant}: {snapshot}')
                if craft and not snapshot.endswith(' 1'):
                    raise SystemExit('Expected Quick Craft opened directly from the HUD. Stop and close all overlays.')
            if opening and resumed_page(data, out, state):
                # Inside an open Quick Craft page this chord goes to the list.
                # Never repeat a spend or a navigation input on an unexpected view.
                return send('select+triangle', 'list', expected, from_bookmark=True)
            return out, state

        def step(button, view, expected=None, variant=None):
            nonlocal previous
            out, state = send(button, view, expected, variant)
            page = read_page(out, state, view, expected)
            previous = view, page
            if args.proof and view != 'closed':
                seen.add(frame_key(view, page, expected, variant))
            if view == 'closed':
                bag = re.search(r'^bag:.*$', out, re.M)
                if not bag:
                    raise SystemExit('Missing inventory snapshot.')
                bags.append(bag[0])
            return page

        if craft:
            storage_trip(data, send, args.circle)
            return report if args.proof else None
        if targets:
            find_trip(data, step, targets, circle=args.circle)
        else:
            walk(data, step, args.circle)
    if len(bags) != 2 or bags[0] != bags[1]:
        raise SystemExit('Inventory changed during navigation. Compare snapshots in ' + str(report))
    print('PASS  Returned to play, inventory unchanged', flush=True)
    return report if args.proof else None
