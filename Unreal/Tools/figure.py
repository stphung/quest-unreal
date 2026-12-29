"""Shared sculpting kit for the heroes. X forward, Y left and Z up in cm.

Every surface is a sampled patch with its own paint. The head profile, the
clothes and each lock of hair use the same few interpolators, so a hero is a
set of measurements rather than a separate modelling program.
"""
from functools import lru_cache
from math import cos, exp, pi, sin, sqrt, tau
from random import Random

from mathutils import Vector as V, noise

from fabrics import Fabric, FINISH, TROUSERS


def clamp(x):
    return min(max(x, 0.), 1.)


def smooth(lo, hi, x):
    t = clamp((x-lo)/(hi-lo))
    return t*t*(3-2*t)


def bell(x, center, width):
    return exp(-((x-center)/width)**2)


def lerp(a, b, t):
    return a + t*(b-a)


@lru_cache(maxsize=None)
def rgb(value):
    return V(tuple(((value >> i & 255)/255)**2.2 for i in (16, 8, 0)))


def mix(a, b, weight):
    return a.lerp(b, clamp(weight))


def cubic(values, t):
    x = clamp(t)*(len(values)-1)
    i = min(int(x), len(values)-2)
    a, b = values[max(i-1, 0)], values[i]
    c, d = values[i+1], values[min(i+2, len(values)-1)]
    x -= i
    return b + .5*x*((c-a) + x*((2*a-5*b+4*c-d) + x*(-a+3*b-3*c+d)))


def through(rows, x):
    """Interpolate non-uniform sculpt rings with monotone Hermite tangents."""
    i = 0
    while i < len(rows)-2 and x > rows[i+1][0]:
        i += 1
    a, b = rows[i:i+2]
    step = b[0]-a[0]
    t = clamp((x-a[0])/step)

    def tangent(k, j):
        if k == 0 or k == len(rows)-1:
            return 0
        l, m, r = rows[k-1:k+2]
        u, v = (m[j]-l[j])/(m[0]-l[0]), (r[j]-m[j])/(r[0]-m[0])
        return 0 if u*v <= 0 else 2*u*v/(u+v)

    return tuple(a[j]+(b[j]-a[j])*t*t*(3-2*t) +
                 step*t*(1-t)*((1-t)*tangent(i, j)-t*tangent(i+1, j))
                 for j in range(1, len(a)))


# Packed finish: roughness, metal, ambient lift, specular, surface wear.
CLOTH, SKIN, HAIR, EYE, LIP, HIDE, SEAM, SCAR, IRIS_WET, GILT, LOCK = range(11)
FINISHES = [(.89, 0, .05, .13, .65), (.62, 0, .075, .20, .06),
            (.74, 0, .05, .19, .28), (.26, 0, .09, .44, .01),
            (.49, 0, .06, .26, .08), (.68, 0, .04, .21, .55),
            (.94, 0, .03, .12, .64), (.64, 0, .07, .18, .10),
            (.52, 0, .13, .16, .01), (.40, .45, .10, .40, .12),
            (.62, 0, .05, .22, .03)]
# A sampled patch has one finish. Keep the authored specular level
# and alpha on locks, lashes and wet eyes.
SHIRT = Fabric("MilledWool")
DYE_ALPHA = [1.] * len(FINISHES)
for _part, _role in ((CLOTH, SHIRT.name), (SKIN, "Skin"), (LIP, "Skin"), (SCAR, "Skin"),
                     (HIDE, "Leather"), (SEAM, Fabric("Braid").name), (GILT, "Gold")):
    _layer, _width, _rough, _metal = FINISH[_role]
    _old = FINISHES[_part]
    DYE_ALPHA[_part] = _layer / 255.
    FINISHES[_part] = (_rough if _part in (CLOTH, SEAM, HIDE, GILT) else _old[0], _metal,
                       0. if _part == GILT else _old[2], -_width, _old[4])

