"""Aspen's editable sculpt. Loaded by sculpt.py, X forward and Z up in cm.

Her proportions come from a study of adult anime heroines in drawings, open
3D models and body surveys. The head is written as measured sections, as
fractions of chin to crown, so each row can be checked against the study.
"""
from functools import lru_cache
from math import acos, asin, atan2, copysign, cos, exp, pi, sin, sqrt, tau

from mathutils import Vector as V, noise

from figure import *

# ---------------------------------------------------------------- head
# The chin, the height to the crown, half the widest part of the face and the
# forehead at the brow, which every depth below is measured from.
CHIN, TALL, WIDE, BROW = 195., 32., 11.05, 24.3


def at(h):
    return CHIN+TALL*h


# Height. Half width of the face. The midline without nose or lips. How far
# the skin has fallen back at 25, 50, 75 and 90 percent of the half width.
# The widest point, which draws the jaw line, and the rear.
#
# The outline leans in evenly from the temples and turns below the mouth to a
# small chin. From the side the lips stand under the brow and the chin sits
# seven percent behind them. The front is a shallow keel and never a flat
# mask, so the far cheek keeps its line in a three-quarter view.
SKULL = (
    (0., .035, -.122, .001, .004, .009, .014, -.150, -.185),
    (.006, .100, -.100, .002, .007, .017, .030, -.170, -.225),
    (.02, .190, -.082, .004, .013, .034, .062, -.205, -.290),
    (.05, .332, -.068, .006, .021, .050, .090, -.268, -.375),
    (.08, .444, -.055, .008, .028, .063, .108, -.318, -.440),
    (.12, .580, -.038, .011, .038, .079, .130, -.362, -.505),
    (.16, .680, -.020, .014, .047, .092, .148, -.395, -.560),
    (.20, .755, -.007, .018, .053, .102, .160, -.425, -.610),
    (.25, .815, -.002, .020, .055, .106, .164, -.445, -.665),
    (.30, .858, -.006, .020, .051, .101, .158, -.455, -.710),
    (.36, .905, -.014, .019, .048, .096, .150, -.460, -.760),
    (.43, .952, -.020, .018, .044, .089, .143, -.462, -.812),
    (.50, .984, -.012, .012, .036, .080, .137, -.462, -.845),
    (.56, 1.000, .000, .008, .030, .074, .133, -.460, -.862),
    (.65, 1.003, .002, .007, .029, .074, .133, -.455, -.868),
    (.74, .975, -.019, .008, .032, .079, .139, -.450, -.855),
    (.81, .905, -.055, .009, .036, .087, .147, -.446, -.820),
    (.87, .800, -.108, .010, .039, .090, .146, -.440, -.765),
    (.92, .665, -.172, .009, .035, .081, .132, -.432, -.685),
    (.96, .490, -.245, .007, .026, .061, .100, -.425, -.600),
    (.985, .300, -.318, .004, .016, .037, .060, -.420, -.520),
    (1., .040, -.405, .000, .002, .005, .008, -.420, -.437))
MOUTH, BASE = at(.166), at(.25)
# How far the nose stands out, its ridge and its wings, all in centimeters.
NOSE = ((202.7, 0., .60, 0.), (203.1, .20, .62, .03), (203.5, .78, .74, .12), (204., 1.52, .84, .20),
        (204.5, 1.90, .86, .18), (205., 1.80, .84, .08), (205.8, 1.32, .82, 0.), (206.9, .76, .86, 0.),
        (208.2, .30, 1.0, 0.), (209.8, .06, 1.3, 0.), (211., 0., 1.6, 0.))
# The tear duct and outer corner, then the iris. The outer corner rides
# higher and the upper lid covers a fifth of the iris: adult, calm, awake.
EYE_IN, EYE_OUT = (2.70, 208.05), (8.62, 208.95)
IRIS = (5.55, 208.98, 1.64, 1.88)
KNOTS = tuple(asin(s) for s in (0., .25, .5, .75, .9, 1.))


@lru_cache(maxsize=65536)
def section(z):
    row = through(SKULL, clamp((z-CHIN)/TALL))
    front = BROW+TALL*row[1]
    falls = (0., *(TALL*f for f in row[2:6]), front-BROW-TALL*row[6])
    # Monotone slopes across the face, by angle so it closes smoothly.
    rise = [(falls[i+1]-falls[i])/(KNOTS[i+1]-KNOTS[i]) for i in range(5)]
    slope = [0.]+[2*a*b/(a+b) if a*b > 0 else 0. for a, b in zip(rise, rise[1:])]+[rise[-1]]
    return WIDE*row[0], front, falls, slope, BROW+TALL*row[6], BROW+TALL*row[7], through(NOSE, z)


def plane(y, z):
    """The face without its features."""
    width, front, falls, slope, *_ = section(z)
    a = asin(clamp(abs(y)/width))
    i = min(4, next(i for i in range(5) if a <= KNOTS[i+1] or i == 4))
    step = KNOTS[i+1]-KNOTS[i]
    t = (a-KNOTS[i])/step
    return front-(falls[i]*(1+2*t)*(1-t)**2+falls[i+1]*t*t*(3-2*t) +
                  step*t*(1-t)*((1-t)*slope[i]-t*slope[i+1]))


def lids(t):
    """Lower and upper rims of the eye, by distance from the tear duct."""
    c = clamp(t)
    y, line = lerp(EYE_IN[0], EYE_OUT[0], t), lerp(EYE_IN[1], EYE_OUT[1], t)
    return y, line-1.20*sin(pi*c**1.10)**.80, line+1.82*sin(pi*c**.93)**.60


def lid_width(t, upper):
    """How far the lid rolls out before it lands on the cheek or brow."""
    return .05+(1.45 if upper else 1.05)*sin(pi*clamp(t))**.42


def inside_eye(u, z):
    """One within the opening, ending just before the lid lands."""
    t = clamp((u-EYE_IN[0])/(EYE_OUT[0]-EYE_IN[0]))
    _, low, high = lids(t)
    d = max((low-z)/lid_width(t, False), (z-high)/lid_width(t, True), (EYE_IN[0]-u)/.75, (u-EYE_OUT[0])/.85)
    return smooth(.94, .60, d)


def globe(u, z):
    """The front of the eye. The outer corner wraps two centimeters back."""
    t = (u-EYE_IN[0])/(EYE_OUT[0]-EYE_IN[0])
    return lerp(22.15, 20.05, t)+.36*sin(pi*clamp(t))-.035*(z-208.7)**2


def lip_line(y):
    return MOUTH+.045*y*y*exp(-(y/3.4)**4)-.07*bell(y, 0, .6)


