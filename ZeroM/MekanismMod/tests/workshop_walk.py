"""Run the Vita guide walk through the real controller and menu code on the host."""
import contextlib
import io
import re
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import workshop_check

HUD = ('ui: L5 (UIScene_HUD)\n'
       'player: pos 1 65 2 look 0 85 dim 0 hp 20.0 slot 1 held 0\n'
       'tick: 0.02 s ago')
# Empty, old, complete and mixed progress. Include a remembered list position.
STARTS = [(0, 0), (0xffffffff, 60), (0x1fffffffffffffff, 82),
          (0x3fffffffffffffff, 83), (0x3fffffffffffffff, 121),
          (0x7fffffffffffffff, 123), (0x4000000000000000, 84),
          (0x2affaa455555555, 22), (7, 30), (0x7fffffff, 13), (0x12222222, 116)]


def check(exe, pages, circle, marks, first):
    confirm, back = ('circle', 'cross') if circle else ('cross', 'circle')
    reports = 0
    state = []
    seen = set()
    capture = closed = True
    images = views = 0
    with subprocess.Popen([exe, '--controls', str(int(circle)), format(marks, 'x'), str(first)],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as process:
        def step(button, view, expected=None, variant=None, probe=False):
            nonlocal reports, state, images, views, closed
            print(button or '-', file=process.stdin, flush=True)
            response = process.stdout.readline().strip()
            # Active overlay, list requests, previews, craft attempts, pending reply, direct overlay.
            state = list(map(int, process.stdout.readline().split()))
            assert len(state) == 6, (button, response)
            reports += 1
            if view == 'list' and closed and not re.match(r'journal \w+ list ', response):
                # Quick Craft opens where the player left. The chord shows the list.
                closed = False
                return step('select+triangle', view, expected)
            closed = view == 'closed'
            if button == 'square' and view == 'recipe':
                assert response.endswith('Crafted!'), response
                return
            if view == 'process' and not probe:
                # Deliberately try to spend ingredients on every instruction
                # screen here on the host, including those reached via Square.
                before = state
                step('square', view, expected, probe=True)
                assert state == before
            title = workshop_check.read_page(response, HUD, view, expected)
            if capture and view != 'closed' and not probe:
                views += 1
                key = workshop_check.frame_key(view, title, expected, variant)
                if workshop_check.capture_page(view, expected, seen, variant):
                    seen.add(key)
                    images += 1
                assert key in seen
            return title

        with contextlib.redirect_stdout(io.StringIO()):
            workshop_check.walk(pages, step, circle)
        capture = False
        for group in pages.chapters.values():
            for name in group:
                assert ('guide', name, None) in seen
        for group, names in pages.groups.items():
            if group != 'Processing':
                for name in names:
                    assert ('recipe', name, None) in seen
        for name in pages.finder:
            assert ('find', name, None) in seen
        if pages.finder:
            assert ('uses', 'Crusher', 'Basic Control Circuit') in seen
            assert ('uses', 'Basic Control Circuit', 'Redstone') in seen
        for title, item in pages.examples.items():
            for mode in ('slots', 'tip'):
                assert ('process', item, pages.index[item], (mode, title)) in seen
        for links in pages.processes.values():
            for item, machine in links.values():
                assert ('process', item, machine, 'ingredient') in seen
        for item, machine in pages.index.items():
            for mode in ('index', 'tip'):
                assert ('process', item, machine, mode) in seen
            for part in pages.supplies[item]:
                assert ('process', item, part) in seen
        # The extra quest, tip and ingredient contexts are intentional.
        # Still avoid capturing over 300 identical return pages per walk.
        # We decide before pressing. A chapter jump can land on a previously
        # seen goal when the chapter also includes an unseen project.
        assert len(seen) <= images <= len(seen) + 2 * len(pages.chapters) + 1
        assert views - images >= 300, (images, views)
        methods = sum(map(len, pages.processes.values()))
        linked = sum(1 for supplies in pages.supplies.values() for part, machine in supplies.items()
                     if machine or part in pages.machines)
        recipes = sum(map(len, pages.groups.values())) - len(pages.index)
        # A table-linked process returns to a table card (two previews).
        # An index-linked process cancels the preview on the way back.
        reads = recipes + 2 * methods + 1
        reads += len(pages.index) + linked + 1 if pages.index else 2 * linked
        if pages.finder:
            # One result card, then the same card when exiting its Uses list.
            reads += 2
        assert state[0] == 0 and state[2] == reads and state[3:] == [0, 0, 0], (state, reads)
        # The targeted utility reuses the same controller and guards as the
        # full walk. Check every direct and reverse lookup once per layout.
        if first == 0 and pages.finder:
            with contextlib.redirect_stdout(io.StringIO()):
                for group in pages.groups.values():
                    for goal in group:
                        workshop_check.find_trip(pages, step, [(goal, None)], circle=circle)
                for part, uses in pages.finder.items():
                    for goal in uses:
                        workshop_check.find_trip(pages, step, [(goal, part)], circle)
                batch = [('Garden Cloche',None), ('Wheat','Wheat Seeds'), ('Bio Fuel','Wheat')]
                before = reports
                workshop_check.find_trip(pages, step, batch, circle)
                assert reports - before < 45
            assert not state[0] and state[3:] == [0, 0, 0], state
        step('select+l', 'closed')
        step('down', 'closed')
        if step(confirm, 'list') in pages.index:
            step('r', 'list', next(iter(pages.groups.values()))[:1])
        assert state[0] and not state[-1]
        before = state[1:3]
        for _ in range(17):
            step('down', 'list')
        step('square', 'list')
        assert state[1:3] == before
        step(confirm, 'recipe')
        step('square', 'recipe')
        assert state[3:5] == [1, 1]
        step(back, 'list')
        step(back, 'closed')
        assert state[0] and not state[4]
        step(confirm, 'list')
        step(confirm, 'recipe')
        step('select+l', 'closed')
        assert not state[0] and not state[4]
        process.stdin.close()
        assert process.wait(timeout=5) == 0
    return reports, images, views


def starter(exe, pages, circle, marks, first):
    """Exercise the same storage trip against the loader and game-call doubles."""
    reads = crafts = 0
    args = [exe, '--starter', str(int(circle)), format(marks, 'x'), str(first)]
    with subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True) as process:
        def send(button, view, expected):
            nonlocal reads, crafts
            print(button or '-', file=process.stdin, flush=True)
            journal, bag, bar = [process.stdout.readline().strip() for _ in range(3)]
            reads += 1
            crafts += button == 'square'
            return journal+'\n'+bag, HUD+'\n'+bar

        with contextlib.redirect_stdout(io.StringIO()):
            workshop_check.storage_trip(pages,send,circle)
        process.stdin.close()
        assert process.wait(timeout=5) == 0
    assert crafts == 4
    return reads


