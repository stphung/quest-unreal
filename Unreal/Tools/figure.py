"""Shared sculpting kit for the heroes. X forward, Y left and Z up in cm.

Every surface is a sampled patch with its own paint. The head profile, the
clothes and each lock of hair use the same few interpolators, so a hero is a
set of measurements rather than a separate modelling program.
"""
from functools import lru_cache
from math import cos, exp, pi, sin, sqrt, tau

from mathutils import Vector as V, noise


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
CLOTH, SKIN, HAIR, EYE, LIP, HIDE, SEAM, SCAR, IRIS_WET, GILT = range(10)
FINISHES = [(.89, 0, .05, .13, .65), (.62, 0, .075, .20, .06),
            (.74, 0, .05, .19, .28), (.26, 0, .09, .44, .01),
            (.49, 0, .06, .26, .08), (.68, 0, .04, .21, .55),
            (.94, 0, .03, .12, .64), (.64, 0, .07, .18, .10),
            (.52, 0, .13, .16, .01), (.40, .45, .10, .40, .12)]
TORSO, ARM_R, ARM_L, HAND_R, HAND_L, HEAD, NECK = range(7)
ELBOW_R, ELBOW_L, REAR, LEAD, SHOE_R, SHOE_L, TAIL = range(7, 14)
# Hair down the back follows its own bones. A lock on the chest rides both.
MANE, FORE = 14, 15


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