def skin(y, z):
    """The face without its eye sockets, so the lids land flush on it."""
    u = abs(y)
    width, *_, (bridge, ridge, wing) = section(z)
    x = plane(y, z)
    if u >= width or z < CHIN+.2 or z > 219.:
        return x
    lift = (.26*bell(u, 5.4, 3.4)*bell(z, 213., 1.4)       # brow
            - .74*bell(u, 2.9, 1.35)*bell(z, 208.5, 1.8)   # beside the bridge
            - .30*bell(u, 6., 3.)*bell(z, 211.4, 1.1)      # under the brow
            + .20*bell(u, 6.7, 2.4)*bell(z, 205.3, 1.8))   # cheekbone
    if 202.7 < z < 211.:
        lift += bridge*bell(u, 0., ridge)+wing*bell(u, 1.08, .46)
    if CHIN+1.5 < z < BASE:
        m = z-lip_line(y)
        lips = exp(-(u/2.5)**4)
        lift += (.20*bell(m, .42, .40)*(1-.14*bell(u, 0., .4))+.25*bell(m, -.56, .50)-.13*bell(m, 0., .13))*lips
        lift -= .07*bell(m, -1.5, .5)*bell(u, 0., 1.9)+.04*bell(u, 0., .4)*bell(z, 201.9, .6)
    lift += .10*bell(z, at(.045), 1.)*bell(u, 0., 1.5)
    return x+lift*smooth(.998, .88, u/width)*smooth(CHIN+.2, CHIN+1.2, z)


def face(y, z):
    return skin(y, z)-1.7*inside_eye(abs(y), z)


FAIR, FLUSH, ROSE = 0xffcba8, 0xe9a488, 0xf08c78


def turned(y, z):
    """How far a point of the face looks forward, for the paint."""
    return max(0., 1-(y/section(z)[0])**2)**.3


def complexion(y, z, front):
    u = abs(y)
    tone = mix(rgb(FLUSH), rgb(FAIR), .42+.62*front)
    tone = mix(tone, rgb(0xf0b59b), .36*bell(u, 5., 3.4)*bell(z, 211.3, 1.1))
    tone = mix(tone, rgb(0xffdcc0), .45*bell(u, 5.6, 2.8)*bell(z, 206.4, 1.3))
    tone = mix(tone, rgb(ROSE), .42*bell(u, 6.7, 2.2)*bell(z, 204.6, 1.35))
    tone = mix(tone, rgb(0xf5a692), .30*bell(u, 0., .85)*bell(z, 204.5, .6))
    # One small shadow under the tip draws the nose from the front.
    tone = mix(tone, rgb(0xc9806c), .62*bell(u, 0., .62)*bell(z, 203.25, .26))
    if CHIN+1.5 < z < BASE:
        m = z-lip_line(y)
        k = max(.30, 1-.62*(u/2.75)**2)
        edge = exp(-(u/2.62)**8)
        tone = mix(tone, rgb(0xcc6763), .86*edge*smooth(.86-.18*bell(u, 0., .35), .52, m/k)*smooth(-.02, .10, m))
        tone = mix(tone, rgb(0xe5857d), .90*edge*smooth(-1.14, -.76, m/k)*smooth(.02, -.10, m))
        tone = mix(tone, rgb(0xffc6b8), .60*bell(u, .2, .8)*bell(m, -.52, .17))
        tone = mix(tone, rgb(0x702c33), (.45+.55*bell(u, 0., 1.5))*exp(-(u/2.85)**8)*bell(m, 0., .095))
        tone = mix(tone, rgb(0xd9917c), .42*bell(m, -1.5, .30)*bell(u, 0., 1.4))
    # The jaw turns under in one soft step, and the bangs shade the brow.
    tone = mix(tone, rgb(0xdf9a84), .45*smooth(.55, 1.02, u/section(z)[0])*smooth(at(.24), at(.06), z))
    tone = mix(tone, rgb(0xdb9c85), .50*smooth(214.6, 218.4, z))
    return tone*(1.+.02*noise.noise(V((y*.5, z*.45, 1.7))))


def calm(p, weight):
    """Lean the light toward a plain egg, as cel artists edit normals."""
    n = V(((p.x-8.5)/250, p.y/175, (p.z-210.)/400)).normalized()
    return n, weight


def portrait(m):
    def skull(u, v):
        z = at(through(((0., 0.), (.05, .010), (.12, .048), (.30, .165), (.46, .275), (.72, .47), (.86, .63), (1., 1.)), v)[0])
        a = (u-.5)*2
        # Spend most of the edge loops around the mouth and eyes.
        a = a*(1.20+1.05*a*a+(pi-2.25)*a**8)
        width, front, _, _, side, rear, _ = section(z)
        if abs(a) > pi/2:
            b = abs(a)-pi/2
            p = V((side-(side-rear)*sin(b), width*cos(b)*(1 if a > 0 else -1), z))
            return p, mix(complexion(p.y, z, 0.), rgb(0xd58f78), smooth(0., .5, b))
        y = width*sin(a)
        p = V((face(y, z), y, z))
        return p, complexion(y, z, cos(a)**.6), calm(p, .62*smooth(1.35, .9, abs(a)))

    m.patch(190, 180, skull, SKIN, loop=True)
    for s in (-1, 1):
        eye(m, s)
        ear(m, s)
        brow(m, s)