def main(exe):
    rows = subprocess.check_output([exe, '--pages'], text=True).splitlines()
    pages = workshop_check.Catalogue(rows)
    runs = [check(exe, pages, circle, marks, first)
            for circle in (False, True) for marks, first in STARTS]
    total, images, views = map(sum, zip(*runs))
    # Each list can be the one the player left selected. Start on a
    # non-first row of Storage too. Vary all 36 inventory layouts.
    count = sum(map(len,pages.groups.values()))
    trips = [starter(exe,pages,circle,STARTS[first%len(STARTS)][0],first)
             for circle in (False,True) for first in range(count)]
    print(f'PASS  {len(trips)} Storage trips, {sum(trips)} menu and inventory checks, '
          f'{len(trips)*4} batches, mixed wood in nested Table, 3 discoveries and named items protected')
    quests = sum(map(len, pages.chapters.values()))
    recipes = sum(map(len, pages.groups.values())) - len(pages.index)
    methods = sum(map(len, pages.processes.values()))
    if pages.finder:
        print(f'PASS  {2*count} targeted products and {2*sum(map(len,pages.finder.values()))} targeted Uses trips with no crafts')
    print(f'PASS  {len(STARTS)*2} controller walks, both button assignments and {len(STARTS)} save states')
    print(f'PASS  {quests} guides, {len(pages.examples)} shortcuts, {recipes} recipes, {len(pages.index)} processes and {methods} material links per walk, '
          f'{total} readbacks, 0 unrequested crafts')
    print(f'PASS  {sum(map(len, pages.supplies.values()))} inputs including all nested material links, '
          'no inventory read on scrolling a process or opening nested instructions')
    print(f'PASS  Proof mode would capture {images} of {views} open screens, covering every guide, '
          'crafting recipe, machine product and input')
    print('PASS  Home, list scroll and jump without new reads, held Square makes one batch and exit clears requests')


if __name__ == '__main__':
    main(sys.argv[1])
