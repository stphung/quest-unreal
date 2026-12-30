"""The Undying Storm, sculpted for a lens that comes within arm's length.

It is made of three things. Rock is what the storm has torn up and wears: the
skull, the jaw, ribs, shoulders, gauntlets and claws. Cloud is what holds that
together. The rest is lightning: the eyes, the throat, the heart, the ball in
its hand and whatever shows through the cracks. The finish says which is which.
Metal above .3 is rock, a light above .45 burns, and everything else is cloud.

The joints are those of the other whirlwinds, and a jaw.
"""
from functools import partial
from math import cos, pi, sin, tau
from random import Random

import numpy as np
from mathutils.kdtree import KDTree

from .field import Cast, Noise, chain, curve, cut, dye, ellipsoid, finish_of, join, lerp, near_line, neighbors, nets, normals, ramp, smooth
from .skin import FRONT, SIDES, UP, V
from .varnish import coat_mesh, vectors

DEEP, STONE, WORN, GRIT = 0x0c0d17, 0x2a2c40, 0x6b7192, 0x3b3350
NIGHT, VIOLET, LILAC, PALE = 0x1d1838, 0x453d86, 0x7468c4, 0xa9a6ea
SPARK, WHITE = 0x58ccff, 0xd9f4ff
ROCK = .3  # Metal above this is rock.

noise = Noise(10)
TABLE = np.random.default_rng(1010).random((32, 32, 32, 3))
CHEST, NECK = np.array((-10., 0., 136.)), np.array((-25., 0., 160.))


def cells(p, size):
    """The nearest and second nearest of scattered points, and the lot and place of the nearest."""
    q = np.asarray(p, float)/size
    base = np.floor(q).astype(int)
    first, second = np.full(len(q), 9.), np.full(len(q), 9.)
    lot, place = np.zeros((len(q), 3)), np.zeros((len(q), 3))
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            for c in (-1, 0, 1):
                i = base+(a, b, c)
                w = TABLE[tuple((i & 31).T)]
                at = i+w
                d = np.linalg.norm(at-q, axis=1)
                near = d < first
                second = np.where(near, first, np.minimum(second, d))
                first = np.where(near, d, first)
                lot[near], place[near] = w[near], at[near]
    return first, second, lot, place*size