def eye(m, sign):
    """A lidded almond under one tapered lash."""
    yc, zc, ry, rz = IRIS

    def white(u, v):
        y, low, high = lids(u)
        z = lerp(low-.10, high+.10, v)
        a, b = (y-yc)/ry, (z-zc)/rz
        r = sqrt(a*a+b*b)
        tint = mix(rgb(0xe6d3d2), rgb(0xfff8f2), 1.3*sin(pi*clamp(u))*(1-.3*v))
        tint = mix(tint, rgb(0x8d7f9e), .78*smooth(high-.95, high-.05, z))
        if r < 1.12:
            # Dark at the lid, bright toward the lower rim, with a deep edge.
            iris = mix(rgb(0x5f95f2), rgb(0x24308f), smooth(-.70, .45, b))
            iris = mix(iris, rgb(0xaee0ff), .85*bell(b, -.60, .30)*smooth(1., .45, abs(a)))
            iris *= 1.+.09*sin(26*atan2(b, a)+.6)*smooth(.35, .6, r)
            iris = mix(iris, rgb(0x14133e), smooth(.77, .95, r))
            iris = mix(iris, rgb(0x0f0d2b), smooth(1.12, .88, sqrt((a/.42)**2+((b+.02)/.46)**2)))
            iris = mix(iris, rgb(0x17143f), .80*smooth(.22, .72, b))
            tint = mix(tint, iris, smooth(1.07, .97, r))
        side = -1 if sign > 0 else 1
        glint = smooth(1.12, .74, sqrt(((a+side*.36)/.27)**2+((b-.26)/.25)**2))
        spark = smooth(1.15, .6, sqrt(((a-side*.36)/.14)**2+((b+.48)/.13)**2))
        tint = mix(tint, V((1.05, 1.02, 1.)), glint)
        tint = mix(tint, rgb(0xe6f3ff), .8*spark)
        return V((globe(y, z), sign*y, z)), tint

    def gaze(u, v):
        arc = sin(pi*clamp(u))**.6
        blink = (.03+.92*arc)*v**1.25
        focus = .66*(sin(pi*clamp(u))*sin(pi*v))**.6
        return blink, min(1.-blink, focus)

    m.patch(88, 52, white, IRIS_WET, reverse=sign < 0, control=gaze)

    def fold(t, v, upper):
        """The lid rolls out of the eye and lands flush on the skin."""
        y, low, high = lids(t)
        rim = high if upper else low
        outer = y+(.75+.10*t)*(2*t-1)*v
        h = rim+(1 if upper else -1)*lid_width(t, upper)*v
        x = lerp(globe(y, rim)+.10, skin(outer, h)+.015, smooth(0., .92, v)**.72)
        return V((x+(.16 if upper else .08)*sin(pi*min(1., 1.15*v))**2*sin(pi*clamp(t))**.5, sign*outer, h))

    def lid(upper):
        def shell(u, v):
            p = fold(u, v, upper)
            tint = complexion(p.y, p.z, turned(p.y, p.z))
            if upper:
                # A fine crease follows the lash.
                tint = mix(tint, rgb(0xb06a5c), .55*bell(v, .70, .055)*smooth(.10, .32, u)*smooth(1.02, .8, u))
                tint = mix(tint, rgb(0xe0a08c), .40*smooth(.75, .2, v))
            else:
                tint = mix(tint, rgb(0xe08f82), .50*smooth(.34, .04, v))
            return p, tint, calm(p, .55)

        def blink(u, v):
            return ((.03+.95*sin(pi*clamp(u))**.6)*(1.-v)**1.35 if upper else 0., 0.)

        m.patch(54, 14, shell, SKIN, reverse=(sign < 0) == upper, control=blink)

    lid(False)
    lid(True)

    def lash(u, v):
        """A wedge from the tear duct to a lifted wing past the corner."""
        t = lerp(-.01, 1.22, v)
        c, over = clamp(t), max(0., t-1.)/.22
        root = fold(c, .02, True)
        heavy = (.14+.74*smooth(.02, .58, c)-.12*smooth(.74, 1., c))*(1-over)**.8*smooth(-.03, .05, t)
        root += V((-.75*over, sign*1.45*over, .86*over**1.1))
        a = tau*u
        # The tip edge stands forward and a little up, so it shows in profile.
        up, out = .48+.52*sin(a), .5+.5*cos(a)
        tip = up*heavy-.10*heavy
        p = root+V((.06+heavy*(.62*out*(.35+.65*up)), sign*.10*out*heavy, tip))
        return p, mix(rgb(0x1d0f1b), rgb(0x4a2630), .75*up**4*(1-over))

    def close(u, v):
        t = clamp(lerp(-.01, 1.22, v))
        return .03+.95*sin(pi*t)**.6 if t < 1 else .03, 0.

    m.patch(8, 84, lash, HAIR, loop=True, reverse=sign < 0, control=close)

    def lower(u, v):
        t = lerp(.46, 1.02, u)
        y, low, _ = lids(min(t, 1.))
        y += max(0., t-1.)*5.
        w = .13*sin(pi*clamp(u*.94+.04))**.8
        z = low-.02-w*v
        return V((globe(min(y, EYE_OUT[0]), z)+.16+.06*sin(pi*v), sign*y, z)), mix(rgb(0x99574f), rgb(0x4a2630), smooth(.1, .7, u))
    m.patch(26, 4, lower, HAIR, reverse=sign > 0)


def ear(m, s):
    """A small leaf shape, tilted back. Hair covers its upper rim."""
    def shell(u, v):
        a = u*tau
        r = .02+v
        x = 9.4+r*(2.05*cos(a)-.95*sin(a)+.24*sin(2*a))
        y = 10.75+.85*bell(v, .80, .19)+.40*bell(v+.075*cos(a), .47, .14)-.16*bell(v, .21, .22)
        y += .70*max(sin(a)*r, 0)-.62*cos(a)*r-1.9*v**13
        z = 206.9+r*(3.75*sin(a)+.45*cos(a)+.26*cos(2*a))
        concha = bell(x, 9.9, 1.0)*bell(z, 206.6, 1.35)
        helix = bell(v, .81, .14)
        bend = bell(x, 8.7+.16*(z-207.2)**2, .40)*bell(z, 206.8, 1.7)
        y += .34*bend-.24*concha
        tint = mix(rgb(0xc67a69), rgb(0xffc9ac), .46+.52*helix+.34*bend-.60*concha)
        return V((x, s*y, z)), tint
    m.patch(44, 18, shell, SKIN, loop=True, reverse=s < 0)


def brow(m, s):
    def arc(u, v):
        y = 2.25+6.85*u
        z = 212.35+1.02*sin(pi*clamp(u*.70+.06))+.10*u
        w = (.34+.26*sin(pi*(u*.7+.18)))*smooth(1.03, .40, u)*smooth(-.10, .14, u)
        z += w*(v-.5)
        d = .07+.09*sin(pi*v)*smooth(1., .6, u)
        tint = mix(rgb(0x83582f), rgb(0xa9794a), .3+.5*v)
        return V((skin(s*y, z)+d, s*y, z)), tint
    m.patch(40, 6, arc, HAIR, reverse=s < 0, control=lambda u, v: (.06, 0.))


# ---------------------------------------------------------------- hair
CENTER = V((10.3, 0., 211.5))
# The edge of the hair around the face, over the ear and down to the nape.
LINE = ((0., 221.), (.34, 220.9), (.62, 219.6), (.86, 217.6), (1.06, 215.4), (1.22, 213.4), (1.34, 212.2),
        (1.48, 211.8), (1.66, 211.8), (1.92, 209.6), (2.16, 206.2), (2.46, 203.2), (2.80, 201.4), (pi, 200.8))


def skull_at(a, z):
    """A point on the skull, by angle from the nose and height."""
    width, *_, side, rear, _ = section(z)
    b = abs(a)
    if b < pi/2:
        return V((plane(width*sin(b), z), width*sin(a), z))
    return V((side-(side-rear)*sin(b-pi/2), width*sin(a), z))


