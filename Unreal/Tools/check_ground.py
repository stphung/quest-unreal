"""Is there ground under every place in the Deep where somebody works, walks or fights, and nothing in the way?

    python3 -B Unreal/Tools/check_ground.py [FOLDER [LAYER…]]

The places are read from the game's own tables. FOLDER holds the exported halls, and is normally where build_art.py leaves them."""
import math
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
SINK, RISE, REACH = 14, 16, 14  # How far, in cm, the ground may be off, and how far around the middle of a person it counts.
# The hoist needs the shaft for itself. It is open to the front.
SHAFT = [(x, y) for x in range(-250, 40, 24) for y in (-124, -60, 0, 60, 124)]
SPOT = re.compile(r'\{\s*(-?[\d.]+),\s*(-?[\d.]+),\s*(-?[\d.]+)\}')


def table(source, head):
    """Every place inside one function of the game."""
    text = source[source.index(head):]
    body = text[:text.index('\n}')]
    return [tuple(map(float, m)) for m in SPOT.findall(body)]


def lanes(points, step=40):
    """A lane is two places where people stop, and everything between them."""
    out = []
    for a, b in zip(points[::2], points[1::2]):
        n = max(1, round(math.dist(a, b) / step))
        for k in range(n + 1):
            point = tuple(x + (y - x) * k / n for x, y in zip(a, b))
            out.append((*point, k in (0, n)))
    return out


def places():
    code = (ROOT / 'Source/Quest/Descent.cpp').read_text(encoding='utf-8')
    yard = (ROOT / 'Source/Quest/Taproot.cpp').read_text(encoding='utf-8')
    walks = {'Hauling': 'FLane Hauling(', 'Searching': 'FLane Searching(', 'Elsewhere': 'FLane Elsewhere(', 'Fetching': 'FLane Fetching('}
    out = {name: lanes(table(code, head)) for name, head in walks.items()}
    out |= {name: table(code, head) for name, head in {'Fighting': 'V Fighting(', 'Reserve': 'V Reserve(', 'Hunting': 'const FHunt &Hunting('}.items()}
    # In each group of five the second and fifth carry boards instead of standing at Work.
    work = table(yard, 'V Work(')
    out['Work'] = [spot for i, spot in enumerate(work) if i % 5 not in (1, 4)]
    # With a tower going up, the second takes a separate lane. The fifth uses Fetching(3, 0).
    across = re.search(r'Across\s*&&\s*I\s*<\s*3\s*\?\s*FLane(.*?)\s*:', code, re.S)
    ends = SPOT.findall(across[1]) if across else []
    if len(ends) != 2:
        raise ValueError('Cannot find the bridge carrier lane in Descent.cpp')
    out['Fetching'] += lanes([tuple(map(float, m)) for m in ends])
    # On the platform everybody stands 12 above the floor. It is not part of a hall.
    return {name: [(x, y, all(stops)) for x, y, z, *stops in spots if z == 0] for name, spots in out.items()}


def formula(source, head):
    """The five places of a function that works them out in one line."""
    line = re.search(r'return \{(.*)\};', source[source.index(head):]).group(1)
    return [eval(f'({line})', {'Index': k}) for k in range(5)]


def camp():
    code = (ROOT / 'Source/Quest/Descent.cpp').read_text(encoding='utf-8')
    # Whoever steps off the hoist is measured from the middle of the shaft.
    x, y = map(float, re.search(r'Hoist\((-?[\d.]+), (-?[\d.]+), 0\)', (ROOT / 'Source/Quest/Taproot.h').read_text(encoding='utf-8')).groups())
    out = {name: table(code, f'V {name}(') for name in ('Camped', 'Honored')}
    out['Ahead'] = [(-150, -236, 0)] + [(-78 if -690 < b < -450 else -150, b, c) for a, b, c in out['Camped'] if not -468 < b < -292]
    out['Returned'] = [(x + a, y + b, z) for a, b, z in table(code, 'V Returned(')]
    return {name: [(x, y, True) for x, y, z in spots if z == 0] for name, spots in out.items()}


def hall(folder, layer):
    """Everything in one hall, as one tree in the coordinates of the game. The camp is layer 0."""
    points, faces = [], []
    for part in sorted(folder.glob(f'DeepHall{layer:02d}*.fbx') if layer else folder.glob('DeepCamp*.fbx')):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.fbx(filepath=str(part))
        for thing in bpy.context.scene.objects:
            if thing.type != 'MESH':
                continue
            base, scale = len(points), 100 * bpy.context.scene.unit_settings.scale_length
            for v in thing.data.vertices:
                w = thing.matrix_world @ v.co * scale
                points.append((w.x, -w.y, w.z))
            faces += [tuple(base + k for k in f.vertices) for f in thing.data.polygons]
    return BVHTree.FromPolygons(points, faces) if faces else None


def look(tree, x, y):
    """How high the first thing is below a person's head and shoulders, at nine places. A joint between two stones may lie under some of them."""
    around = [(0, 0)] + [(q * math.cos(a), q * math.sin(a)) for q, turn in ((8, .3), (REACH, 1.1)) for a in (turn + k * math.pi / 2 for k in range(4))]
    hits = [tree.ray_cast(Vector((x + dx, y + dy, 176)), Vector((0, 0, -1)), 400)[0] for dx, dy in around]
    return [h.z if h else None for h in hits]


def main():
    given = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    folder = Path(given[0]) if given else ROOT / 'Saved/SourceBuild/Art/Sculpt'
    layers = [int(k) for k in given[1:]] or range(31)
    gateway = [(x, y, True) for x, y, _ in formula((ROOT / 'Source/Quest/Descent.cpp').read_text(encoding='utf-8'), 'V Waiting(')]
    wrong = count = 0
    for layer in layers:
        tree = hall(folder, layer)
        if tree is None:
            raise SystemExit(f':: No hall for layer {layer} in {folder}. Build the art first.')
        for x, y in SHAFT:
            count += 1
            floor = tree.ray_cast(Vector((x, y, 0)), Vector((0, 0, -1)), 400)[0] if layer else None
            if floor and floor.z > -112:
                wrong += 1
                print(f':: layer {layer:2d}  something reaches into the shaft at {x:.0f} {y:.0f}, {floor.z:.0f} high')
        for name, spots in ((places() | ({'Waiting': gateway} if layer == 30 else {})) if layer else camp()).items():
            stumbled = False
            for x, y, stops in spots:
                count += 1
                seen = look(tree, x, y)
                ground = [z for z in seen if z is not None and z > -SINK]
                high = max((z for z in seen if z is not None), default=None)
                hole = len(ground) < 3
                # Whoever walks steps over a hole that is only as wide as a foot.
                fault = 'nothing below' if hole and (stops or stumbled) else f'stands in something {high:.0f} high' if high > RISE else ''
                stumbled = hole
                if fault:
                    wrong += 1
                    print(f':: layer {layer:2d}  {name:9s} {x:6.0f} {y:6.0f}  {fault}   {[None if z is None else round(z) for z in seen]}')
    print(f':: {count} places in the camp and the halls, {wrong} wrong')
    if wrong:
        raise SystemExit(1)


if __name__ == '__main__':
    try:
        import bpy
    except ModuleNotFoundError:
        import host
        sys.exit(host.blender(__file__, *sys.argv[1:]))
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree

    main()