TORSO, ARM_R, ARM_L, HAND_R, HAND_L, HEAD, NECK = range(7)
ELBOW_R, ELBOW_L, REAR, LEAD, SHOE_R, SHOE_L, TAIL = range(7, 14)
# Hair down the back follows its own bones. A lock on the chest rides both.
MANE, FORE = 14, 15


def cloth_pattern(bones):
    """One rigid change of coordinates per cut. The cloth ends at the elbow.
    Give each leg a continuous warp from hip to ankle, even across the knee.
    """
    at = {key: V(head) for key, head, _, _ in bones}
    frames = {}
    for zone, start, joint, end in (
            (ARM_R, 'SwordArm', 'Forearm', 'Forearm'), (ARM_L, 'GuardArm', 'GuardForearm', 'GuardForearm'),
            (REAR, 'RearThigh', 'RearCalf', 'RearFoot'), (LEAD, 'LeadThigh', 'LeadCalf', 'LeadFoot')):
        warp = (at[start] - at[end]).normalized()
        across = warp.cross(V((1, 0, 0))).normalized()
        frames[zone] = at[joint], across.cross(warp), across, warp

    def sample(point, zone):
        if zone == TORSO:
            belt = (point.z - at['Pelvis'].z) / 7.
            return point, SHIRT.width, SHIRT.roughness - .028 * exp(-belt * belt)
        origin, front, across, warp = frames[zone]
        p = point - origin
        z = p.dot(warp)
        fabric = TROUSERS if zone in (REAR, LEAD) else SHIRT
        rub = exp(-.011 * z * z)
        return (p.dot(front), p.dot(across), z), fabric.width, fabric.roughness - .04 * rub

    return sample


class Sculpt:
    def __init__(self, name):
        self.name = name
        self.vertices, self.faces, self.dyes = [], [], []
        self.regions, self.finishes, self.locks = [], [], []
        self.expression, self.leans = [], {}

    def patch(self, columns, rows, sample, finish, region=HEAD, *, loop=False, reverse=False, hair=False, control=None):
        """Sample a surface. The sample returns a coordinate and linear color.

        A third value leans the normal toward another direction by a weight.
        """
        stride = columns if loop else columns+1
        start = len(self.vertices)
        for j in range(rows+1):
            for i in range(stride):
                point, tint, *lean = sample(i/columns, j/rows)
                if lean:
                    self.leans[len(self.vertices)] = lean[0]
                self.vertices.append(point)
                self.dyes.extend((*tint, 1.))
                self.regions.append(region)
                self.finishes.append(finish)
                self.locks.append(int(hair))
                self.expression.append(control(i/columns, j/rows) if control else (0., 0.))
                if j and i < columns:
                    a = start+(j-1)*stride+i
                    b = start+(j-1)*stride+(i+1) % stride
                    self.faces.append((a, b, b+stride, a+stride))
        if loop:
            self.faces.append(tuple(reversed(range(start, start+stride))))
            self.faces.append(tuple(range(len(self.vertices)-stride, len(self.vertices))))
        if reverse:
            count = rows*columns+(2 if loop else 0)
            self.faces[-count:] = [f[::-1] for f in self.faces[-count:]]

    def create(self, new_mesh):
        obj = new_mesh(self.name, self.vertices, self.faces)
        m = obj.data
        colors = m.color_attributes.new(name='Dye', type='FLOAT_COLOR', domain='POINT')
        m.color_attributes.active_color = colors
        # Parts from the company tailor join after the head is sculpted.
        # Pack every finish here, once both kinds of mesh are present.
        self.dyes[3::4] = [DYE_ALPHA[part] for part in self.finishes]
        colors.data.foreach_set('color', self.dyes)
        for name, values in (('part_index', self.regions), ('finish_index', self.finishes),
                             ('hair_region', self.locks)):
            m.attributes.new(name, 'INT', 'POINT').data.foreach_set('value', values)
        if self.leans:
            # Paint carries the small forms of a face. Unreal imports these.
            normals = [V(n.vector) for n in m.vertex_normals]
            for i, (toward, weight) in self.leans.items():
                normals[i] = normals[i].lerp(toward, weight).normalized()
            m.normals_split_custom_set_from_vertices(normals)
        return obj