def toward(a, z):
    return (skull_at(a, z)-CENTER).normalized()


def on(direction, lift=0.):
    """Cast a ray from the middle of the head to the skull, plus a lift."""
    d = direction.normalized()
    low, high = 5., 27.
    for _ in range(18):
        r = (low+high)*.5
        p = CENTER+d*r
        inside = CHIN < p.z < CHIN+TALL
        if inside:
            z = round(p.z, 3)
            width, *_, side, rear, _ = section(z)
            u = abs(p.y)
            inside = u < width and side-(side-rear)*sqrt(1-(u/width)**2) < p.x < plane(u, z)
        low, high = (r, high) if inside else (low, r)
    return CENTER+d*(low+lift)


def arc_between(a, b, t):
    w = acos(max(-1., min(1., a.dot(b))))
    if w < 1e-4:
        return a
    return (a*sin((1-t)*w)+b*sin(t*w))*(1/sin(w))


# The parting runs back from above her left eye to the whorl.
PART = (toward(.37, 221.3), V((-.50, .06, .86)).normalized())


def parting(q):
    return arc_between(PART[0], PART[1], q)


def hairline(u):
    """The closed edge of the hair, as a direction. Zero is the forehead."""
    t = (u % 1.)*2
    s = 1 if t <= 1 else -1
    a, z = cubic([V((p[0], p[1], 0.)) for p in LINE], t if t <= 1 else 2-t)[:2]
    return toward(s*a, z)


SHADES = ((0., 0x80552c), (.38, 0xb98438), (.72, 0xdca544), (1.06, 0xecbd62))


def honey(level, gloss=0., inner=0.):
    """Honey blonde, from the deep overlaps to the band of light."""
    level = min(max(level, 0.), 1.05)
    i = next(i for i in range(3) if level <= SHADES[i+1][0])
    a, b = SHADES[i], SHADES[i+1]
    tint = mix(rgb(a[1]), rgb(b[1]), (level-a[0])/(b[0]-a[0]))
    tint = mix(tint, rgb(0x8f6532), inner)
    return mix(mix(tint, rgb(0xf3cf7c), gloss/.7), rgb(0xfbdf9c), (gloss-.7)/.3)


def band(p, seed, c):
    """A broken ring of light around the crown, a quarter of the way down."""
    ragged = .9*sin(7*c+2.3*seed)+.6*sin(17*c-1.1*seed)
    ring = exp(-((p.z-221.2-.7*sin(1.7*seed)-1.25*ragged)/1.35)**4)
    fall = .34*exp(-((p.z-181.-2.5*sin(2.9*seed)-1.6*ragged)/5.5)**2)
    return ring*smooth(214., 218., p.z)*smooth(-8., 6., p.x) + (fall if p.x < 0 else 0.)


def leaf(m, spot, thick, seed, *, across=22, steps=56, region=HEAD, tone=0., inner=0., cuts=3, ends=(.10, .20)):
    """A clump of hair: a flattened leaf that lies on a guide surface.

    The spot function maps a position across and along the clump to a point
    and its outward direction. The crest sits off center, a few shallow cuts
    fade before the root and tip, and the rest is paint.
    """
    lean = .22*sin(5.1*seed)
    lines = [(-.62+.52*i+.17*sin(seed*(2.3+i)), .75+.25*sin(seed*(4.1+i))) for i in range(cuts)]

    @lru_cache(maxsize=None)
    def turn(v):
        # Keep the outer face outside on either side of the head.
        (a, n), (b, _), (c, _) = spot(0., v), spot(0., min(1., v+.01)), spot(.2, v)
        return 1 if (b-a).cross(n).dot(c-a) >= 0 else -1

    def strand(u, v):
        v *= .62+.38*v
        a = tau*(u-.5)
        a -= .42*sin(a)
        c, top = sin(a)*turn(min(v, .97)), cos(a)
        p, n = spot(c, v)
        body = smooth(0., ends[0], v)*smooth(1.01, 1-ends[1], v)
        cut = sum(k*bell(c, x+.10*sin(3.1*v+seed+x), .075) for x, k in lines)*body
        w = thick(v)
        rise = (max(0., top)**.85*(1+lean*c)*(1-.24*cut) if top > 0 else .42*top)-.30*smooth(.62, 1., abs(c))
        level = .70+.17*max(0., top)-.36*cut-.30*smooth(.74, 1., abs(c))+.10*sin(2.2*seed)+tone
        level -= .30*smooth(.07, 0., v)
        if top < 0:
            level = .16
        gloss = band(p, seed, c)*(1-.75*cut)*smooth(.98, .70, abs(c)) if top > 0 else 0.
        return p+n*(w*rise), honey(level, gloss, inner)
    m.patch(across, steps, strand, HAIR, region, loop=True, hair=True)


def comb():
    """The outer sheet of the long hair, from the parting to the tips.

    Rows run from the right temple around the back to the left temple. Every
    long clump lies on this one surface, so the crown stays a single smooth
    form and the clumps part only below the ears.
    """
    over = ((0., .98, 217.4, 1.50, 212.2), (.2, 1.30, 218.8, 1.82, 212.2), (.4, 1.66, 219.9, 2.14, 212.4),
            (.6, 2.04, 220.7, 2.47, 212.8), (.8, 2.48, 221.4, 2.81, 213.2), (1., 2.96, 221.9, 3.12, 213.5))
    back = ((-6.4, 207.5), (-8.8, 200.5), (-12.4, 193.), (-16.8, 184.5), (-20.6, 175.), (-23.4, 164.5), (-25.8, 154.), (-29.2, 144.5), (-34., 136.5))
    edge = ((7., 208.), (2.2, 202.4), (-4., 195.4), (-10., 187.), (-14.8, 176.5), (-17.8, 165.5), (-20., 154.8), (-22.8, 145.4), (-26.6, 138.2))
    wide = (13.3, 14.5, 16., 17.4, 18.3, 18.3, 17.2, 14.8, 12.)
    rows = []
    for i in range(COMB+1):
        k = lerp(-1.04, 1.04, i/COMB)
        s, side = (1 if k >= 0 else -1), abs(k)
        q = max(0., 1-side)
        a1, z1, a2, z2 = through(over, q)
        root, mid = parting(.03+.94*q), toward(s*a1, z1)
        path = [on(root, .7), on(arc_between(root, mid, .45), 1.25), on(mid, 1.5), on(toward(s*a2, z2), 1.6+.3*q)]
        for (xa, za), (xb, zb), y in zip(back, edge, wide):
            path.append(V((lerp(xa, xb, side**1.6), s*side**.92*y, lerp(za, zb, side**1.6))))
        dense = [cubic(path, j/160) for j in range(161)]
        run = [0.]
        for a, b in zip(dense, dense[1:]):
            run.append(run[-1]+(b-a).length)
        row, j = [], 0
        for g in range(FALL+1):
            d = run[-1]*g/FALL
            while j < 159 and run[j+1] < d:
                j += 1
            row.append(dense[j].lerp(dense[j+1], clamp((d-run[j])/(run[j+1]-run[j]))))
        rows.append(row)
    return rows