def chiseled(p, n, size, seed, *, tilt=.2, step=.05):
    """Split a surface into flat faces, each through a place on it. Heights along the normals,
    how deep in a split each place is, and the lot of its face."""
    pick = np.random.default_rng(seed)
    grid, chosen = {}, []
    reach = size*(.7+.6*noise(p+seed, size*3.1))
    for i in pick.permutation(len(p)):
        c = tuple(int(v//size) for v in p[i])
        if all(np.sum((p[i]-p[j])**2) > reach[i]**2*.8 for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1)
               for j in grid.get((c[0]+x, c[1]+y, c[2]+z), ())):
            grid.setdefault(c, []).append(i)
            chosen.append(i)
    tree = KDTree(len(chosen))
    for k, i in enumerate(chosen):
        tree.insert(p[i], k)
    tree.balance()
    lots = pick.random((len(chosen), 5))
    face = n[chosen]+(lots[:, :3]-.5)*2*tilt
    face /= np.linalg.norm(face, axis=1)[:, None]
    # The borders wander a little, or they would be ruled lines.
    wander = p+size*.07*np.stack([noise(p+k*7.7+seed, size*.5)-.5 for k in range(3)], -1)
    own, gap = np.zeros(len(p), int), np.ones(len(p))
    for i, q in enumerate(wander):
        found = tree.find_n(q, 2)
        own[i] = found[0][1]
        gap[i] = (found[1][2]-found[0][2])/size if len(found) > 1 else 1.
    at = p[chosen][own]
    lift = ((at-p)*face[own]).sum(1)/np.maximum(.45, (n*face[own]).sum(1))
    lift = np.clip(lift, -.3*size, .3*size)+size*step*(lots[own, 3]-.5)*2
    # Not every border has opened.
    open_ = ramp(.42, .6, noise(p+seed*3.3, size*1.6))
    return lift, ramp(.13, .0, gap)*open_, lots[own, 4]


def broken(p, size, depth):
    """Grain that is finer than the faces."""
    first, second, lot, _ = cells(p, size)
    return depth*(lot[:, 0]-.5)*ramp(0, .3, second-first), ramp(.12, .02, second-first), lot[:, 1]


def split(p, n, faces, size, seed, *, fine=.46, give=1.):
    """Break a cast surface into rock. The new places and normals, its splits, faces and edges."""
    keep = np.broadcast_to(np.asarray(give, float), len(p))
    lift, crack, lot = chiseled(p, n, size, seed)
    p = p+n*(keep*(lift-.055*size*crack))[:, None]
    m = normals(p, faces)
    lift, small, _ = chiseled(p, m, size*fine, seed+1, tilt=.16, step=.03)
    p = p+m*(keep*(.6*lift-.035*size*fine*small))[:, None]
    m = normals(p, faces)
    edge = np.clip(1-(m*n).sum(1), 0, 1)
    return p, m, crack, small, lot, edge


def heaped(p, size):
    """Heads of cloud, round where they face out and creased between."""
    q = p+(np.stack([noise(p+k*9.1, size*1.7)-.5 for k in range(3)], -1))*size*.9
    big, _, lot, _ = cells(q, size)
    small, _, _, _ = cells(q+5., size*.46)
    tiny, _, _, _ = cells(q-3., size*.22)
    dome = lambda f: 1.-np.clip(f/.95, 0, 1)**2
    return size*(.52*dome(big)*(.55+.9*lot[:, 0])+.21*dome(small)+.075*dome(tiny)), .55*dome(big)+.3*dome(small)+.15*dome(tiny)


def mixed(a, b, t):
    return a+(b-a)*np.clip(np.asarray(t, float), 0, 1)[..., None]


def poured(shape, box, step, softly=3):
    """A mirrored shape as quads. It is only worked out on one side."""
    (x0, x1), wide, (z0, z1) = box
    xs, zs = np.arange(x0, x1+step, step), np.arange(z0, z1+step, step)
    half = np.arange(step*.5, wide+step, step)
    d = np.empty((len(xs), len(half), len(zs)), np.float32)
    mesh = np.stack(np.meshgrid(half, zs, indexing='ij'), -1)
    for i in range(0, len(xs), 16):
        part = xs[i:i+16]
        p = np.empty((len(part), *mesh.shape[:2], 3))
        p[..., 0], p[..., 1:] = part[:, None, None], mesh
        d[i:i+16] = shape(p)
    p, faces = nets(np.concatenate((d[:, ::-1], d), 1), xs, np.concatenate((-half[::-1], half)), zs)
    mean = neighbors(faces, len(p))
    return smooth(p, mean, softly), faces, mean


def rock_paint(p, n, crack, small, lot, charge, size=1.):
    """Dark in the splits, scoured on the faces that look up, and lit from inside where it is charged.
    A light below .45 burns nowhere by itself. It says how charged the rock is, for the
    cracks that the material draws, which are finer than any net."""
    c = mixed(np.broadcast_to(dye(STONE), p.shape), dye(GRIT), ramp(.45, .7, noise(p+31., 14.*size)))
    c = mixed(c, dye(DEEP), .7*ramp(.62, .3, noise.rich(p, 9.*size)))
    c = c*(.55+.8*lot)[:, None]
    c = mixed(c, dye(WORN), .34*ramp(.1, .9, n[:, 2])*(.4+.9*noise(p, 5.*size)))
    c = mixed(c, dye(DEEP), .9*crack*(1-charge)+.45*small)
    lit = np.clip(crack**1.5*charge, 0, 1)
    c = mixed(c, mixed(np.broadcast_to(dye(SPARK), p.shape), dye(WHITE), ramp(.6, 1., lit)), ramp(.12, .5, lit))
    rough = np.clip(.66+.18*crack-.2*lot+.14*(noise(p, 3.1)-.5), .34, .95)
    return c, finish_of(len(p), rough, .55*(1-ramp(.2, .7, lit)), np.maximum(1.15*lit**1.4, .4*np.clip(charge, 0, 1)), .3)


def cloud_paint(p, n, crest, dark=0.):
    c = mixed(np.broadcast_to(dye(NIGHT), p.shape), dye(VIOLET), ramp(.12, .5, crest))
    c = mixed(c, dye(LILAC), .8*ramp(.42, .8, crest)*ramp(-.7, .8, n[:, 2]+.5*n[:, 1]*-1))
    c = mixed(c, dye(PALE), .4*ramp(.66, .95, crest)*ramp(0, .9, n[:, 2]))
    return c*(1-.5*np.asarray(dark))[..., None] if np.ndim(dark) else c*(1-.5*dark), finish_of(len(p), .9, 0., .013, .12)


def boulder(m, shape, box, step, share, *, grain=9., charge=None, inside=None, origin=(0, 0, 0), seed=1, cloth=None):
    """Cast a shape in broken rock."""
    p, faces, mean = cloth or poured(shape, box, step, 2)
    n = normals(p, faces)
    hollow = np.zeros(len(p)) if inside is None else inside(p)
    p, n, crack, small, lot, _ = split(p, n, faces, grain, seed, give=1-.75*hollow)
    charged = np.zeros(len(p)) if charge is None else np.clip(charge(p), 0, 1)
    c, f = rock_paint(p, n, crack, small, lot, charged)
    if inside is not None:
        c, f = throat(p, c, f, hollow)
    at = p+np.asarray(origin, float)
    m.pour(at, c, f, share(at) if callable(share) else {share: np.ones(len(p))}, faces.tolist())
    return at, n


def throat(p, c, f, hollow):
    """It burns behind the teeth, brightest far down."""
    deep = ramp(-34., 2., p[:, 0])
    veins = np.abs(noise.rich(p*(1, 1, 1.6), 7.)-.5)*2
    burn = hollow*(.10+.9*deep*ramp(.55, .0, veins)+.75*deep**2)
    c = mixed(c, dye(DEEP), hollow)
    c = mixed(c, mixed(np.broadcast_to(dye(SPARK), p.shape), dye(WHITE), ramp(.7, 1.2, burn)), ramp(.05, .4, burn))
    f = f.copy()
    f[:, 1] *= 1-ramp(.1, .4, burn)
    f[:, 2] = np.maximum(f[:, 2], 1.2*burn)
    return c, f


def limb(m, path, radii, share, kind, *, n=20, per=7, seed=0, size=7., flute=0., charge=0., tip=None):
    """A tapered body along a curve: a horn, a talon, or a plume of cloud."""
    a, r = np.array(path, float), np.array(radii, float)
    at, wide, along = [], [], []
    count = (len(a)-1)*per
    for k in range(count+1):
        i = min(k//per, len(a)-2)
        t = k/per-i
        out = []
        for q in (a, r):
            w, x, y, z = q[max(0, i-1)], q[i], q[i+1], q[min(i+2, len(q)-1)]
            out.append(x+.5*t*((y-w)+t*((2*w-5*x+4*y-z)+t*(-w+3*x-3*y+z))))
        at.append(out[0])
        wide.append(max(.12, out[1]))
        along.append(k/count)
    at, side = np.array(at), None
    p, out, u, angle = [], [], [], []
    for i, q in enumerate(at):
        d = at[min(i+1, count)]-at[max(i-1, 0)]
        d /= np.linalg.norm(d)
        side = np.cross(d, (0., 0., 1.) if abs(d[2]) < .9 else (0., 1., 0.)) if side is None else side-d*(side@d)
        side /= np.linalg.norm(side)
        up = np.cross(d, side)
        for k in range(n):
            b = tau*k/n
            ray = side*cos(b)+up*sin(b)
            p.append(q+ray*wide[i])
            out.append(ray)
            u.append(along[i])
            angle.append(b)
    p, out, u, angle = np.array(p), np.array(out), np.array(u), np.array(angle)
    thick = np.repeat(wide, n)
    if kind == 'cloud':
        lift, crest = heaped(p+seed*7.3, size)
        lift = (lift-.3*size)*np.minimum(1, thick/size)
    else:
        # It grew in rings, and has split along its length.
        turns = u*(5+1.8*len(path))+.35*np.sin(u*31+seed)+.09*np.sin(angle*3+seed)
        rings = turns % 1.
        lift = thick*(.22*(rings-.5)*(1-.7*u)+flute*np.abs(np.cos(angle*2.5+u*4+seed))*(1-.5*u))
        a_, crack, lot = broken((p+seed*5.1)*(1, 1, .55), max(2.6, .75*max(radii)), .2)
        lift = lift+a_*thick*.3-.07*thick*crack
    p = p+out*lift[:, None]
    faces = [((i-1)*n+k, (i-1)*n+(k+1)%n, i*n+(k+1)%n, i*n+k) for i in range(1, count+1) for k in range(n)]
    faces += [tuple(range(count*n, (count+1)*n)), tuple(reversed(range(n)))]
    if kind == 'cloud':
        c, f = cloud_paint(p, out, crest, .6*u)
    else:
        seam = ramp(.16, .0, rings)+ramp(.93, 1., rings)
        c, f = rock_paint(p, out, .6*crack, np.clip(seam, 0, 1), lot, np.zeros(len(p)), .5)
        f[:, 2] = .4*np.clip(charge*ramp(.05, .7, u), 0, 1)
        if tip is not None:
            c = mixed(c, dye(tip), .75*ramp(.4, 1., u)*(1-np.clip(crack+seam, 0, 1)))
            f[:, 0] = lerp(f[:, 0], .34, ramp(.4, 1., u))
    m.pour(p, c, f, share(p, u) if callable(share) else {share: np.ones(len(p))}, faces)


def ember(m, bone, center, size, *, turn=0., lean=0., power=1.2, n=40, wild=.12, s=1.):
    """Something that burns. White in the middle and ragged at the rim."""
    rows = n//2
    p, f = [], []
    c, d = cos(turn), sin(turn)
    for i in range(rows+1):
        a = pi*min(max(i/rows, .002), .998)
        for k in range(n):
            b = tau*k/n
            p.append((-cos(a), sin(a)*cos(b), sin(a)*sin(b)))
        if i:
            f += [((i-1)*n+k, (i-1)*n+(k+1)%n, i*n+(k+1)%n, i*n+k) for k in range(n)]
    ray = np.array(p)
    q = ray*size*(1+wild*(noise.rich(ray*10+s*3, 5.)-.5)[:, None]*4)
    y, z = q[:, 1]*c-q[:, 2]*d, q[:, 1]*d+q[:, 2]*c
    q = np.stack((q[:, 0]+lean*np.abs(y), y*s, z), -1)+np.asarray(center, float)
    hot = ramp(.45, .95, -ray[:, 0]*.6+.55*(1-np.abs(ray[:, 1])))
    color = mixed(np.broadcast_to(dye(SPARK), q.shape), dye(WHITE), hot)
    m.pour(q, color, finish_of(len(q), .5, 0., power*(.72+.5*hot), .12), {bone: np.ones(len(q))}, [e if s > 0 else e[::-1] for e in f])


def arcs(m, bone, path, radius, power=1.1, n=7):
    """A thread of lightning that stands still in the model."""
    p, f = [], []
    path = [np.asarray(q, float) for q in path]
    side = np.array((0., .3, 1.))
    for i, q in enumerate(path):
        d = path[min(i+1, len(path)-1)]-path[max(i-1, 0)]
        d /= max(1e-6, np.linalg.norm(d))
        side = side-d*(side@d)
        side /= np.linalg.norm(side)
        up, w = np.cross(d, side), radius*(1-.93*i/(len(path)-1))
        p += [q+(side*cos(tau*k/n)+up*sin(tau*k/n))*w for k in range(n)]
        if i:
            f += [((i-1)*n+k, (i-1)*n+(k+1)%n, i*n+(k+1)%n, i*n+k) for k in range(n)]
    f += [tuple(range((len(path)-1)*n, len(path)*n)), tuple(reversed(range(n)))]
    p = np.array(p)
    m.pour(p, np.broadcast_to(dye(WHITE)*.6+dye(SPARK)*.4, p.shape), finish_of(len(p), .5, 0., power, .12), {bone: np.ones(len(p))}, f)


def jagged(pick, a, b, steps, wild):
    a, b = np.asarray(a, float), np.asarray(b, float)
    return [lerp(a, b, i/steps)+np.array([pick.uniform(-1, 1) for _ in range(3)])*wild*sin(pi*i/steps)**.5 for i in range(steps+1)]


# ---- The head, from the root of the neck. Shapes are mirrored, so Y is positive.
SOCKET, SOCKET_SIZE = (-32., 14.5, 21.5), (12., 9.4, 6.6)


def folded(p):
    q = np.array(p, float)
    q[..., 1] = np.abs(q[..., 1])
    return q


def tilted(p, center, size, turn):
    """An ellipsoid that rises to the outside."""
    d = p-np.array(center, float)
    c, s = cos(turn), sin(turn)
    q = np.stack((d[..., 0], d[..., 1]*c+d[..., 2]*s, d[..., 2]*c-d[..., 1]*s), -1)
    return ellipsoid(q, (0, 0, 0), size)


def maw(p):
    """The room behind the teeth, down into the neck."""
    return chain(p, [(-52, 0, -10), (-34, 0, -8), (-16, 0, -6), (4, 0, -6), (16, 0, -14)], [(21, 11.5), (19.5, 11.5), (17, 11), (13, 11), (8, 8)])


def skull(p):
    p = folded(p)
    d = ellipsoid(p, (4, 0, 30), (27, 25, 25))
    # The face, narrow at the mouth and wide at the cheek.
    d = join(d, chain(p, [(-4, 0, 26), (-20, 0, 17), (-31, 0, 8), (-37, 0, 3)], [(23, 20), (19, 15), (15, 9), (11, 6)]), 7)
    d = join(d, chain(p, [(4, 24, 4), (-12, 21, 1), (-27, 14, -.5), (-36, 6, -1), (-38, 0, -1)], [(5, 7), (5, 6), (4.6, 5.4), (4.4, 5), (4.4, 5)]), 4)
    # Cheekbones that stand off the face, and the bridge of a nose long broken.
    d = join(d, chain(p, [(-36, 8, 9), (-34, 17, 11.5), (-24, 26, 15), (-8, 31, 20), (8, 31, 26)], [3, 4.6, 5.6, 5.4, 4]), 3.2)
    d = join(d, chain(p, [(-36, 0, 29), (-43, 0, 20), (-45, 0, 12), (-40, 0, 6)], [(5, 5), (4.2, 5), (5, 4), (4, 3)]), 4)
    # A brow like a shelf of rock.
    d = join(d, chain(p, [(-40, 0, 27), (-43, 8, 29), (-40, 17, 34), (-30, 26, 40), (-14, 32, 45), (4, 33, 46)], [5, 6, 6.8, 6.6, 5.6, 3.6]), 3)
    d = join(d, chain(p, [(-34, 0, 36), (-24, 0, 50), (-6, 0, 58), (14, 0, 55), (30, 0, 44)], [4.2, 5, 5.6, 5, 3.6]), 5)
    d = join(d, chain(p, [(-34, 11, 40), (-18, 15, 51), (4, 16, 54), (24, 14, 46)], [3.2, 4.4, 4.6, 3]), 4)
    # The roots of the horns, and the hinge.
    d = join(d, ellipsoid(p, (-6, 22, 46), (12, 9.5, 10)), 5)
    d = join(d, ellipsoid(p, (16, 22, 42), (10, 8, 9)), 5)
    d = join(d, ellipsoid(p, (0, 25, 4), (9, 6, 9)), 4)
    d = cut(d, tilted(p, SOCKET, SOCKET_SIZE, .42), 2.2)
    d = cut(d, ellipsoid(p, (-24, 12.5, 21), (10, 7, 5.5)), 2)
    d = cut(d, tilted(p, (-42, 3.6, 9), (6, 1.9, 4.4), -.3), 1.2)
    # Sunken under the cheekbone and at the temple.
    d = cut(d, ellipsoid(p, (-20, 27, 5), (10, 5, 4.6), .15), 3)
    d = cut(d, ellipsoid(p, (-8, 34, 33), (11, 4.5, 5)), 3)
    return cut(d, maw(p), 2.4)


def mandible(p):
    p = folded(p)
    d = chain(p, [(2, 25, 3), (-3, 26, -10), (-14, 21, -21), (-27, 12, -26), (-36, 5, -27), (-39, 0, -27)], [(4.6, 7), (5, 8), (5, 6.6), (5, 6), (5, 6.4), (5.4, 7)])
    d = join(d, chain(p, [(-6, 0, -21), (-20, 0, -24), (-32, 0, -26)], [(20, 4), (17, 4), (10, 4)]), 5)
    # A keel down the chin, and a ridge along the side.
    d = join(d, chain(p, [(-36, 0, -24), (-43, 0, -31), (-42, 0, -39)], [6, 5, 2]), 5)
    d = join(d, chain(p, [(4, 29, -3), (-8, 29, -16), (-22, 22, -26), (-34, 11, -32)], [3, 4, 4, 2.6]), 3)
    return cut(d, chain(p, [(-52, 0, -11), (-30, 0, -13), (-8, 0, -12), (14, 0, -8)], [(10, 7), (13, 7), (17, 8), (19, 9)]), 2)


def head(m):
    from_neck = lambda q: tuple(np.asarray(q, float)+NECK)

    def charge(p):
        w = np.abs(p[:, 1])
        eye = np.linalg.norm((np.stack((p[:, 0], w, p[:, 2]), -1)-SOCKET)/(1.3, 1.3, 1.), axis=1)
        lips = near_line(np.stack((p[:, 0], w, p[:, 2]), -1), [(-38, 0, -2), (-27, 14, -2), (0, 25, 0)])[0]
        crown = np.exp(-(w/7.)**2)*ramp(38, 52, p[:, 2])
        return .95*ramp(15, 9, eye)+.7*ramp(7, 2, lips)+.6*crown+.8*ramp(.62, .74, noise(p, 19.))

    def inside(p):
        q = folded(p)
        room = np.maximum(ramp(1.6, -.6, maw(q)-1.2), 0)
        for _ in range(1):
            room = room*ramp(-40, -34, p[:, 0])
        return room
    boulder(m, skull, ((-56, 40), 42, (-18, 70)), .72, 'Head', grain=8.5, seed=11, charge=charge, inside=inside, origin=NECK)
    boulder(m, mandible, ((-54, 14), 40, (-46, 16)), .78, 'Jaw', grain=7.5, seed=21,
            charge=lambda p: .9*ramp(-17, -11, p[:, 2])*ramp(-2, -8, p[:, 0])+.7*ramp(.62, .74, noise(p, 15.)),
            inside=lambda p: ramp(1.4, -.4, chain(folded(p), [(-52, 0, -11), (-30, 0, -13), (-8, 0, -12), (14, 0, -8)], [(10, 7), (13, 7), (17, 8), (19, 9)])-1.)*ramp(-34, -26, p[:, 0]), origin=NECK)
    pick = Random(66)
    # Teeth are splinters of the same rock, worn to a glassy edge.
    row = [(-37.5, 2.6, 8), (-36.5, 7.2, 12.5), (-32.5, 11.4, 6.5), (-28, 14.6, 10), (-22.5, 17.2, 6), (-17, 19.4, 8), (-11, 21, 5)]
    for s, side in SIDES:
        for i, (x, y, long) in enumerate(row):
            for top in (True, False):
                size = long*pick.uniform(.85, 1.12)*(1. if top else .82)
                if not top:
                    x_, y_, z, up = x+3.1, y*.96+.4, -19.6 if i < 4 else -17.5+.9*(i-3), 1.
                else:
                    x_, y_, z, up = x, y, -3.2, -1.
                out = np.array((-.5, .5*y/22, 0))*size*.2
                root = np.array((x_, y_, z-up*1.6))
                path = [root, root+out+np.array((0, 0, up*size*.55)), root+out*.2+np.array((.6, 0, up*(size+1.6)))]
                path = [(q*(1, s, 1)+NECK) for q in path]
                limb(m, path, [.24*size+.8, .15*size+.5, .1], 'Head' if top else 'Jaw', 'rock', n=8, per=4, seed=i+7*top+13*s, flute=.12, tip=WORN)
        # Behind the brow the eye is only fire, and it runs out over the temple.
        ember(m, 'Head', from_neck((-27.5, s*14., 20.6)), (4.2, 8.3, 4.1), turn=.42, lean=.34, power=1.3, s=s)
        for j in range(4):
            a = np.array((-28.5+3*j, s*(20+2.1*j), 25+1.4*j))
            b = a+np.array((13+7*j, s*(12+2.*j), 7+5.*j))
            arcs(m, 'Head', [q+NECK for q in jagged(pick, a, b, 7, 1.4)], .85-.1*j, .85)
        # Strokes between the jaws, far back.
        for j in range(3):
            a, b = (-6-8*j, s*(5+3.5*j), 2.5), (-8-7*j, s*(4+4*j), -16.5)
            arcs(m, 'Head', [q+NECK for q in jagged(pick, a, b, 6, 2.2)], .55, 1.)
    ember(m, 'Head', from_neck((5, 0, -7)), (7, 9, 7.5), power=1.05, wild=.25)
    horns(m)


def horns(m):
    grow = []
    for s, side in SIDES:
        flip = lambda pts: [np.array(q, float)*(1, s, 1)+NECK for q in pts]
        # The great pair goes out, up and forward. The lesser pair sweeps back.
        great = [(-6, 20, 42), (-3, 32, 54), (3, 44, 74), (-1, 49, 98), (-14, 45, 119), (-30, 37, 131)]
        lesser = [(15, 20, 40), (25, 30, 50), (40, 38, 66), (50, 39, 88), (49, 34, 108)]
        grow += [(flip(great), [10.5, 9.6, 8, 6.2, 3.8, .3], 26, .9), (flip(lesser), [8.5, 7.6, 6, 3.8, .3], 22, .8)]
        # Where lightning struck, a branch grew.
        grow += [(flip([(1, 41, 68), (12, 52, 80), (17, 57, 99), (11, 58, 114)]), [5, 4.2, 2.8, .2], 16, 1.),
                 (flip([(0, 49, 94), (-13, 56, 103), (-23, 56, 119)]), [4, 2.9, .2], 14, 1.),
                 (flip([(36, 37, 62), (52, 45, 66), (64, 45, 80)]), [4, 2.8, .2], 14, 1.)]
        # Small spurs on the brow, the cheek and the jaw.
        grow += [(flip([(-36, 21, 38), (-40, 27, 47), (-37, 30, 58)]), [4, 2.6, .2], 12, .4), (flip([(-25, 28, 42), (-27, 36, 51), (-20, 41, 62)]), [4.2, 2.8, .2], 12, .4),
                 (flip([(-14, 30, 18), (-10, 41, 17), (2, 48, 24)]), [4.4, 2.8, .2], 12, .3), (flip([(2, 32, 25), (12, 42, 25), (24, 47, 34)]), [4, 2.6, .2], 12, .3)]
        for path, wide in (([(-10, 28, -15), (-6, 38, -19), (4, 45, -16)], 4), ([(-24, 21, -26), (-25, 29, -34), (-18, 34, -41)], 3.6), ([(-36, 9, -30), (-41, 12, -40), (-37, 13, -50)], 3.2)):
            limb(m, flip(path), [wide, wide*.65, .2], 'Jaw', 'rock', n=12, per=6, seed=wide, flute=.1, tip=WORN)
    grow.append(([np.array(q, float)+NECK for q in ((-42, 0, -36), (-49, 0, -46), (-47, 0, -58))], [3.6, 2.4, .2], 12, .3))
    for i, (path, radii, n, lit) in enumerate(grow):
        limb(m, path, radii, 'Jaw' if i == len(grow)-1 else 'Head', 'rock', n=n, per=16 if n > 21 else 10 if n > 13 else 7, seed=i*1.7, flute=.085, charge=lit, tip=WORN)


# ---- The trunk.
def trunk(m):
    def shape(p):
        p = folded(p)
        d = ellipsoid(p, (-4, 0, 139), (30, 41, 26))
        d = join(d, ellipsoid(p, (3, 0, 108), (23, 27, 30)), 12)
        d = join(d, ellipsoid(p, (-7, 41, 145), (20, 19, 18)), 12)
        d = join(d, chain(p, [(-6, 0, 150), (-14, 0, 166), (-14, 0, 182)], [(27, 25), (24, 22), (18, 16)]), 9)
        # A mane behind the skull.
        d = join(d, ellipsoid(p, (14, 0, 186), (20, 27, 25)), 9)
        return cut(d, ellipsoid(p, (-40, 0, 128), (24, 13, 15)), 4)
    p, faces, mean = poured(shape, ((-46, 48), 74, (70, 222)), 1.32)
    n = normals(p, faces)
    lift, crest = heaped(p, 15.)
    den = ramp(3., -2., ellipsoid(folded(p), (-40, 0, 128), (24, 13, 15))-1.5)
    p = p+n*((lift-3.4)*(1-.85*den))[:, None]
    n = normals(p, faces)
    c, f = cloud_paint(p, n, crest, den)
    x, w, z = p[:, 0], np.abs(p[:, 1]), p[:, 2]
    up, top = ramp(106, 130, z), .85*ramp(166, 190, z)
    arm = .5*ramp(36, 56, w)*ramp(120, 134, z)*ramp(170, 160, z)
    share = {'Body': 1-up, 'Vortex': up*(1-top)*(1-arm), 'Head': up*top*(1-arm)}
    for s, side in SIDES:
        share['Gust'+side] = up*arm*(np.sign(p[:, 1]) == s)
    # Bright only where it looks out between the ribs.
    m.pour(p, c, f, share, faces.tolist())
    ember(m, 'Vortex', (-25, 0, 128), (9.5, 10.5, 11.5), power=1.15, wild=.3, n=44)
    pick = Random(19)
    for i in range(12):
        a = tau*i/12+pick.uniform(-.2, .2)
        q = np.array((-28., 9*cos(a), 128+10*sin(a)))
        arcs(m, 'Vortex', jagged(pick, q, q+np.array((-9-5*pick.random(), 13*cos(a), 14*sin(a))), 6, 1.8), .62, 1.)


RIBS = [(149, 47, 5.2), (138, 45, 4.8), (127, 41, 4.4), (116, 35, 3.8), (106, 28, 3.)]


def ribs(m):
    def shape(p):
        p = folded(p)
        d = None
        for z, wide, r in RIBS:
            bar = chain(p, [(-43, 10, z-5), (-36, .62*wide, z-3), (-14, wide, z+3), (10, .92*wide, z+9), (24, .6*wide, z+13)], [(r*.8, r), (r*.9, r*1.25), (r*.8, r*1.1), (r*.6, r*.8), (1, 1)])
            d = bar if d is None else join(d, bar, 1.2)
        # The breastbone is split. The heart is behind it.
        d = join(d, chain(p, [(-41, 6, 158), (-45, 8, 146), (-46, 13, 130), (-44, 9, 114), (-38, 3, 102)], [(4.6, 5), (4.4, 5), (3.6, 5), (3.6, 4), (3, 3)]), 3)
        d = join(d, chain(p, [(-38, 3, 160), (-32, 20, 164), (-18, 36, 166), (0, 47, 162)], [(6, 6), (6, 7), (6, 7), (4, 5)]), 3)
        d = join(d, tilted(p, (-37, 24, 151), (6.5, 17, 9.5), .2), 3)
        return d

    def charge(p):
        return 1.1*ramp(24, 11, np.hypot(p[:, 1], p[:, 2]-129))*ramp(-20, -36, p[:, 0])+.7*ramp(.62, .74, noise(p, 18.))
    boulder(m, shape, ((-56, 30), 56, (94, 178)), .98, 'Vortex', grain=7.5, seed=31, charge=charge)
    # The spine stands out of the cloud behind.
    for i in range(6):
        z = 104+13*i
        q = np.array((27+3*sin(i*.7), 0, z), float)
        limb(m, [q, q+(13, 0, 7), q+(25-2*i, 0, 22)], [7.5-.4*i, 5, .3], 'Body' if i < 2 else 'Vortex', 'rock', n=16, per=7, seed=i*2.3, flute=.1, charge=.5, tip=WORN)


# ---- The arms.
def arms(m, s, side, a, b, c):
    flip = lambda pts: [np.array(q, float)*(1, s, 1) for q in pts]
    a, b, c = [np.array((q[0], abs(q[1]), q[2])) for q in (a, b, c)]

    def cast(shape, box, step, bone, **more):
        (x0, x1), (y0, y1), (z0, z1) = box
        xs, zs = np.arange(x0, x1, step), np.arange(z0, z1, step)
        ys = np.arange(y0, y1, step)
        q = np.stack(np.meshgrid(xs, ys, zs, indexing='ij'), -1)
        d = shape(q).astype(np.float32)
        if s < 0:
            d, ys = d[:, ::-1], -ys[::-1]
        p, faces = nets(d, xs, ys, zs)
        cloth = smooth(p, neighbors(faces, len(p)), 2), faces, None
        lit = more.get('charge', lambda p: np.zeros(len(p)))
        boulder(m, None, None, None, bone, grain=more['grain'], seed=more['seed']+(s > 0), cloth=cloth,
                charge=lambda p: np.maximum(lit(folded(p)), .8*ramp(.6, .74, noise(p, 16.))))

    # Crags heaped on the shoulder, one over the other.
    def shoulder(p):
        d = tilted(p, a+(2, 7, 12), (25, 20, 13), -.35)
        d = join(d, tilted(p, a+(-4, 18, 2), (23, 11, 13), -.9), 1.4)
        d = join(d, tilted(p, a+(4, 24, -12), (17, 8, 11), -1.15), 1.2)
        d = join(d, chain(p, [a+(-26, 6, 15), a+(-6, 10, 25), a+(18, 9, 20), a+(32, 6, 8)], [6, 8, 7.5, 4]), 3)
        return d
    lo, hi = a+(-34, -18, -28), a+(44, 42, 42)
    cast(shoulder, list(zip(lo, hi)), 1.04, 'Gust'+side, grain=10., seed=41)
    for i, (root, bow, tip, r) in enumerate((((-20, 8, 20), (-30, 16, 34), (-27, 20, 52), 7.5), ((-2, 12, 26), (0, 23, 46), (12, 29, 70), 9.5), ((18, 11, 20), (32, 21, 33), (49, 25, 54), 8),
                                           ((-12, 26, 4), (-16, 40, 9), (-10, 50, 22), 5.5), ((10, 28, -2), (20, 42, 2), (36, 50, 14), 6))):
        limb(m, flip([a+root, a+bow, a+tip]), [r, r*.66, .3], 'Gust'+side, 'rock', n=18, per=9, seed=i*3.1+s, flute=.11, charge=.7, tip=WORN)

    def bent(p, u):
        t = ramp(.62, 1., u)
        return {'Gust'+side: 1-t, 'Brace'+side: t}
    limb(m, flip([a+(0, 2, 4), lerp(a, b, .45)+(4, 3, 0), b+(3, 0, 2), b+(-6, 0, 0)]), [19, 17.5, 15.5, 12], bent, 'cloud', n=44, per=16, seed=3+s, size=11.)

    # A forearm in three sheaths, each half out of the one before, with light between.
    way = (c-b)/np.linalg.norm(c-b)

    def sheath(p):
        d = chain(p, [b+(9, 0, 0), lerp(b, c, .5), c-way*3], [10.5, 12.5, 10])
        for t0, t1, r0, r1 in ((-.12, .24, 14, 18.5), (.2, .56, 13.4, 18), (.52, .86, 12, 15.6)):
            d = np.minimum(d, flared(p, lerp(b, c, t0), lerp(b, c, t1), r1, r0))
        d = join(d, chain(p, [b+(8, 7, 10), lerp(b, c, .4)+(0, 10, 15), c+(6, 7, 11)], [3.4, 4.4, 3]), 2.4)
        return d
    lo, hi = np.minimum(b, c)+(-10, -25, -25), np.maximum(b, c)+(26, 26, 26)
    cast(sheath, list(zip(lo, hi)), 1.0, 'Brace'+side, grain=7.5, seed=51,
         charge=lambda p: 1.1*ramp(3.2, .8, chain(p, [b+(9, 0, 0), lerp(b, c, .5), c-way*3], [10.5, 12.5, 10])))
    for i, (root, bow, tip, r) in enumerate(((b+(8, 3, -2), b+(26, 6, 0), b+(44, 8, 14), 8.5), (b+(2, 8, 10), b+(13, 16, 24), b+(28, 19, 38), 6.5),
                                           (lerp(b, c, .42)+(0, 9, 14), lerp(b, c, .36)+(4, 15, 27), lerp(b, c, .22)+(6, 18, 38), 5.5), (lerp(b, c, .75)+(0, 8, 12), lerp(b, c, .7)+(3, 13, 22), lerp(b, c, .58)+(4, 15, 31), 4.4))):
        limb(m, flip([root, bow, tip]), [r, r*.66, .25], 'Brace'+side, 'rock', n=16, per=8, seed=i*2.7+s, flute=.11, charge=.6, tip=WORN)
    c = c*(1, s, 1)
    hand(m, s, side, c)


def flared(p, a, b, wide, narrow):
    """A cuff of rock, thick at its open end."""
    d = (b-a)/np.linalg.norm(b-a)
    long = np.linalg.norm(b-a)
    t = (p-a)@d
    off = np.linalg.norm(p-a-t[..., None]*d, axis=-1)
    r = lerp(wide, narrow, np.clip(t/long, 0, 1)**.8)
    side = np.maximum(np.maximum(off-r, r-5.5-off), np.maximum(-t, t-long))
    return side


def hand(m, s, side, c):
    digits = [(j, c+np.array((-11, (j-.5)*9, 7 if j < 1 else -4), float)) for j in range(-1, 3)]

    def palm(p):
        d = ellipsoid(p, c+(-4, 0, 1), (16, 18, 10))
        d = join(d, ellipsoid(p, c+(6, 0, 0), (12, 13, 11)), 4)
        for j, q in digits:
            d = join(d, chain(p, [c+(4, (j-.5)*5, 3 if j < 1 else -2), q+(1, 0, 0)], [6, 7]), 2.4)
        return cut(d, ellipsoid(p, c+(-16, 0, 14), (15, 12, 8)), 3)

    def grid(shape, lo, hi, step, bone, grain, seed, charge):
        axes = [np.arange(x, y, step) for x, y in zip(lo, hi)]
        d = shape(np.stack(np.meshgrid(*axes, indexing='ij'), -1)).astype(np.float32)
        p, faces = nets(d, *axes)
        cloth = smooth(p, neighbors(faces, len(p)), 2), faces, None
        boulder(m, None, None, None, bone, grain=grain, seed=seed+(s > 0), charge=charge, cloth=cloth)
    grid(palm, c+(-32, -28, -18), c+(24, 28, 22), .95, 'Palm'+side, 6.5, 61, lambda p: ramp(16, 5, np.linalg.norm(p-c-(-16, 0, 10), axis=1))+.8*ramp(.56, .7, noise(p, 12.)))
    for j, q in digits:
        k, r = q+(-14, j*3, -5), q+(-25, j*5, -1)

        def finger(p):
            # Bone, joint, bone, joint. Each bone is narrow in the middle.
            d = chain(p, [q+(2, 0, 0), lerp(q, k, .55), k], [6.2, 4.7, 5.4])
            d = join(d, ellipsoid(p, k+(0, 0, 1.2), (6.6, 6.8, 6.4)), 1.2)
            d = join(d, chain(p, [k, lerp(k, r, .55), r], [5., 4.1, 4.7]), 1.4)
            d = join(d, ellipsoid(p, r+(0, 0, .6), (5.6, 5.8, 5.6)), 1.)
            for at, w in ((lerp(q, k, .5)+(0, 0, 4.4), 4.2), (lerp(k, r, .55)+(0, 0, 4.), 3.6)):
                d = join(d, tilted(p, at, (4.6, w, 2.2), 0.), .8)
            return d
        lo, hi = np.minimum(q, r)+(-9, -10, -10), np.maximum(q, r)+(10, 10, 12)
        grid(finger, lo, hi, .8, f'Claw{j+1}{side}', 4.4, 71+3*j, lambda p: ramp(7.5, 5, np.linalg.norm(p-k, axis=1))+ramp(6.5, 4.5, np.linalg.norm(p-r, axis=1)))
        limb(m, [r+(2, 0, 0), r+(-9, j*1.2, 3), r+(-15, j*2.2, 13), r+(-13, j*2.8, 27-2*j)], [5.2, 4.8, 3.1, .15], f'Claw{j+1}{side}', 'rock', n=16, per=8, seed=j*1.9+s, flute=.09, charge=.5, tip=PALE)


def ball(m, c):
    """A ball of lightning. What it has caught goes round it."""
    q = np.array((c[0]-24., c[1], c[2]+25.))
    pick = Random(404)
    ember(m, 'Gem', q, (5.2, 5.2, 5.2), power=1.45, wild=.3, n=32)
    for i in range(26):
        z = 1-2*(i+.5)/26
        a = 2.399963*i
        ray = np.array((sqrt1(z)*cos(a), sqrt1(z)*sin(a), z))
        over = np.cross(ray, (0.3, .2, 1.))
        over /= np.linalg.norm(over)
        far = pick.uniform(9.5, 14.5)
        end = q+ray*far+over*pick.uniform(2, 7)
        arcs(m, 'Gem', jagged(pick, q+ray*4, end, 7, 1.5), pick.uniform(.45, .85), pick.uniform(.8, 1.3), 6)
    for i in range(9):
        # A broken hoop of splinters, tipped against the arm.
        a = tau*i/9+pick.uniform(-.16, .16)
        ray = np.array((cos(a), .42*sin(a), .9*sin(a)))
        way = np.array((-sin(a), .42*cos(a), .9*cos(a)))
        far, long = pick.uniform(15., 17.5), pick.uniform(3.2, 7.5)
        limb(m, [q+ray*far-way*long, q+ray*(far+1.2), q+ray*far+way*long], [.3, pick.uniform(1.5, 3.), .3], 'Gem', 'rock', n=8, per=4, seed=i*4.3, flute=.12, charge=.8, tip=WORN)


def sqrt1(z):
    return max(0., 1-z*z)**.5


# ---- The wind that it stands on.
def whirl(m, i, a):
    """A ring of heaped cloud that is wound round itself, and what it carries."""
    bone, wide = 'Whirl'+str(i), 50-8.5*i
    profile = np.array([(.30, 17), (.62, 21), (.90, 17), (1.05, 7), (1.0, -5), (.84, -15), (.62, -23), (.30, -27)], float)
    n, rows = 132-14*i, 30
    t = np.linspace(0, len(profile)-1, rows)
    r, z = np.interp(t, range(len(profile)), profile[:, 0])*wide, np.interp(t, range(len(profile)), profile[:, 1])
    u = np.arange(n)*tau/n
    # Three waves run round it, so that the turning shows.
    wave = 1+.10*np.sin(3*u[None, :]+.07*z[:, None])
    p = np.stack((r[:, None]*wave*np.cos(u), r[:, None]*wave*np.sin(u), np.broadcast_to(z[:, None], (rows, n))), -1).reshape(-1, 3)
    faces = [((k-1)*n+j, k*n+j, k*n+(j+1)%n, (k-1)*n+(j+1)%n) for k in range(1, rows) for j in range(n)]
    out = normals(p, np.array(faces))
    turn = p[:, 2]*.045
    wound = np.stack((p[:, 0]*np.cos(turn)-p[:, 1]*np.sin(turn), p[:, 0]*np.sin(turn)+p[:, 1]*np.cos(turn), p[:, 2]*1.8+9*np.sin(3*np.arctan2(p[:, 1], p[:, 0]))), -1)
    lift, crest = heaped(wound+i*23., 12.-1.2*i)
    p = p+out*(lift-2.4)[:, None]
    n_ = normals(p, np.array(faces))
    c, f = cloud_paint(p, n_, crest, .25+.1*i)
    m.pour(p+a, c, f, {bone: np.ones(len(p))}, faces)
    pick = Random(70+i)
    for j in range(4):
        # Rags of it that trail behind.
        start, far = tau*j/4+.4*i, 1.0+.06*(j % 2)
        path = []
        for k in range(6):
            v = k/5
            b = start-1.75*v
            path.append(a+np.array((cos(b), sin(b), 0))*wide*(far+.36*v**1.4)+np.array((0, 0, (9-7*j % 13)-15*v*(j % 2)+5*sin(3*v+j))))
        limb(m, path, [5.5-.6*i, 8-.9*i, 7-.9*i, 5-.6*i, 2.6, .2], bone, 'cloud', n=20, per=8, seed=i*5+j, size=6.5)
    for j in range(6-i):
        b = tau*(j+pick.random()*.6)/(6-i)
        far = wide*pick.uniform(1.14, 1.42)
        q = a+np.array((cos(b)*far, sin(b)*far, pick.uniform(-16, 14)))
        way = np.array([pick.uniform(-1, 1) for _ in range(3)])
        way /= np.linalg.norm(way)
        size = pick.uniform(3., 7.5)-.5*i
        limb(m, [q-way*size, q-way*size*.3, q+way*size*.5, q+way*size*1.2], [.4*size, .62*size, .5*size, .1], bone, 'rock', n=7, per=3, seed=j*3.7+i, flute=.2, charge=.3)
    for j in range(2):
        b = tau*(.21*i+.5*j)
        ray, over = np.array((cos(b), sin(b), 0)), np.array((-sin(b), cos(b), 0))
        q = a+ray*(wide*1.12)
        arcs(m, bone, jagged(pick, q+over*22+(0, 0, 16), q-over*20-(0, 0, 24)-ray*8, 9, 4.5), 1.1-.12*i, 1.)


def plume(m, q, s, side, j):
    """Cloud that the wind pulls off its back, with a thread of light in it."""
    bone = 'Smoke'+str(j)+side
    b, c = q+np.array((34, 19*s, -10+9*j)), q+np.array((72, 37*s, -30+24*j))
    d, e = q+np.array((106-j*4, 47*s, -44+40*j)), q+np.array((138-j*8, 45*s, -50+54*j))
    limb(m, [q, b, c, d, e], [13, 18, 18, 14, 6], bone, 'cloud', n=36, per=14, seed=j*2.9+s, size=17.)
    pick = Random(j*7+s)
    arcs(m, bone, jagged(pick, b+(0, 13*s, 8), d+(0, 6*s, 4), 9, 5.), 1.15, .95)
    # A rag that comes loose from it.
    limb(m, [c, c+np.array((20, -6*s, 15)), c+np.array((44, -14*s, 22+9*j)), c+np.array((66, -12*s, 34+12*j))], [8, 10, 9, 4], bone, 'cloud', n=24, per=9, seed=j+s*3.3, size=10.)


def pour(m, p, color, finish, share, faces, alpha=None):
    first = Cast.pour(m, p, color, finish, share, faces, alpha)
    m.roles[first:] = ['Rock' if hard > ROCK else 'Skin' for hard in finish[:, 1].tolist()]
    return first


def coat(m, data, color):
    """M_Squall tells rock from cloud by the metal, which no named finish of either has."""
    hard = np.asarray(m.finish, np.float32)[:, 1].copy()
    coat_mesh(data, color, m.colors, m.finish, m.roles, m.cuts)
    layer = data.uv_layers['Finish'].data
    packed = vectors(layer, 'uv', 2)
    # FBX flips V. See write_uvs() in varnish.py.
    packed[:, 1] = 1-hard[vectors(data.loops, 'vertex_index', 1, np.int32).ravel()]
    layer.foreach_set('uv', packed.ravel())


def storm(m):
    p, chest, neck = V((4, 0, 99)), V((-10, 0, 136)), V((-25, 0, 160))
    root = m.bone('Body', p, chest, 'Root')
    bow = m.bone('Vortex', chest, (-17, 0, 165), root)
    skull_ = m.bone('Head', neck, neck+V((-4, 0, 36)), bow)
    m.bone('Jaw', neck+V((0, 0, 2)), neck+V((-34, 0, -24)), skull_)
    # The figure is made by the registry. It takes on the ways of a casting.
    m.pour, m.coat = partial(pour, m), partial(coat, m)
    for i in range(4):
        a = p+V((i*7, 0, -23*i))
        m.pivot('Whirl'+str(i), a, root)
        whirl(m, i, np.array(a))
    trunk(m)
    ribs(m)
    head(m)
    for s, side in SIDES:
        a = chest+V((0, s*44, 7))
        b = a+V((11, s*19, -41))
        c = b+V((-63, s*5, 6))
        arm = m.bone('Gust'+side, a, b, bow)
        elbow = m.bone('Brace'+side, b, c, arm)
        palm = m.bone('Palm'+side, c, c+FRONT*32, elbow)
        for j in range(-1, 3):
            m.pivot('Claw'+str(j+1)+side, c+V((-11, (j-.5)*9, 7 if j < 1 else -4)), palm)
        if s < 0:
            m.pivot('Channel', c, palm)
            gem = m.pivot('Gem', c+V((-24, 0, 25)), palm)
            m.pivot('Impact', c+V((-24, 0, 25)), gem)
            ball(m, np.array(c))
        arms(m, s, side, np.array(a), np.array(b), np.array(c))
        for j in range(4):
            q = chest+V((7-j*4, s*24, j*3))
            m.pivot('Smoke'+str(j)+side, q, bow)
            plume(m, np.array(q), s, side, j)