def sleeve(m, start, end, bulges, zone, finish, low, high, rows=26, crease=1.):
    """A limb or cuff turned about its own axis, with folds in the cloth."""
    origin, tip = V(start), V(end)
    tangent = (tip-origin).normalized()
    front = V((0, 1, 0)).cross(tangent).normalized()
    out = tangent.cross(front)

    def fabric(u, v):
        p = origin.lerp(tip, v)
        a = tau*u
        w, h = through(bulges, v)
        fold = sin(8.4*pi*v-1.55*sin(a+v)+.88*sin(a*3))
        fold *= (.31+.61*bell(v, .74, .15)+.36*bell(v, .11, .12))*crease
        ridge = (sin(a*5+v*2.9)+.51*cos(3*a-.56*v))*crease
        r = .92*fold+.42*ridge
        tint = mix(rgb(low), rgb(high), .41+.27*fold+.15*ridge+.09*cos(a))
        return p+front*((w+r)*cos(a))+out*((h+r)*sin(a)), tint
    m.patch(29, rows, fabric, finish, zone, loop=True)


# ---------------------------------------------------------------- hair
# Locks of hair the way anime draws them, shared by both heroes.
#
# A lock is a flat ribbon with a sharp tip. Most of it is plain colour. A crisp
# shadow runs down one edge, a few thin lines start and stop along it, and the
# shine is a row of slim slivers instead of a stripe. Narrower riders lie on a
# lock and leave it near the end, so one lock closes in several tips.
#
# Lines sit on columns of the mesh. They stay sharp along any curve and need no
# texture, so ray-traced light sees the same hair as the camera.

class Dye:
    """Five tones from the deepest overlap to the shine."""
    STOPS = (0., .32, .62, .84, 1.)

    def __init__(self, *tones):
        self.tones = [rgb(tone) for tone in tones]

    def at(self, level):
        level = clamp(level)
        i = next(i for i in range(4) if level <= self.STOPS[i+1])
        return mix(self.tones[i], self.tones[i+1], (level-self.STOPS[i])/(self.STOPS[i+1]-self.STOPS[i]))


def taper(v, start):
    """Full width, then a curve that closes in a sharp point."""
    t = clamp((v-start)/(1-start))
    return max(0., 1-t**1.65)