COMB, FALL = 60, 64


def mane(m):
    rows = comb()
    out = []
    for i in range(COMB+1):
        line = []
        for j in range(FALL+1):
            across = rows[min(COMB, i+1)][j]-rows[max(0, i-1)][j]
            along = rows[i][min(FALL, j+1)]-rows[i][max(0, j-1)]
            n = along.cross(across).normalized()
            p = rows[i][j]
            away = V((p.x-6., p.y, max(0., p.z-208.)))
            line.append(n if n.dot(away) >= 0 else -n)
        out.append(line)

    @lru_cache(maxsize=None)
    def column(i, v):
        i = min(max(i, 0), COMB)
        return cubic(rows[i], v), cubic(out[i], v)

    def flow(k, v):
        """A point of the sheet and its outward direction."""
        x = (k+1.04)/2.08*COMB
        x = min(max(x, 0.), COMB-1e-6)
        i, t = int(x), x-int(x)
        grid = [column(i+d, v) for d in (-1, 0, 1, 2)]
        w = (.5*(-t+2*t*t-t**3), .5*(2-5*t*t+3*t**3), .5*(t+4*t*t-3*t**3), .5*(t**3-t*t))
        p = grid[0][0]*w[0]+grid[1][0]*w[1]+grid[2][0]*w[2]+grid[3][0]*w[3]
        n = grid[0][1]*w[0]+grid[1][1]*w[1]+grid[2][1]*w[2]+grid[3][1]*w[3]
        return p, n.normalized()

    def lay(k, half, end, lift, thick, seed, start=0., **more):
        """One clump on the sheet. It narrows only over its last third."""
        def spot(c, v):
            shape = cos(pi/2*clamp((v-.66)/.34)**1.5)**.8+.004
            drift = .045*sin(4.6*v+1.9*seed)*smooth(.35, .8, v)
            p, n = flow(k+drift+c*half*shape*(.55+.45*smooth(0., .12, v) if start else 1.), start+(end-start)*v)
            sink = -1.1*smooth(.16, 0., v) if start else 0.
            curl = .9*sin(6.3*v+1.3*seed)*smooth(.45, .95, v)
            return p+n*(lift+sink+curl), n

        def depth(v):
            return thick*(.45+.55*smooth(0., .22, v))*(1-.55*smooth(.55, 1., v))
        leaf(m, spot, depth, seed, region=MANE, **more)

    # A shaded layer closes the gaps between the tails.
    for i, (k, end) in enumerate(((-.80, .88), (-.41, .95), (.02, .97), (.42, .94), (.81, .87))):
        lay(k, .25, end, -1.5, .9, 1.9+i, tone=-.16, inner=.62, cuts=2, across=18, steps=44)
    # The main clumps, uneven in width and length so that no two match.
    for i, (k, half, end, lift) in enumerate((
            (-.915, .125, .93, .10), (-.675, .155, 1.0, .45), (-.41, .135, .95, .0), (-.165, .155, 1.0, .40),
            (.10, .145, .955, .05), (.345, .150, 1.0, .45), (.590, .135, .935, .0), (.815, .150, .985, .40), (.965, .095, .90, .05))):
        lay(k, half, end, lift, 1.15, 3.1+1.37*i, cuts=3 if i % 2 else 2, tone=.03*sin(2.7*i))
    # Medium clumps ride over the seams, and slivers break the outline.
    for i, (k, half, start, end) in enumerate((
            (-.80, .050, .10, .92), (-.54, .046, .20, .95), (-.29, .052, .14, .90), (-.03, .044, .24, .96),
            (.22, .050, .12, .92), (.47, .046, .22, .97), (.71, .052, .15, .90), (.89, .045, .26, .95))):
        lay(k, half, end, .95, .62, 11.3+1.9*i, start=start, cuts=1, across=16, steps=44, tone=.05)
    for i, (k, start, end) in enumerate(((-.93, .34, .90), (-.10, .46, .95), (.86, .36, .90))):
        lay(k, .026, end, 1.25, .36, 23.+2.3*i, start=start, cuts=0, across=10, steps=36, tone=.08)


def lock(m, path, widths, facing, seed, depth=.36, **more):
    """A free clump along a curve. Its flat side follows the facing."""
    guide = [V(p) for p in path]
    sizes = [V((w, 0., 0.)) for w in widths]
    faces = [V(f).normalized() for f in facing]

    @lru_cache(maxsize=None)
    def frame(v):
        along = (cubic(guide, min(1., v+.004))-cubic(guide, max(0., v-.004))).normalized()
        out = cubic(faces, v)
        side = along.cross(out).normalized()
        return cubic(guide, v), side, side.cross(along).normalized(), max(.03, cubic(sizes, v).x)

    def spot(c, v):
        p, side, n, w = frame(v)
        return p+side*(c*w)-n*(.16*w*c*c), (n+side*(.35*c)).normalized()
    leaf(m, spot, lambda v: max(.05, 2*depth*frame(v)[3]), seed, **more)


def hair(m):
    """Long hair, parted above her left eye and loose down her back."""
    # The scalp hides every root. Its edge follows the hairline.
    def sheet(u, v):
        t = (u % 1.)*2
        d = arc_between(hairline(u), parting(smooth(-.05, 1.05, t if t <= 1 else 2-t)), .995*v)
        k = u*tau
        strands = .5*cos(29*k+.8*sin(3*k))+.5*cos(47*k+1.7)
        lift = .06+.95*smooth(0., .24, v)+.10*strands*smooth(.02, .30, v)-.35*smooth(.94, 1., v)
        return on(d, lift), honey(.46+.10*strands-.26*smooth(.10, 0., v)-.18*smooth(.90, 1., v))

    m.patch(200, 24, sheet, HAIR, loop=True, reverse=True, hair=True)
    mane(m)
    bangs(m)
    sides(m)
    pin(m)


def bangs(m):
    """Swept from the parting to her right. No tip crosses an iris."""
    def fall(path, widths, seed, thick=.75, **more):
        guide, sizes = [V(p) for p in path], [V((w, 0., 0.)) for w in widths]

        def spot(c, v):
            a, z, lift = cubic(guide, v)
            w = max(.03, cubic(sizes, v).x)
            z = min(z, CHIN+TALL-.3)
            a += c*w/max(4., section(z)[0]+lift)
            p = skull_at(a, z)
            d = (p-CENTER).normalized()
            return p+d*lift, d
        leaf(m, spot, lambda v: thick*(.35+.65*smooth(0., .25, v))*(1-.45*smooth(.6, 1., v)), seed, steps=40, ends=(.10, .30), **more)

    # Azimuth from the nose, height and lift. Positive is her left.
    fall([(.34, 223.7, .5), (-.02, 221.6, 1.5), (-.46, 217.4, 1.7), (-.80, 212.7, 1.5), (-.97, 208.4, 1.4), (-1.03, 204.6, 1.4)],
         (1.0, 2.5, 3.1, 2.6, 1.5, .03), 1.3)
    fall([(.30, 223.2, .7), (.02, 220.8, 1.7), (-.30, 217.0, 1.8), (-.54, 213.6, 1.4), (-.66, 211.0, 1.2)],
         (.9, 2.2, 2.6, 1.6, .03), 2.9, tone=.04)
    fall([(.33, 222.6, .8), (.16, 219.8, 1.7), (-.04, 216.4, 1.6), (-.16, 213.7, 1.2), (-.20, 211.8, 1.1)],
         (.7, 1.5, 1.7, 1.0, .03), 4.4, cuts=2, tone=.05)
    fall([(.44, 222.9, .8), (.55, 219.6, 1.7), (.60, 216.2, 1.6), (.59, 213.2, 1.2)],
         (.7, 1.6, 1.5, .03), 6.1, cuts=2, tone=.04)
    fall([(.42, 223.5, .5), (.74, 220.8, 1.5), (1.02, 217.0, 1.6), (1.20, 212.6, 1.3), (1.27, 208.4, 1.1), (1.27, 204.8, 1.2)],
         (.9, 2.2, 2.6, 2.0, 1.1, .03), 7.7)
    for path, w, seed in ((((.35, 222.4, 1.1), (.26, 219.0, 2.1), (.13, 215.8, 1.8), (.07, 213.9, 1.5)), .42, 9.2),
                          (((.20, 221.8, 1.5), (-.25, 218.0, 2.4), (-.66, 213.2, 2.0), (-.80, 209.8, 1.8)), .46, 10.6),
                          (((.52, 222.0, 1.2), (.80, 218.2, 2.2), (.94, 214.2, 1.8), (.98, 211.2, 1.5)), .40, 12.)):
        fall(path, (.2, w, w*.9, .03), seed, thick=.34, cuts=0, across=10, tone=.08)


def sides(m):
    """A lock before each ear, out at the cheek and in at the jaw."""
    for s, long in ((-1, 0.), (1, 3.4)):
        path = [on(toward(s*1.16, 218.4), .2), on(toward(s*1.20, 214.8), .9), V((18.3, s*12.1, 210.4)), V((17.5, s*12.9, 205.2)), V((17.1, s*12.5, 199.8)),
                V((17.3, s*11.3, 194.6-.2*long)), V((18.0, s*10.6, 189.6-.5*long)), V((19.0, s*11.0, 185.6-.8*long)), V((20.3, s*12.2, 182.2-long))]
        out = [(.35, s, .30), (.35, s, .15)]+[(.42, s, 0.)]*4+[(.60, s, .05)]*3
        lock(m, path, (.6, 1.5, 2.25, 2.45, 2.40, 2.15, 1.7, 1.0, .03), out, 3.3+s, region=FORE, steps=52, tone=.03)
        path = [p+V((-1.7, s*.4, 0.)) for p in path[1:7]]+[V((14.8, s*12.2, 187.6-long))]
        lock(m, path, (.4, 1.0, 1.35, 1.4, 1.2, .8, .03), out[1:8], 5.9+s, region=FORE, cuts=1, across=14, steps=42, tone=-.05)
        path = [on(toward(s*1.06, 214.6), .9), V((19.4, s*12.2, 209.)), V((19.2, s*11.9, 203.6)), V((19.5, s*10.7, 198.6)), V((20.4, s*9.4, 194.2))]
        lock(m, path, (.2, .5, .55, .42, .03), [(.6, s, .1)]*5, 8.4+s, region=FORE, cuts=0, across=10, steps=30, tone=.08)


def pin(m):
    """An enameled aspen leaf holds the hair back above the sword-side ear."""
    d = toward(-1.72, 215.6)
    seat = on(d, 3.35)
    side = V((0., 0., 1.)).cross(d).normalized()
    up = d.cross(side).normalized()

    def blade(u, v):
        a = u*tau
        # A round leaf with a drawn-out tip, a notch at the stalk and a fold.
        r = 2.05*(1+.55*max(0., cos(a))**9-.20*max(0., -cos(a))**10+.025*cos(17*a))
        x, y = r*v*sin(a)*1.06, r*v*cos(a)
        rib = bell(x, 0, .13)+.5*bell(abs(x)-.55*(y+1.2), 0, .10)*smooth(-1.3, -.7, y)
        rise = .34+.26*abs(x)-.10*(x*x+y*y)*.5-.12*rib
        tint = mix(rgb(0x8c1626), rgb(0xe23b3f), .45+.35*x+.3*y)
        tint = mix(tint, rgb(0xffd98a), max(.95*rib, smooth(.80, .86, v)))
        lean = up*.72-side*.69
        return seat+lean*y+lean.cross(d).normalized()*x+d*rise, tint
    m.patch(60, 14, lambda u, v: blade(u, .02+.98*v), GILT)


# ---------------------------------------------------------------- body
# Shoulder, elbow and grip in the rest pose. True marks the sword arm.
ARMS = {True: ((-1.6, -19.2, 181.5), (-1.6, -19.2, 142.), (39.9, -19.2, 142.)),
        False: ((6.6, 17.6, 179.5), (29.9, 15.05, 141.5), (48., 8.1, 170.8))}
HIP, KNEE, ANKLE = 11., 12., 14.
# How far the knee and ankle stand ahead of the hips. True leads.
STANCE = {True: (32, 25), False: (-12, -30)}
# The apex of the bust in centimeters. A full C to D cup at her height.
BUST = 9.8
TRUNK = ((104, .6, 19.2, 14.8), (110, .3, 20.9, 15.6), (116, .2, 21.3, 15.4), (123, .9, 20.4, 14.2),
         (130, 1.9, 17.2, 11.9), (136, 2.4, 14.9, 10.7), (142, 2.5, 13.9, 10.6), (147.8, 2.2, 13.4, 10.6),
         (153, 2.3, 14.0, 11.4), (159, 2.4, 15.4, 12.7), (165, 2.3, 17.0, 13.3), (171, 2.0, 18.0, 13.3),
         (177, 1.7, 17.9, 12.7), (181.5, 1.5, 16.6, 11.2), (185, 1.7, 13.2, 9.2), (188, 2.4, 9.0, 7.6), (191, 3.6, 6.6, 6.2))