def tress(m, spot, thick, seed, dye, *, outer=40, steps=64, region=HEAD, lines=5, riders=0, point=.55,
          tone=0., hook=0., shine=None, inner=0., lean=.55, root=.10, neck=.62):
    """Build one lock on a guide.

    The spot function gives a point and its outward direction, across from -1
    to 1 and along from 0 to 1. Leave the guide at full width at its end,
    because the tip is cut here. Shine is the height of the ring of light, or
    how far along the lock it sits when below one. Inner hair lies in shadow
    behind the rest. The neck is how much of its width a lock has at the root.
    """
    rng = Random(round(seed*1000)+17)
    side = rng.choice((-1, 1))
    under = 4
    count = outer+under

    across = [0.]*count
    for i in range(outer+1):
        x = 2*i/outer-1
        across[i] = lerp(x, sin(pi/2*x), .5)
    for i in range(1, under):
        across[outer+i] = 1-2*i/under

    @lru_cache(maxsize=None)
    def open_spot(c, v):
        return spot(c, clamp(v))

    # Where the hair passes through the ring of light, and how far each row
    # of the mesh stands from it.
    walk = [open_spot(0., k/96)[0] for k in range(97)]
    far = [0.]
    for a, b in zip(walk, walk[1:]):
        far.append(far[-1]+(b-a).length)
    ring = None
    if shine is not None and shine < 1:
        ring = shine*far[-1]
    elif shine is not None:
        high = max(range(97), key=lambda k: walk[k].z)
        if walk[high].z >= shine-.2:
            ring = next((far[k] for k in range(high, 97) if walk[k].z <= shine), None)

    def distance(v):
        x = clamp(v)*96
        k = min(95, int(x))
        return lerp(far[k], far[k+1], x-k)

    # Spend more rows on the shine and the tip.
    load, total = [0.], 0.
    for k in range(192):
        v = (k+.5)/192
        total += 1.+(2.2*exp(-((distance(v)-ring)/2.4)**2) if ring is not None else 0.)+1.2*smooth(.80, .97, v)+.8*smooth(.10, .0, v)
        load.append(total)
    levels, k = [], 0
    for j in range(steps+1):
        want = total*j/steps
        while k < 191 and load[k+1] < want:
            k += 1
        levels.append(clamp((k+(want-load[k])/(load[k+1]-load[k]))/192))

    # Dark lines gather at the root and tip. Some have a light stroke beside.
    marks = []
    for n in range(lines):
        lane = round(lerp(3, outer-3, (n+.5+rng.uniform(-.34, .34))/lines))
        kind = rng.random()
        if kind < .42:
            a, b = -.1, rng.uniform(.22, .58)
        elif kind < .80:
            a, b = rng.uniform(.38, .72), 1.1
        else:
            a = rng.uniform(.18, .5)
            b = a+rng.uniform(.16, .36)
        marks.append((lane, a, b, rng.uniform(.55, 1.), rng.uniform(.9, 1.9)*outer/40))
    crease = rng.uniform(.18, .42)*-side
    phase = rng.uniform(0, 6.28)
    fine = [rng.uniform(-1, 1) for _ in range(outer+1)]
    whole = rng.uniform(-.05, .05)

    # The shine is a row of slivers, each at its own height. Some are missing.
    slivers, i = [], 2
    while ring is not None and i < outer-2:
        broad = rng.choice((1.1, 1.5, 2.1, 2.9))*outer/40
        if rng.random() < .68:
            slivers.append((i+broad, broad, ring+rng.uniform(-1., 1.1), rng.uniform(.9, 2.3)))
        i += round(2*broad+rng.choice((0, 0, 1, 2))*outer/40)

    def shape(v):
        return taper(v, point)*lerp(max(.004, neck), 1., smooth(0., root, v)**.8)

    def body(c):
        """The section of the outer face: flat, with one soft ridge."""
        return max(0., 1-abs(c)**2.6)**.62*(1.+.22*c*side)

    (pa, na), (pb, _), (pc, _) = open_spot(0., .42), open_spot(.3, .42), open_spot(0., .46)
    reverse = (pb-pa).cross(pc-pa).dot(na) < 0

    def bend(v):
        return hook*smooth(.55, 1., v)**1.5

    def surface(u, v):
        i = round(u*count) % count
        v = levels[round(v*steps)]
        c = across[i]
        full = shape(v)
        p, n = open_spot(c*full+bend(v), v)
        depth = thick(v)*(.25+.75*full**.7)
        if i > outer:
            return p-n*(depth*.30*(1-c*c)), dye.at(.20+.15*inner), (n*-1, 0.)
        dark = light = 0.
        for lane, a, b, weight, wide in marks:
            reach = wide*(.35+.65*smooth(a, a+.10, v)*smooth(b, b-.16, v))
            near = clamp(1.25-abs(i-lane)/max(.6, reach))
            here = weight*near*smooth(a, a+.05, v)*smooth(b, b-.10, v)
            dark = max(dark, min(1., here))
            light = max(light, weight*clamp(1.2-abs(i-lane-2.2*wide*side)/max(.7, reach))*smooth(a+.03, a+.12, v)*smooth(b-.02, b-.16, v))
        groove = exp(-((c-crease)/.09)**2)*smooth(.02, .16, v)*smooth(1., .8, v)
        rise = body(c)*(1-.22*groove-.12*dark)-.22*abs(c)**4
        edge = .52+.24*sin(2.7*v*pi*.6+phase)+.07*sin(9.*v+2*phase)
        shadow = smooth(edge-.07, edge+.07, c*side)
        level = .63+whole+tone+.035*fine[i]
        level -= .20*shadow+.44*dark+.12*groove
        level += .15*light+.07*smooth(.2, -.7, c*side)
        level -= .26*smooth(.86, 1., abs(c))
        level -= .30*smooth(.09, 0., v)+.13*smooth(.72, 1., v)
        level = lerp(level, .26+.25*(level-.5), inner)
        tint = dye.at(level)
        if slivers:
            s = distance(v)
            glint = 0.
            for lane, broad, at, tall in slivers:
                q = 1-abs(i-lane)/broad-abs(s-at)/tall
                glint = max(glint, smooth(0., .30, q))
            glint *= .8*(1-.8*dark)*(1-inner)*smooth(1., .86, abs(c))
            tint = mix(tint, dye.tones[4], glint)
        weight = lean*(1-abs(c)**3)
        return p+n*(depth*rise), tint, (n, weight)

    m.patch(count, steps, surface, LOCK, region, loop=True, reverse=reverse, hair=True)

    # Riders share the guide. They leave the lock where it narrows.
    for r in range(riders):
        lane = lerp(-1, 1, (r+.5)/riders)*.55+rng.uniform(-.12, .12)
        half = rng.uniform(.17, .31) if rng.random() < .68 else rng.uniform(.05, .09)
        begin = rng.uniform(.06, .34)
        close = rng.uniform(.84, 1.)
        stray = rng.uniform(.04, .22)*(1 if lane > 0 else -1)
        lift = rng.uniform(.75, 1.05)

        def ride(c, v, lane=lane, half=half, begin=begin, close=close, stray=stray, lift=lift):
            along = lerp(begin, close, v)
            # Follow the lock while it is whole, then swing clear of it.
            x = lane+stray*smooth(.45, 1., v)+c*half
            p, n = open_spot(x+bend(along)*.8, along)
            ends = smooth(0., .16, v)*smooth(1.04, .72, v)
            over = thick(along)*(.25+.75*shape(along)**.7)*body(clamp(abs(lane))*.9)
            # The root starts as a point under the surface of its lock.
            return p+n*(over*lift*lerp(.45, 1., ends)-.10-.45*smooth(.14, 0., v)), n

        glow = shine
        if shine is not None and shine < 1:
            glow = (shine-begin)/(close-begin)
            glow = glow if .05 < glow < .9 else None
        tress(m, ride, lambda v, begin=begin, close=close: thick(lerp(begin, close, v))*.46, seed*1.7+3.1*r+.37, dye,
              outer=max(8, round(outer*(.42 if half > .1 else .2))), steps=max(18, round(steps*.72)), region=region,
              lines=2 if half > .1 else 0, point=.42, tone=tone+rng.uniform(-.03, .07), hook=hook*.5+stray*.6,
              shine=glow, inner=inner, lean=lean, root=.34, neck=0.)


def ribbon(path, widths, facing, *, bow=.16):
    """Guide a free lock along a curve. Its flat side follows the facing."""
    guide = [V(p) for p in path]
    # The last width used to close the tip. The lock now does that itself.
    sizes = [V((w, 0., 0.)) for w in (*widths[:-1], max(widths[-1], .72*widths[-2]))]
    faces = [V(f).normalized() for f in facing]

    @lru_cache(maxsize=None)
    def frame(v):
        along = (cubic(guide, min(1., v+.004))-cubic(guide, max(0., v-.004))).normalized()
        out = cubic(faces, v)
        side = along.cross(out).normalized()
        return cubic(guide, v), side, side.cross(along).normalized(), max(.03, cubic(sizes, v).x)

    def spot(c, v):
        p, side, n, w = frame(v)
        return p+side*(c*w)-n*(bow*w*c*c), (n+side*(.35*c)).normalized()
    return spot, lambda v: frame(v)[3]