def bust_ring(side, z):
    """Zero at the fullest point of the nearer form and one around its edge."""
    h, a = z-166.4, abs(side)-9.5
    return sqrt((a/(8.9 if a > 0 else 9.3))**2+(h/(13.2 if h > 0 else 8.3))**2)


def bust(side, z):
    """A round, full form with a soft edge. Tailor.cpp has the same."""
    t = 1-bust_ring(side, z)**2.3
    return BUST*(.5*(t+sqrt(t*t+.02)))**.78


def body(m):
    """The figure under the removable gear, in rings about the rig."""
    neck = ((180, 1.4, 15.6, 10.9), (184, 2.2, 11.2, 9.0), (187.5, 3.2, 7.6, 7.2), (191, 4.8, 5.9, 6.0),
            (195, 6.6, 5.35, 5.7), (199, 8.2, 5.3, 5.8), (204, 9.8, 5.2, 5.6))

    def throat(u, v):
        z = lerp(180., 204., v)
        x, width, depth = through(neck, z)
        a = tau*(u-.5)
        c, sn = cos(a), sin(a)
        tendon = bell(abs(a), lerp(.20, 1.25, clamp((z-184)/16)), .20)*bell(z, 190, 6)
        tint = mix(rgb(FLUSH), rgb(FAIR), .50+.45*max(0., c)+.12*tendon)
        # The jaw casts one soft shadow on the throat.
        tint = mix(tint, rgb(0xd28a74), .80*smooth(191., 197.5, z)*(.55+.45*c))
        return V((x+(depth+.20*tendon)*c, (width+.20*tendon)*sn, z)), tint

    m.patch(46, 24, throat, SKIN, NECK, loop=True)

    def tunic(u, v):
        z = lerp(104., 191., v)
        x, width, depth = through(TRUNK, z)
        a = tau*(u-.5)
        c, sn = cos(a), sin(a)
        fold = .24*sin(.42*z+2.4*a+1.7*cos(3*a))+.16*cos(.7*z-3*a+.3*sin(9*a))
        pleat = bell(z, 146, 7)*sin(7*a+.04*z)
        seam = exp(-((abs(a)-1.23+.20*sin(.05*z))/.054)**2)
        y = (width+.42*pleat+.40*fold)*sn
        px = x+(depth+.42*pleat+.40*fold)*c
        # A full bust, the same swell that Tailor.cpp gives the armour.
        w, front = abs(y), smooth(.5, 9., px-x)
        swell = bust(w, z)*front
        ring = bust_ring(w, z)
        form = max(0., c)**.5
        full = swell/BUST
        tint = mix(rgb(0x1d2f43), rgb(0x5b8090), .37+.16*c+.18*fold*(1-.6*full)+.09*pleat+.30*full*smooth(-7., 6., z-166.))
        tint *= 1-.44*seam-.22*bell(z, 187, 5)-.42*bell(ring, 1.06, .20)*smooth(166., 160., z)*form
        tint *= 1-.26*bell(w, 0, 2.)*bell(z, 166., 7.)*form
        return V((px+swell, y+copysign(.10*swell*smooth(4., 13., w), y), z)), tint

    m.patch(84, 86, tunic, CLOTH, TORSO, loop=True)

    for s in (-1, 1):
        right = s < 0
        shoulder, elbow, grip = ARMS[right]
        root = V(shoulder)
        axis = (V(elbow)-root).normalized()
        sleeve(m, root-axis*5.6, V(elbow)+axis*3.4,
               ((0., 2.2, 2.4), (.12, 5.9, 6.2), (.24, 6.5, 6.7), (.46, 5.7, 5.8),
                (.62, 5.2, 5.2), (.84, 4.8, 4.7), (.92, 4.5, 4.4), (1., 2.4, 2.2)),
               ARM_R if right else ARM_L, CLOTH, 0x1a3145, 0x52778a, crease=.42)
        sleeve(m, elbow, grip,
               ((0., 4.4, 4.2), (.27, 4.9, 4.9), (.55, 4.2, 4.1), (.84, 3.0, 3.0), (1., 2.6, 2.6)),
               ELBOW_R if right else ELBOW_L, HIDE, 0x44251f, 0x895336, 18, crease=.36)
        sleeve(m, V(grip)-V((3, 0, 0)), V(grip)+V((3, 0, 0)),
               ((0., 1.1, 1.1), (.29, 2.7, 2.7), (.72, 2.7, 2.7), (1., .8, .8)),
               HAND_R if right else HAND_L, HIDE, 0x42201b, 0x865436, 9, crease=.36)

        knee, ankle = STANCE[s > 0]
        widths = ((11, 4.7, 4.5), (21, 5.2, 5.0), (30, 6.6, 6.4), (40, 7.7, 7.4), (47, 7.5, 7.2), (55, 6.9, 6.8),
                  (62, 7.3, 7.1), (70, 8.4, 8.1), (84, 10.9, 10.4), (98, 12.3, 11.7), (108, 12.4, 11.8), (118, 11.2, 10.6), (127, 7., 7.))

        def trousers(u, v):
            a = tau*u
            z = lerp(11., 127., v)
            calf = clamp((62.-z)/49.)
            thigh = clamp((116.-z)/54.)
            x = knee*thigh+(ankle-knee)*calf
            y = s*(HIP+(KNEE-HIP)*thigh+(ANKLE-KNEE)*calf)
            w, h = through(widths, z)
            c, sn = cos(a), sin(a)
            kneecap = bell(z, 62., 5.6)*max(0., c)**3
            hollow = bell(z, 64., 8.)*max(0., -c)**3
            seam = bell(abs(a-pi), 1.61-.19*cos(.061*z), .087)
            angle = .52*z + .8*s + .34*cos(4*a+.032*z)
            pull = sin(angle+2.51*c)+.36*sin(1.49*angle+1.79*sn)
            wrinkle = pull*(bell(z, 70., 8.) + .6*bell(z, 52., 6.) + .16)*(1.-.73*kneecap)
            diagonal = .57*sin(4*a-.18*z)+.43*sin(8*a-.24*z)
            contour = .45*kneecap-.45*hollow+.10*wrinkle+.07*diagonal-.10*seam
            tint = mix(rgb(0x1c304b), rgb(0x526e7d),
                       .35+.18*c+.13*wrinkle+.086*diagonal+.19*kneecap)
            tint *= (1-.42*seam-.29*hollow)*(1-.35*smooth(85., 106., z))
            return V((x+(w+contour)*c, y+(h+contour)*sn, z)), tint

        m.patch(40, 61, trousers, CLOTH, REAR if right else LEAD, loop=True)
        sleeve(m, (ankle-4.6, s*ANKLE, 8.6), (ankle+15, s*ANKLE, 5.4),
               ((0., 1.8, 1.6), (.27, 3.6, 4.4), (.56, 2.9, 4.6), (.85, 1.9, 3.9), (1., 1.2, 2.7)),
               SHOE_R if right else SHOE_L, HIDE, 0x2b1a19, 0x512c22, 13, crease=.4)


def skeleton():
    r, l = ARMS[True], ARMS[False]
    twist = V(l[1]).lerp(V(l[2]), .5)
    eye = IRIS[1]
    bones = [
        ('Root', (0,0,0), (0,0,28), None),
        ('Pelvis', (0,0,116), (0,0,134), 'Root'),
        ('Spine', (0,0,134), (3.2,0,160), 'Pelvis'),
        ('Chest', (3.2,0,160), (4.6,0,185.5), 'Spine'),
        ('Neck', (4.6,0,185.5), (8.6,0,197.5), 'Chest'),
        ('Head', (8.6,0,197.5), (10.6,0,227), 'Neck'),
        ('Blink', (22,0,eye), (22,0,eye+2), 'Head'),
        ('Focus', (24,0,eye), (24,0,eye+2), 'Head'),
        ('Jaw', (12,0,MOUTH+2), (23,0,CHIN+.5), 'Head'),
        ('ClavicleR', (5,-3.6,179.), r[0], 'Chest'),
        ('SwordArm', r[0], r[1], 'ClavicleR'),
        ('Forearm', r[1], r[2], 'SwordArm'),
        ('ForearmTwistR', (r[1][0]+20.7,r[1][1],r[1][2]), r[2], 'Forearm'),
        ('Grip', r[2], (r[2][0]+10,r[2][1],r[2][2]+10), 'Forearm'),
        ('ClavicleL', (6.6,3.6,179.), l[0], 'Chest'),
        ('GuardArm', l[0], l[1], 'ClavicleL'),
        ('GuardForearm', l[1], l[2], 'GuardArm'),
        ('ForearmTwistL', tuple(twist), l[2], 'GuardForearm'),
        ('GuardGrip', l[2], (l[2][0]+9,l[2][1],l[2][2]+7), 'GuardForearm'),
        ('Hair1', (-2,0,207), (-16.4,0,184), 'Head'),
        ('Hair2', (-16.4,0,184), (-23,0,163), 'Hair1'),
        ('Hair3', (-23,0,163), (-32,0,139), 'Hair2')]
    for key, s, knee, ankle in [('Rear',-1,*STANCE[False]), ('Lead',1,*STANCE[True])]:
        bones.extend([(key+'Thigh', (0,s*HIP,116), (knee,s*KNEE,62), 'Pelvis'),
                      (key+'Calf', (knee,s*KNEE,62), (ankle,s*ANKLE,13), key+'Thigh'),
                      (key+'Foot', (ankle,s*ANKLE,13), (ankle+16,s*ANKLE,6), key+'Calf'),
                      (key+'Toe', (ankle+9,s*ANKLE,25/3), (ankle+19,s*ANKLE,5), key+'Foot')])
    return bones


def build(new_mesh):
    m = Sculpt('Aspen')
    portrait(m)
    hair(m)
    body(m)
    m.create(new_mesh)

    def weights(x, y, z, part, index):
        if part == HEAD:
            blink, focus = m.expression[index]
            jaw = smooth(MOUTH+.3, MOUTH-.5, z)*smooth(12., 19., x) if not m.locks[index] else 0.
            return {'Head': max(0., 1-blink-focus-jaw), 'Blink': blink, 'Focus': focus, 'Jaw': jaw}
        if part == MANE:
            fall = smooth(211., 193., z)
            mid = smooth(195., 172., z)
            end = smooth(173., 148., z)
            return {'Head': 1-fall, 'Hair1': fall-mid, 'Hair2': mid-end, 'Hair3': end}
        if part == FORE:
            chest = .8*smooth(204., 186., z)
            return {'Head': 1-chest, 'Chest': chest}
        if part == NECK:
            head = smooth(188., 199., z)
            chest = smooth(191., 183., z)
            return {'Chest': chest, 'Neck': 1-chest-head, 'Head': head}
        if part in (HAND_R, HAND_L):
            return {'Grip' if part == HAND_R else 'GuardGrip': 1.}
        if part in (ARM_R, ARM_L):
            right = part == ARM_R
            clavicle = .47*smooth(171., 186., z)*smooth(27., 11., abs(y))
            return {'ClavicleR' if right else 'ClavicleL': clavicle,
                    'SwordArm' if right else 'GuardArm': 1.-clavicle}
        if part in (ELBOW_R, ELBOW_L):
            right = part == ELBOW_R
            _, a, b = ARMS[right]
            span = V(b)-V(a)
            twist = smooth(.24, .91, (V((x, y, z))-V(a)).dot(span)/span.dot(span))
            return {'Forearm' if right else 'GuardForearm': 1-twist,
                    'ForearmTwistR' if right else 'ForearmTwistL': twist}
        if part in (REAR, LEAD, SHOE_R, SHOE_L):
            key = 'Rear' if part in (REAR, SHOE_R) else 'Lead'
            if part in (SHOE_R, SHOE_L):
                toe = smooth(7., 14., x-STANCE[part == SHOE_L][1])
                return {key+'Toe': toe, key+'Foot': 1-toe}
            hip = smooth(101., 126., z)
            shin = smooth(75., 50., z)
            ankle = smooth(24., 12., z)
            return {'Pelvis': hip, key+'Thigh': 1-hip-shin, key+'Calf': shin-ankle, key+'Foot': ankle}
        # The skirt follows the hips and the belt follows the ribs. Bend the
        # cloth between them, where both cover it.
        pelvis = smooth(135., 124., z)
        ribs = smooth(128., 140., z)
        shoulder = .32*smooth(165., 183., z)*smooth(11., 22., abs(y))
        return {'Pelvis': pelvis, 'Spine': 1.-pelvis-ribs, 'Chest': ribs-shoulder,
                'ClavicleR' if y < 0 else 'ClavicleL': shoulder}

    return skeleton(), weights, FINISHES
