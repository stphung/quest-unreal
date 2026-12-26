"""Gear for the five mercenary classes, sculpted with the bestiary's own tools.

Centimetres, -X forward, +Y the far hand. Every class is readable from its
outline alone, and every piece answers to the class role or its list of names.

    Vanguard   Ironwall, Rampart, the Immovable     battlement helm, tower shield, maul
    Scout      the Far-Eyed, Swiftpath, the Keen    hood, lens, spyglass, longbow, quiver
    Arcanist   Runeweaver, Glyphbinder, the Learned hat, quill, spectacles, tome, runes
    Medic      Vitalkeeper, Bloodstopper, the Mender coif, medicine chest, crook and vial
    Saboteur   Wrenchborn, Trapbane, Ironfingers    goggles, spanner, powder keg, bombs
"""
from bestiary import vanguard
from bestiary import vanguard_sculpt as art
from bestiary.gouache import stroke
from bestiary.skin import ACROSS, FRONT, GOLD, INK, IVORY, SIDES, STEEL, UP, V, cos, pi, sin, tau
from bestiary.vanguard_sculpt import BRONZE, HIDE, LACE, SHADOW, STEEL_EDGE, frame, gem, lock, loft, mix, panel, segment, side_frame

BACK = -FRONT
WOOD, PALEWOOD = 0x6b3a2c, 0x9a6238
LINEN = (0xe9dfc4, .9, 0., .015)
PARCH = (0xf0dcae, .9, 0., .05)
CAST = (0x2c3140, .5, .55, .01)


# ── Shapes the bestiary did not need ─────────────────────────────────────────

def prism(m, bone, q, outline, half, dye, edge=None, bevel=1.6, light=1.):
    """A bevelled slab. q maps (x, z, depth). The outline must be convex."""
    edge = edge or mix(dye, IVORY, .22)
    o = q(0, 0, 0)
    area = sum(x * v - y * u for (x, y), (u, v) in zip(outline, outline[1:] + outline[:1]))
    if (q(1, 0, 0) - o).cross(q(0, 1, 0) - o).dot(q(0, 0, 1) - o) * area < 0:
        outline = outline[::-1]
    n = len(outline)
    cx, cz = sum(x for x, _ in outline) / n, sum(z for _, z in outline) / n
    reach = max(((x - cx) ** 2 + (z - cz) ** 2) ** .5 for x, z in outline)
    tall = max(abs(z - cz) for _, z in outline)
    b = min(.4, bevel / reach)
    first = len(m.coords)
    rows = ((1 - b * 1.5, -half, dye, .62), (1 - b, -half, edge, .8), (1, -half + bevel, dye, .82), (1, half - bevel, dye, .95),
            (1 - b, half, edge, 1.2), (1 - b * 1.5, half, dye, .96))
    for i, (k, d, c, v) in enumerate(rows):
        row = len(m.coords)
        for x, z in outline:
            m.vertex(q(cx + (x - cx) * k, cz + (z - cz) * k, d), c, bone, light * v * (1 + .2 * (z - cz) / tall))
        if i:
            m.band(row - n, n)
    m.faces.append(tuple(reversed(range(first, first + n))))
    m.faces.append(tuple(range(row, row + n)))


def sheet(m, bone, f, nu, nv, dye, trim=None, thick=1.4, shade=None):
    """A closed, folded sheet. f(u, v, d) with u, v in 0..1. The border takes the trim."""
    trim = trim or dye
    start = len(m.coords)
    for side in (1, -1):
        for j in range(nv + 1):
            for i in range(nu + 1):
                u, v = i / nu, j / nv
                rim = i in (0, nu) or j in (0, nv)
                c = trim if rim else dye(u, v) if callable(dye) else dye
                value = (shade(u, v) if shade else .8 + .3 * (1 - v)) * (1 if side > 0 else .7)
                m.vertex(f(u, v, side * thick * (.35 if rim else 1)), c, bone, value)
    w, h = nu + 1, (nu + 1) * (nv + 1)
    for j in range(nv):
        for i in range(nu):
            a = start + j * w + i
            m.faces.append((a, a + 1, a + w + 1, a + w))
            b = a + h
            m.faces.append((b, b + w, b + w + 1, b + 1))
    ring = [i for i in range(w)] + [j * w + nu for j in range(1, nv + 1)] + [nv * w + i for i in range(nu - 1, -1, -1)] + [j * w for j in range(nv - 1, 0, -1)]
    for a, b in zip(ring, ring[1:] + ring[:1]):
        m.faces.append((start + a, start + a + h, start + b + h, start + b))


def rod(m, bone, a, b, r, dye, trim=None, n=14, rows=None):
    """A turned cylinder with optional bands: rows of (t0, t1, radius factor)."""
    a, b = V(a), V(b)
    d = b - a
    x = (FRONT if abs(d.normalized().dot(ACROSS)) > .9 else ACROSS).cross(d).normalized()
    p = frame(a, x, d.cross(x).normalized(), d)
    loft(m, bone, p, [(t, 0, r * k, r * k, v) for t, k, v in ((0, .82, .55), (.02, 1, .9), (.5, 1, 1.02), (.98, 1, .95), (1, .8, .7))], dye, n, .95)
    for t0, t1, k in rows or ():
        loft(m, bone, p, [(t, 0, r * k * w, r * k * w, v) for t, w, v in ((t0, .95, .65), (t0 + .01, 1, 1.1), (t1 - .01, 1, 1.05), (t1, .95, .65))], trim or BRONZE, n, .95)


def stud(m, bone, at, r, dye, n=8):
    m.oval(bone, at, (r, r, r), dye, n=n)


def flask(m, bone, at, r, juice, glass=(0xd7ece6, .3, .1, .05), up=UP, trim=BRONZE):
    """Round-bellied vial, glowing contents, cork and collar."""
    p = frame(V(at), V((1, 0, 0)), ACROSS, V(up).normalized())
    loft(m, bone, p, [(-r, 0, r * .3, r * .3, .7), (-r * .8, 0, r * .72, r * .72, .85), (-r * .2, 0, r, r, 1.), (r * .25, 0, r * .96, r * .96, 1.1),
                      (r * .55, 0, r * .74, r * .74, 1.2)], juice, 14, .98)
    loft(m, bone, p, [(r * .5, 0, r * .76, r * .76, .9), (r * .85, 0, r * .42, r * .42, 1.), (r * 1.35, 0, r * .36, r * .36, 1.05)], glass, 14, .98)
    loft(m, bone, p, [(r * 1.12, 0, r * .46, r * .46, .8), (r * 1.2, 0, r * .5, r * .5, 1.15), (r * 1.34, 0, r * .46, r * .46, .8)], trim, 12, .98)
    loft(m, bone, p, [(r * 1.3, 0, r * .3, r * .3, .7), (r * 1.7, 0, r * .36, r * .36, 1.)], PALEWOOD, 10, .98)


def human(m, h, skin, delicate=False):
    """The bestiary's face with living eyes. Fine-boned faces keep their irises."""
    plain = art.cut_eye

    def eye(m, bone, at, width, lid, color, s, irised, skull=False):
        plain(m, bone, at, width, lid * (1.08 if delicate else 1), 0xf1ce94, s, True, False)
    art.cut_eye = eye
    try:
        return art.face(m, h, skin, 0xf1ce94, "veil" if delicate else "pirate")
    finally:
        art.cut_eye = plain


def scalp(m, p, hair):
    loft(m, "Head", p, [(20, 11, 13, 18, .6), (32, 3, 23.5, 21.6, .85), (38, 0, 24.5, 21.4, 1.), (43, 1, 22.5, 20, 1.14), (49, 5, 16, 14, .95), (51, 9, 9, 7, .7)], hair, 26, .92)


def braid(m, bone, path, width, hair, tie, beads=9):
    """Three strands read as an alternating herringbone of short locks."""
    lite = mix(hair, IVORY, .2)
    pts = [V(q) for q in path]

    def at(t):
        x = t * (len(pts) - 1)
        i = min(int(x), len(pts) - 2)
        return pts[i].lerp(pts[i + 1], x - i)
    for i in range(beads):
        t = i / beads
        a, b = at(t), at(min(1, t + 1.55 / beads))
        d = (b - a).normalized()
        across = d.cross(FRONT).normalized()
        w = width * (1.08 - .5 * t)
        s = 1 if i % 2 else -1
        lock(m, bone, [a + across * s * w * .75, a.lerp(b, .45) + across * s * w * .55 + FRONT * w * .35, b - across * s * w * .2], [w * .4, w * .86, w * .3], hair if i % 2 else mix(hair, lite, .5), across, .8, 8)
    end = at(1)
    d = (end - at(.9)).normalized()
    segment(m, bone, end - d * width * .5, end + d * width * .7, [(0, width * .66, .7), (.2, width * .74, 1.15), (.8, width * .74, 1.), (1, width * .6, .7)], tie, 12)
    lock(m, bone, [end + d * width * .4, end + d * width * 1.5 + FRONT * 1, end + d * width * 2.9], [width * .5, width * .72, .2], hair, ACROSS, .8, 8)


def hood(m, p, cloth, rim, peak=1., open_=1.):
    """The cult cowl's folded cloth with the veil taken out, so the face is lit."""
    head = "Head"
    lit = mix(cloth, IVORY, .23)
    sections = [(-15, 3, 30, 25, 1.0, .53), (-7, 3, 31, 28, 1.12, .76), (2, 1, 31.5, 29.5, 1.16, .95), (12, -1, 32.5, 29.5, 1.17, .9), (21, -2, 33, 29.2, 1.14, .99),
                (30, -2, 33, 28, 1.0, 1.06), (37, -1, 31.5, 26.6, .78, 1.), (42.5, 0, 29.5, 24.6, .42, 1.05), (46.5, 1, 27, 22, .02, 1.2), (50, 3, 23.5, 19, .01, 1.15), (53.5, 5.5, 18.5, 15, .01, 1.),
                (56, 8, 13.5, 11, .01, .97), (57.6, 10, 8.5, 7, .01, .84), (58.4, 11, 4, 3.5, .01, .81)]
    count, edge = 34, []
    start = len(m.coords)
    for i, (z, cx, length, width, gap, value) in enumerate(sections):
        gap *= open_ if gap > .05 else 1
        row = len(m.coords)
        for j in range(count + 1):
            a = gap + (tau - 2 * gap) * j / count
            d = 1.5 * sin(6 * a - z * .062) + 1.1 * cos(4 * a + z * .071)
            m.vertex(p(cx - (length + d) * cos(a), -(width + d) * sin(a), z + 2 * cos(a * 3 + .06 * z)), cloth, head, value * (1 + .1 * d))
        if i < 9:
            edge.append((m.coords[row].copy(), m.coords[row + count].copy()))
        if i:
            for j in range(count):
                k = row - count - 1 + j
                m.faces.append((k, k + 1, k + count + 2, k + count + 1))
    m.faces.append(tuple(range(row, row + count + 1)))
    for k, s in ((0, -1), (1, 1)):
        path = [e[k] for e in edge]
        lock(m, head, path, [2., 3.6, 4.3, 4., 4., 4.3, 4.6, 4.2, 3.4], lit, ACROSS, .96)
        m.sweep(head, [q + V((-2.4, 1.2 * s, .8)) for q in path], [.3, .9, 1.15, 1.1, 1.1, 1.15, 1.2, 1.2, 1.1], rim, n=8, steps=2)
    if peak:
        lock(m, head, [p(4, 0, 46), p(18, 0, 52), p(32, 0, 53 + 3 * peak), p(47, 0, 49), p(60, 0, 40)], [15, 14.5, 10.5, 5.6, .3], cloth, ACROSS, .8)
        for s, _ in SIDES:
            stroke(m, head, p(-18, 18 * s, 45), p(6, 26 * s, 55), p(42, 7 * s, 54), 7., cloth, lit, ACROSS * s, bend=.52)


# ── Vanguard ─────────────────────────────────────────────────────────────────

def rampart(m, p, plate, rim, glow, crest):
    """An open iron helm ringed with battlements. The face stays in the light."""
    head = "Head"
    ridge, under = mix(plate, STEEL_EDGE, .29), mix(plate, INK, .4)

    def slope(i, a, x, y, z, c, v):
        return x, y, z + .07 * x - 2.6 * max(0, cos(a)) ** 8 * (1 if i < 7 else 0), c, v
    loft(m, head, p, [(29, -2, 27, 24, .4, SHADOW), (29.6, -2, 30, 26, .7, under), (31, -2, 30.6, 26.6, 1.12, rim), (34, -2, 30.6, 26.6, 1.02, rim), (35, -2, 29.8, 26, .66, under),
                      (36, -2, 29.4, 25.6, .84), (42, -1, 29, 25.4, 1.02), (47, 0, 28, 24.6, 1.12), (47.6, 0, 29.2, 25.6, 1.2, ridge), (50, 0, 29.2, 25.6, .92, plate), (50.5, 0, 25, 22, .5, under),
                      (55, 1, 20, 18, .9), (60, 2, 13, 12, 1.08), (63, 3, 5, 5, 1.1)], plate, 40, .92, slope)
    # Merlons all the way round. Rampart is a name on the list.
    for j in range(10):
        a = tau * j / 10
        d = V((-cos(a), -sin(a), 0))
        foot = p(0, 0, 49 - 2 * cos(a)) + V((d.x * 27.2, d.y * 23.8, 0))
        q = frame(foot, UP.cross(d), UP, d)
        prism(m, head, q, [(-5.3, -2), (5.3, -2), (5, 9.5), (-5, 9.5)], 3., plate, ridge, 1.2, 1.12)
        prism(m, head, lambda x, z, dd: q(x, z + 9.3, dd), [(-5.8, 0), (5.8, 0), (5.4, 2.6), (-5.4, 2.6)], 3.6, rim, None, .9, 1.1)
    # Nasal, cheek plates and a flared neck guard.
    lock(m, head, [p(-29, 0, 42), p(-33, 0, 33), p(-37.4, 0, 24), p(-37, 0, 17), p(-34, 0, 13.4)], [3., 3.9, 3.5, 3.2, 1.6], ridge, ACROSS, .55)
    for s, _ in SIDES:
        q = side_frame(p(-6, s * 23.2, 14), s)
        panel(m, head, q, [(-16, 17), (-13, 4), (-17, -7), (-11, -20), (1, -23), (12, -14), (15, 2), (13, 17)], plate, rim, 7, .12, 2.6)
        stud(m, head, q(0, 10, 3.6), 2.3, rim)
        gem(m, head, lambda x, z, d: q(x - 1, z - 5, d + 2.8), 4.2, 6., glow, rim, 2.6)
        for i in range(3):
            stroke(m, head, p(12, s * 20, 28 - i * 9), p(30, s * (21 + i), 20 - i * 10), p(35, s * 9, 14 - i * 11), 8.5, plate, rim, ACROSS * s, bend=.5, leaf=True)
    # A short horsehair comb, dyed to the tabard.
    for i in range(9):
        t = i / 8
        q = p(-9 + 30 * t, 0, 62 + 2.5 * sin(pi * t) - 11 * t * t)
        lean = .25 + 1.25 * t
        end = q + V((sin(lean), 0, cos(lean))) * (18 - 3 * t)
        lock(m, head, [q - UP * 3, q.lerp(end, .5) + V((1, 0, 2)), end], [3.6, 5.2, 1.], crest if i % 2 else mix(crest, INK, .2), V((0, 1, 0)), 1.)
    m.sweep(head, [p(-13, 0, 60), p(0, 0, 65), p(14, 0, 62), p(25, 0, 52)], [1.5, 3.2, 3.2, 1.5], rim, 10, 3)


def beard(m, p, hair, tie, long=1.):
    """Full, combed and ringed. The two forks frame the breastplate."""
    jaw, lite = "Jaw", mix(hair, IVORY, .17)
    for s, _ in SIDES:
        for j in range(5):
            y, x, z = s * (18.2 - j * 4.1), -5 - 5.8 * j, 17 - j * 4.4
            lock(m, jaw, [p(x, y, z), p(x - 3, y + s * 2.6, z - 9), p(x - 5, y + s * 2.4, -10), p(x - 5, y, (-19 - j * 3) * long), p(x - 1, y - s * 3, (-28 - j * 4) * long)],
                 [2.4, 6.4, 7.6, 5.8, .3], hair if j % 2 else mix(hair, lite, .35), ACROSS, .96)
            stroke(m, jaw, p(x - 5, y + s * 2.5, z - 2), p(x - 11, y + s * 9, -6), p(x - 6, y - s, (-22 - j * 4) * long), 2.6, hair, lite, V((-.61, s * .79, .02)), bend=.9)
        # Moustache, combed outward.
        lock(m, jaw, [p(-31, s * 1, 9), p(-33.5, s * 6, 9), p(-32, s * 13, 6), p(-29, s * 20, 1), p(-28, s * 25, -5)], [1.7, 3.5, 3.6, 2.8, .3], lite, UP, .92)
        stroke(m, jaw, p(-10, 19 * s, 24), p(-8, 24 * s, 12), p(-14, 20 * s, 0), 5, hair, lite, ACROSS * s, bend=.8)
    braid(m, jaw, [p(-28, 0, 0), p(-34, 0, -14), p(-37, 0, -28 * long), p(-37, 0, -42 * long)], 7.6, hair, tie, 6)


def towershield(m, bone, center, plate, rim, cloth, glow):
    """A curved door of iron-bound oak with a battlement along the top."""
    c = V((center.x - 9, center.y - 3, 92))
    half, high = 33., 61.
    q = frame(c, -ACROSS, UP, FRONT)

    def curve(x, z, d=0.):
        return q(x, z, d + 9. * (1 - (x / half) ** 2) - 1.5 * (z / high) ** 2)

    def board(u, v, d):
        x, z = (u * 2 - 1) * half, (1 - v * 2) * high
        if v > .8:
            z += (v - .8) / .2 * 7 * abs(u * 2 - 1) ** 1.5
        return curve(x, z, d)
    sheet(m, bone, board, 18, 22, lambda u, v: mix(cloth, INK, .12 if int(u * 6 + .01) % 2 else .03), plate, 2.6, lambda u, v: .74 + .34 * (1 - v) + .08 * sin(u * 37))
    # Iron frame and bands follow the curve.
    for z, r in ((high - 3, 4.), (22, 3.2), (-22, 3.2)):
        m.sweep(bone, [curve(x, z, 3.) for x in range(-32, 33, 8)], [(r, 1.6)] * 9, plate, 10, 2, UP)
        m.sweep(bone, [curve(x, z + r * .72, 3.7) for x in range(-32, 33, 8)], [.75] * 9, rim, 6, 2, UP)
        for x in (-27, -14, 14, 27):
            stud(m, bone, curve(x, z, 4.6), 2.1, rim)
    for s in (-1, 1):
        m.sweep(bone, [curve(s * 31.2, z, 2.6) for z in range(-54, 61, 19)], [(2., 3.8)] * 7, plate, 10, 2, UP)
        m.sweep(bone, [curve(s * 28.6, z, 3.4) for z in range(-54, 61, 19)], [.8] * 7, rim, 6, 2, UP)
    m.sweep(bone, [curve(x, -high + 7 * abs(x / half) ** 1.5 + 2, 2.6) for x in range(-32, 33, 8)], [(3.8, 2.)] * 9, plate, 10, 2, UP)
    for i in range(4):
        x = -26 + i * 17.33
        w = lambda a, b, d, x=x: curve(x + a, high + b, d + 1)
        prism(m, bone, w, [(-6, -3), (6, -3), (5.7, 11), (-5.7, 11)], 3., plate, None, 1.3, 1.08)
        prism(m, bone, lambda a, b, d, w=w: w(a, b + 10.6, d), [(-6.7, 0), (6.7, 0), (6.3, 3.4), (-6.3, 3.4)], 3.8, rim, None, 1., 1.1)
    # The warband diamond over a domed boss.
    r = lambda x, z, d=0: curve(x, z, d + 3.2)
    gem(m, bone, r, 19, 27, rim, mix(rim, INK, .25), 3)
    gem(m, bone, lambda x, z, d: r(x, z, d + 2.6), 14.5, 21, plate, mix(plate, STEEL_EDGE, .4), 3)
    gem(m, bone, lambda x, z, d: r(x, z, d + 6.), 7.5, 11.5, glow, rim, 4)


# ── Scout ────────────────────────────────────────────────────────────────────

def lens(m, p, s, rim, glow):
    """A brass far-lens on a strap: the Far-Eyed."""
    c = p(-26.5, 10.3 * s, 22)
    axis = V((-1, .12 * s, .03)).normalized()
    side = UP.cross(axis).normalized()
    q = frame(c, side, axis.cross(side), axis)
    loft(m, "Head", q, [(-3, 0, 7.6, 7.6, .6), (0, 0, 8.4, 8.4, 1.), (4, 0, 7.6, 7.6, .85), (5, 0, 8.6, 8.6, 1.2), (8, 0, 8.6, 8.6, 1.), (9, 0, 7., 7., .6, SHADOW), (8.2, 0, 6.8, 6.8, .9, glow), (8.8, 0, 3., 3., 1.2, glow)], rim, 20, .98)
    for i in range(8):
        a = tau * i / 8
        stud(m, "Head", q(8.6 * cos(a), 8.6 * sin(a), 6.4), 1.15, rim, 6)
    m.sweep("Head", [p(-26, 17 * s, 24), p(-14, 20.6 * s, 29), p(2, 21.6 * s, 32), p(14, 18 * s, 34)], [(1., 2.4)] * 4, HIDE, 8, 2, UP)


def feather(m, bone, a, b, c, width, dye, tip, normal=ACROSS):
    """A barred flight feather with a pale shaft."""
    a, b, c = V(a), V(b), V(c)
    stroke(m, bone, a, b, c, width, dye, tip, normal, bend=.3, leaf=True, n=12)
    m.sweep(bone, [a, (a + 2 * b + c) * .25 + V(normal).normalized() * width * .32, c], [width * .13, width * .09, .2], mix(tip, IVORY, .5), 6, 5)
    for i in range(3):
        t = .5 + .14 * i
        q = a * (1 - t) ** 2 + b * 2 * t * (1 - t) + c * t * t + V(normal).normalized() * width * .2
        d = ((b - a) * (1 - t) + (c - b) * t).normalized()
        n = d.cross(V(normal)).normalized()
        lock(m, bone, [q - n * width * .55 - d * 2, q + d * 1.5, q + n * width * .55 - d * 2], [.3, 1.5, .3], mix(dye, INK, .55), V(normal), .5, 6)


def longbow(m, palm, base, rim, glow, cloth):
    """Yew and brass, strung. Held at the riser, like a stave."""
    p = frame(base)
    for s in (-1, 1):
        path = [p(0, 0, 4 * s), p(-3.5, 0, 22 * s), p(-6.5, 0, 42 * s), p(-2.5, 0, 63 * s), p(9, 0, 80 * s), p(9.5, 0, 90 * s), p(3., 0, 96 * s)]
        m.sweep(palm, path, [(4.6, 4.2), (4.7, 3.7), (4.1, 3.2), (3.5, 2.8), (2.7, 2.3), (2.4, 2.), (1., 1.)], PALEWOOD, 12, 5)
        m.sweep(palm, [q + V((-3.2, 0, 0)) for q in path[1:5]], [.6, 1.5, 1.5, .5], mix(cloth, INK, .1), 8, 5)
        for q, r in ((path[1], 5.6), (path[3], 4.4)):
            d = (path[2] - path[1]).normalized() if q is path[1] else (path[4] - path[2]).normalized()
            segment(m, palm, q - d * 3, q + d * 3, [(0, r * .92, .7), (.15, r, 1.15), (.85, r, 1.), (1, r * .92, .7)], rim, 14)
        feather(m, palm, p(9, 0, 79 * s), p(16, 6, 72 * s), p(14, 10, 58 * s), 3.6, 0xd8a24a, IVORY)
    rod(m, palm, p(0, 0, -13), p(0, 0, 13), 5.2, HIDE, rim, 14, ((0, .12, 1.2), (.88, 1, 1.2)))
    m.sweep(palm, [p(8.5, 0, 88), p(10.5, 0, 0), p(8.5, 0, -88)], [.75, .75, .75], (0xf3e6c4, .8, 0., .2), 6, 8)
    m.pivot("Impact", p(-40, 0, 0), palm)


def spyglass(m, bone, center, rim, glow):
    """Three brass draws. The front glass carries the class light."""
    a = V(center) + V((22, -13, -5))
    d = V((-1, -.05, .2)).normalized()
    dark = mix(HIDE, INK, .3)
    for u, v, r, c in ((0, 19, 4.6, rim), (17, 39, 6., dark), (37, 66, 7.4, dark)):
        rod(m, bone, a + d * u, a + d * v, r, c, rim, 16, ((0, .1, 1.12), (.88, 1, 1.14)))
    side = d.cross(UP).normalized()
    q = frame(a + d * 66, side, side.cross(d), d)
    loft(m, bone, q, [(-1, 0, 8.6, 8.6, .8), (0, 0, 9.4, 9.4, 1.2), (3, 0, 9.4, 9.4, 1.05), (3.6, 0, 7.6, 7.6, .7), (3.2, 0, 7.2, 7.2, .9, glow), (4.4, 0, 3, 3, 1.2, glow)], rim, 20, .98)


def quiver(m, cloth, rim):
    bone = "Chest"
    a, b = V((36, 14, 104)), V((32, -15, 168))
    d = (b - a).normalized()
    segment(m, bone, a, b, [(0, 6, .5), (.03, 9, .8), (.1, 9.6, 1.), (.5, 10.6, 1.05), (.94, 12, 1.), (1, 11, .5, SHADOW)], HIDE, 18)
    for t in (.05, .48, .9):
        segment(m, bone, a, b, [(t, 10.4 + 2 * t, .75), (t + .02, 11.2 + 2 * t, 1.15), (t + .07, 11.2 + 2 * t, 1.), (t + .09, 10.4 + 2 * t, .7)], rim, 18)
    side = d.cross(BACK).normalized()
    for i in range(6):
        x, y = 5.6 * cos(i * 1.05), 5.6 * sin(i * 1.05)
        foot = b + side * x + BACK * y - d * 8
        top = foot + d * (30 + 3.5 * (i % 3)) + side * x * .45
        m.sweep(bone, [foot, top], [.9, .9], PALEWOOD, 6, 1)
        for k in range(3):
            n = (side * cos(k * 2.1 + i) + BACK * sin(k * 2.1 + i)).normalized()
            stroke(m, bone, top - d * 15, top - d * 9 + n * 6.5, top + d * .5 + n * 1.6, 3.6, cloth if i % 3 else 0xd8a24a, IVORY, n.cross(d), bend=.2, n=4)
    m.sweep(bone, [V((30, -20, 158)), V((6, -34, 158)), V((-26, -24, 148)), V((-38, 0, 128)), V((-30, 22, 108)), V((14, 30, 104))], [(4.6, 1.6)] * 6, HIDE, 10, 4, UP)


# ── Arcanist ─────────────────────────────────────────────────────────────────

def hat(m, p, cloth, rim, glow, hair):
    """Broad brim, crooked point, gold band. The quill is the wearer's own name."""
    head = "Head"
    lit, dark = mix(cloth, IVORY, .18), mix(cloth, INK, .35)

    def brim(i, a, x, y, z, c, v):
        far = max(0, (x * x + y * y) ** .5 - 27) / 26
        z += far * (5.5 * cos(2 * a + .3) - 6.5 * max(0, -cos(a)) + 3 * sin(3 * a)) - 3 * far * far
        return x, y, z + .05 * x, c, v * (1 + .07 * sin(9 * a))
    loft(m, head, p, [(31, 0, 24, 22, .4, dark), (32, 0, 40, 38, .55, dark), (32.6, 0, 52, 49, .7, dark), (33.6, 0, 53.4, 50.4, 1.1, rim), (35.2, 0, 53, 50, 1.2, rim), (35.8, 0, 51, 48, 1.05),
                      (37, 0, 40, 38, .92), (38.6, 0, 29.6, 27, .8), (40, 0, 27.6, 25, .95, rim), (47, 0, 26.4, 24, 1.15, rim), (48, 0, 25.4, 23, .7)], cloth, 48, .98, brim)
    pts = [p(0, 0, 45), p(1, 0, 60), p(5, 1, 78), p(14, 3, 95), p(28, 5, 106), p(43, 6, 108), p(55, 6, 101)]
    m.sweep(head, pts, [(25, 23.4), (21.5, 20), (16.5, 15.5), (11.6, 11), (7.6, 7.2), (4.6, 4.4), (1.8, 1.8)], cloth, 26, 5)
    for i, (k, r) in enumerate(((1, 21.4), (2, 16.6), (3, 11.8))):
        a, b = pts[k], pts[k + 1]
        d = (b - a).normalized()
        for s, _ in SIDES:
            stroke(m, head, a - d * 5 + ACROSS * s * r * .75 + FRONT * r * .6, a + ACROSS * s * r * 1.12 + d * 2, a + d * 7 + ACROSS * s * r * .55 - FRONT * r * .75, 3.6, dark, lit, ACROSS * s, bend=.6)
    d = (pts[-1] - pts[-2]).normalized()
    flask_at = pts[-1] + d * 4 - UP * 7
    m.sweep(head, [pts[-1], pts[-1] + d * 3 - UP * 1, flask_at], [1., .7, .5], rim, 6, 2)
    gem(m, head, frame(flask_at - UP * 4, V((1, 0, 0)), UP, -ACROSS), 4., 7., glow, rim, 3)
    q = frame(p(-27.5, 0, 44), -ACROSS, UP, FRONT)
    gem(m, head, q, 8, 10.5, glow, rim, 5)
    for s in (-1, 1):
        gem(m, head, frame(p(-20, 16.6 * s, 44), V((.62, -.78 * s, 0)), UP, V((-.78, .62 * s, 0))), 4, 5.5, glow, rim, 3)
    feather(m, head, p(-2, -25, 42), p(12, -39, 78), p(46, -36, 104), 9.5, 0xe9e2f6, 0xffffff)
    for s, _ in SIDES:
        art.ear(m, p, s, 0xd0a184, rim)
        for j in range(3):
            a = p(2 + 7 * j, s * (19 - j * 1.5), 32)
            lock(m, head, [a, a + V((3, 5 * s, -14)), a + V((4, 6 * s, -30)), a + V((9, 2 * s, -47 + 4 * j))], [4, 6.5, 6, .3], hair if j % 2 else mix(hair, INK, .12), ACROSS, .9)


def spectacles(m, p, rim, glow):
    for s, _ in SIDES:
        q = frame(p(-30.4, 9.7 * s, 21.4), -ACROSS, UP, FRONT)
        m.sweep("Head", [q(6.2 * cos(a), 5.4 * sin(a), -1.5 * (abs(cos(a)) if cos(a) * -s > 0 else 0)) for a in (tau * i / 16 for i in range(17))], [.85] * 17, rim, 6, 1)
        m.sweep("Head", [p(-28, 15.8 * s, 22), p(-14, 19.6 * s, 23), p(0, 20.4 * s, 23)], [.7, .7, .7], rim, 6, 2)
    m.sweep("Head", [p(-31, -4, 22), p(-32.5, 0, 23.4), p(-31, 4, 22)], [.7, .8, .7], rim, 6, 2)


def longbeard(m, p, hair, tie):
    jaw, lite = "Jaw", mix(hair, 0xffffff, .3)
    for s, _ in SIDES:
        for j in range(4):
            y, x, z = s * (15 - j * 4.3), -9 - 5.6 * j, 9 - j * 3.4
            lock(m, jaw, [p(x, y, z), p(x - 4, y, z - 14), p(x - 5, y * .75, -28), p(x - 2, y * .4, -46 - 3 * j), p(x + 2, y * .1, -62 - 4 * j)], [2.2, 5.6, 6., 4.2, .3], hair if j % 2 else lite, ACROSS, .9)
        lock(m, jaw, [p(-30, s, 8.6), p(-32, 5 * s, 8.4), p(-31, 11 * s, 3), p(-31, 13 * s, -10), p(-30, 11 * s, -22)], [1.4, 2.7, 2.7, 2.2, .3], lite, UP, .9)
    segment(m, jaw, p(-30, 0, -38), p(-29, 0, -45), [(0, 6.4, .7), (.2, 7.2, 1.15), (.8, 6.8, 1.), (1, 5.8, .7)], tie, 14)


RUNES = ([((-3, -7), (-3, 7)), ((-3, 7), (4, 3)), ((4, 3), (-3, 0)), ((-3, 0), (4, -7))], [((0, -8), (0, 8)), ((0, 8), (5, 3)), ((0, 3), (5, -2))],
         [((-4, -7), (0, 7)), ((0, 7), (4, -7)), ((-2.4, -1), (2.4, -1))], [((-4, 7), (4, -7)), ((4, 7), (-4, -7))], [((-4, -7), (-4, 7)), ((4, -7), (4, 7)), ((-4, 3), (4, -3))])


def rune(m, bone, q, which, dye, size=1., r=.9):
    for (a, b), (c, d) in RUNES[which % len(RUNES)]:
        m.sweep(bone, [q(a * size, b * size, 0), q(c * size, d * size, 0)], [r * size, r * size], dye, 6, 1)


def tome(m, bone, center, cloth, rim, glow):
    """An open folio riding above the palm, its lines alight."""
    ink = (glow[0], glow[1], 0., 1.9)
    o = V(center) + V((3, -12, 22))
    back_, up = V((.9, 0, .44)).normalized(), V((-.44, 0, .9)).normalized()
    # Reader's right is -Y. Pages fall away from the spine.
    for s in (-1, 1):
        def leaf(u, v, d, s=s):
            x = u * 26
            lift = 7.5 * sin(pi * min(1, u * 1.25) * .8) * (1 - .55 * u)
            return o + ACROSS * s * x + back_ * ((.5 - v) * 38) * -1 + up * (lift + d)
        sheet(m, bone, leaf, 10, 8, PARCH, mix(PARCH, INK, .12), 1.6, lambda u, v: .78 + .3 * sin(pi * min(1, u * 1.2)))

        def cover(u, v, d, s=s):
            return o + ACROSS * s * (u * 29) + back_ * ((.5 - v) * -43) + up * (-4.4 + 4.2 * u + d)
        sheet(m, bone, cover, 6, 6, cloth, rim, 1.5)
        for row in range(5):
            t0, t1 = .2, .82 - .16 * (row % 3 == 1)
            pts = [leaf(t0 + (t1 - t0) * k / 5, .18 + row * .155, 2.1) for k in range(6)]
            m.sweep(bone, pts, [.55, .8, .8, .8, .8, .5], ink, 6, 1)
        q = lambda x, z, d, s=s: leaf(.52, .5, 3.2) + ACROSS * x - back_ * -z + up * d
        gem(m, bone, frame(o + ACROSS * s * 27 + back_ * -20 + up * .5, ACROSS, back_, up), 3.4, 3.4, rim, rim, 2)
    rod(m, bone, o - back_ * 22 - up * 4.4, o + back_ * 22 - up * 4.4, 2.6, rim)
    lock(m, bone, [o + back_ * 20 + up * 3, o + back_ * 27 - UP * 6, o + back_ * 27 - UP * 26], [2.2, 2.4, .8], 0xc23b46, ACROSS, .3)
    g = frame(o + up * 24, ACROSS, V((.3, 0, 1)).normalized(), FRONT)
    rune(m, bone, g, 0, ink, 1.15, 1.)


def orbit(m, rim, glow):
    """Three rune-plates on their own pivot, so they circle whatever the body does."""
    c = V((0, 0, 142))
    bone = m.pivot("Runes", c, "Chest")
    ink = (glow[0], glow[1], 0., 2.1)
    for i in range(5):
        a = tau * i / 5 + .5
        d = V((-cos(a), sin(a), 0))
        q = frame(c + d * 82 + UP * (13 * sin(i * 2.3)), UP.cross(d), UP, d)
        prism(m, bone, q, [(-7.5, -8), (0, -13), (7.5, -8), (7.5, 8), (0, 13), (-7.5, 8)], 1.9, (0x3b3260, .7, .2, .02), rim, 1.3)
        for face in (1, -1):
            rune(m, bone, lambda x, z, dd, f=face: q(x * f, z, f * 2.4 + dd), i + 1, ink, .82, 1.1)


def scrolls(m, rim):
    for i, (x, y, z) in enumerate(((10, -34, 86), (18, -31, 82))):
        a, b = V((x - 11, y, z + 9)), V((x + 11, y - 2, z - 9))
        rod(m, "Body", a, b, 4.4, PARCH, rim, 12, ((.0, .1, 1.18), (.45, .55, 1.12), (.9, 1, 1.18)))


# ── Medic ────────────────────────────────────────────────────────────────────

def leafmark(m, bone, q, size, dye, edge):
    """Two leaves on a stem: the sign on the healer's things."""
    for s in (-1, 1):
        stroke(m, bone, q(0, -5 * size, 1), q(s * 11 * size, 0, 3), q(s * 5 * size, 11 * size, 1), 5.5 * size, dye, edge, q(0, 0, 1) - q(0, 0, 0), bend=.4, leaf=True)
    m.sweep(bone, [q(0, -11 * size, 1.2), q(0, 0, 2), q(0, 12 * size, 1.2)], [.9 * size, 1.2 * size, .4 * size], edge, 6, 2)


def coif(m, p, cloth, rim, glow, hair):
    """White linen and a gold circlet, with dark hair at the temples."""
    hood(m, p, cloth, rim, peak=0, open_=1.05)
    scalp(m, p, hair)
    for s, _ in SIDES:
        lock(m, "Head", [p(-18, 2 * s, 42), p(-24, 10 * s, 38), p(-21, 18 * s, 28), p(-15, 21 * s, 12), p(-17, 18 * s, -4), p(-20, 15 * s, -16)], [3, 5, 5.2, 4.8, 3.9, .3], hair, ACROSS, .9)
        stroke(m, "Head", p(-20, 3 * s, 42), p(-27, 15 * s, 36), p(-17, 21 * s, 14), 4.4, hair, mix(hair, IVORY, .25), V((-.6, .8 * s, .1)), bend=.8)
    m.sweep("Head", [p(-24, -20, 38), p(-30, -12, 39), p(-33, 0, 40), p(-30, 12, 39), p(-24, 20, 38)], [(1.6, 1.)] * 5, rim, 8, 4, UP)
    gem(m, "Head", frame(p(-34, 0, 40), -ACROSS, UP, FRONT), 4.6, 6.6, glow, rim, 3)


def crook(m, palm, base, rim, glow):
    """A shepherd's crook in leaf, with the vial that lights the ward."""
    p = frame(base)
    vanguard.shaft(m, palm, p, -81, 96, 5., rim, socket=68)
    pts = [p(0, 0, 92), p(1, 0, 112), p(0, 0, 130), p(-9, 0, 146), p(-25, 0, 151), p(-40, 0, 143), p(-45, 0, 128), p(-38, 0, 117)]
    m.sweep(palm, pts, [5., 5.2, 5., 4.7, 4.4, 4., 3.3, 1.4], PALEWOOD, 14, 5)
    for a, b in ((0, 1), (2, 3), (4, 5)):
        d = (pts[b] - pts[a]).normalized()
        q = pts[a].lerp(pts[b], .4)
        segment(m, palm, q - d * 3, q + d * 3, [(0, 5.4, .7), (.15, 6.1, 1.15), (.85, 6.1, 1.), (1, 5.4, .7)], rim, 14)
    leaf_, edge = 0x4f8f55, 0xb7e08a
    for q, d, s in ((pts[1], V((14, -5, 12)), -1), (pts[2], V((15, 4, 9)), 1), (pts[3], V((6, -5, 17)), -1), (pts[4], V((-6, 5, 16)), 1), (pts[5], V((-14, -4, 9)), -1)):
        stroke(m, palm, q, q + d * .6 + ACROSS * s * 3, q + d * 1.15, 6., leaf_, edge, ACROSS * s, bend=.35, leaf=True)
    vial = m.pivot("Gem", p(-23, 0, 144), palm)
    m.sweep(vial, [p(-23, 0, 147), p(-23, 0, 136)], [.9, .9], rim, 6, 1)
    c = p(-23, 0, 117)
    flask(m, vial, c, 11.5, glow, trim=rim)
    for i in range(4):
        a = tau * (i + .5) / 4
        o = V((cos(a), sin(a), 0))
        m.sweep(vial, [c + UP * 14 + o * 5, c + UP * 6 + o * 12, c - UP * 5 + o * 12, c - UP * 13 + o * 3], [1., 1.2, 1.2, .8], rim, 8, 3)
    m.pivot("Impact", c, vial)


def medicine(m, cloth, rim, glow):
    """A cabinet on straps: drawers, bandage rolls and three humours in glass."""
    b = "Chest"
    c = V((45, 0, 138))
    back_ = frame(c, ACROSS, UP, BACK)
    wood = mix(PALEWOOD, 0xc78a4c, .35)
    prism(m, b, back_, [(-24, -29), (24, -29), (24, 27), (-24, 27)], 13.5, wood, mix(wood, INK, .35), 2., 1.)
    for z in (-29, 27):
        prism(m, b, frame(c + UP * z, ACROSS, UP, BACK), [(-26, -2.4), (26, -2.4), (26, 2.4), (-26, 2.4)], 15, mix(wood, INK, .3), rim, 1.2)
    for row, z in enumerate((-17, -1, 15)):
        for x in ((-12, 12) if row != 1 else (0,)):
            w = 10.4 if row != 1 else 21.5
            q = lambda u, v, d, x=x, z=z: back_(x + u, z + v, d + 13.8)
            prism(m, b, q, [(-w, -6.4), (w, -6.4), (w, 6.4), (-w, 6.4)], 1.4, mix(wood, IVORY, .14), rim, .9)
            if row != 1:
                stud(m, b, q(0, 0, 2.6), 2., rim)
    leafmark(m, b, lambda x, z, d=0: back_(x, z - 1, d + 15.4), .62, 0x4f8f55, 0xb7e08a)
    for i, (x, z) in enumerate(((40, 173), (52, 173), (46, 182.5))):
        a, e = V((x, -21, z)), V((x, 21, z))
        rod(m, b, a, e, 6.2, LINEN, 0xb9a88a, 16, ((.2, .23, 1.03), (.5, .53, 1.03), (.77, .8, 1.03)))
        for s in (0, 1):
            stud(m, b, (a, e)[s] + ACROSS * (-1 if s == 0 else 1) * .2, 2.4, 0xb9a88a)
    for x in (39, 53):
        m.sweep(b, [V((x, -8, 166)), V((x, -8, 181)), V((x + (6 if x < 45 else -6), -8, 190))], [(1., 2.)] * 3, HIDE, 8, 3)
    rose, honey = (0xff7a8c, .5, 0., .9), (0xffc04d, .5, 0., .9)
    for y, z, juice, r in ((-31, 128, glow, 7.4), (-32, 149, rose, 6.), (31, 130, honey, 7.), (32, 150, glow, 6.)):
        at = V((44, y, z))
        m.sweep(b, [at + UP * r * 1.2, at + UP * (r * 1.7 + 5) - ACROSS * (4 if y > 0 else -4)], [.8, .8], HIDE, 6, 1)
        flask(m, b, at, r, juice, trim=rim)
    for s, _ in SIDES:
        m.sweep(b, [V((33, 15 * s, 164)), V((8, 22 * s, 172)), V((-22, 23 * s, 160)), V((-37, 21 * s, 142)), V((-32, 26 * s, 120)), V((6, 31 * s, 108)), V((33, 20 * s, 112))], [(4., 1.5)] * 7, HIDE, 10, 4, UP)
        stud(m, b, V((-39.5, 21 * s, 142)), 3.2, rim)


def apron(m, cloth, rim):
    """A long linen front over the robe, with the leaf on it."""
    def front(u, v, d):
        x = u * 2 - 1
        z = 92 - v * 78 + 2.5 * sin(u * 5)
        t = clamp01((92 - z) / 80)
        face = -22 + 7 * t - 5 * sin(pi * t) * .6
        return V((face - 5 * (1 - x * x) - d - 2.2, x * (17 + 9 * t), z))
    bone = "Robe"
    sheet(m, bone, front, 14, 16, lambda u, v: LINEN, rim, 1.3, lambda u, v: .78 + .22 * (1 - v) + .1 * sin(u * 19 + 3 * v))
    q = frame(front(.5, .45, 0), -ACROSS, UP, FRONT)
    leafmark(m, bone, lambda x, z, d=0: q(x, z, d + 1.6), 1.05, 0x4f8f55, 0xb7e08a)


def clamp01(x):
    return max(0., min(1., x))


# ── Saboteur ─────────────────────────────────────────────────────────────────

def goggles(m, p, rim, glow, hair):
    """Pushed up on a leather cap. Two braids hang clear of the fuse."""
    head = "Head"
    cap, dark = mix(HIDE, 0x8a5a34, .5), mix(HIDE, INK, .35)
    loft(m, head, p, [(16, 9, 15, 20, .5), (28, 3, 24, 22, .75), (33, 1, 26, 23, .7, dark), (34.5, 1, 27, 24, 1.1), (39, 1, 26.4, 23.4, 1.), (46, 2, 23.4, 20.6, 1.12), (51, 4, 17, 15, 1.05), (54, 6, 8, 8, .95)], cap, 28, .92)
    m.sweep(head, [p(-24, 0, 42), p(-12, 0, 52), p(6, 0, 55), p(22, 0, 46), p(28, 0, 30)], [(1.6, 1.)] * 5, dark, 8, 3)
    loft(m, head, p, [(37, 1, 27.2, 24.2, .6), (37.6, 1, 28.4, 25.2, 1.), (42.4, 1, 27.6, 24.6, .95), (43, 1, 26.4, 23.4, .6)], dark, 28, .92)
    for s, _ in SIDES:
        axis = V((-1, .3 * s, .42)).normalized()
        side = UP.cross(axis).normalized()
        q = frame(p(-25, 10.4 * s, 39.5), side, axis.cross(side), axis)
        loft(m, head, q, [(-4, 0, 9.2, 9.2, .6), (0, 0, 9.8, 9.8, .95), (4, 0, 9., 9., .8), (5, 0, 10.4, 10.4, 1.2), (8, 0, 10.4, 10.4, 1.05), (8.8, 0, 8.4, 8.4, .6, SHADOW), (8., 0, 8.2, 8.2, .85, glow), (9.2, 0, 4, 4, 1.2, glow)], rim, 20, .98)
        for i in range(6):
            a = tau * i / 6
            stud(m, head, q(10.3 * cos(a), 10.3 * sin(a), 6.5), 1.3, rim, 6)
        # Ear flap, then the braid over the shoulder.
        panel(m, head, side_frame(p(4, 22.4 * s, 20), s), [(-9, 14), (-9, -4), (-3, -13), (6, -9), (11, 4), (10, 14)], cap, dark, 4, .12, 2)
        stroke(m, head, p(-18, 5 * s, 35), p(-25, 17 * s, 32), p(-16, 21 * s, 14), 5, hair, mix(hair, IVORY, .3), V((-.6, .8 * s, .1)), bend=.8)
        braid(m, head, [p(0, 21 * s, 14), p(-9, 27 * s, -2), p(-17, 29 * s, -19), p(-20, 27 * s, -38)], 7., hair, rim, 8)
    m.sweep(head, [p(-32, -4, 43), p(-34, 0, 44), p(-32, 4, 43)], [1.6, 1.8, 1.6], rim, 8, 2)


def spanner(m, palm, base, plate, rim, glow):
    """The wrench Wrenchborn was born with. Open jaw one end, ring the other."""
    p = frame(base)
    steel = mix(STEEL, STEEL_EDGE, .25)
    dark = mix(steel, INK, .45)
    # A flat, waisted bar with a wrapped grip.
    for z0, z1, w0, w1 in ((-46, -14, 6.6, 5.2), (14, 82, 5.4, 8.2)):
        prism(m, palm, lambda x, z, d: p(x, d, z), [(-w0, z0), (w0, z0), (w1, z1), (-w1, z1)], 3.6, steel, dark, 1.3)
    prism(m, palm, lambda x, z, d: p(x, d + 3.4, z), [(-2.4, 24), (2.4, 24), (3.6, 72), (-3.6, 72)], .9, rim, None, .5)
    prism(m, palm, lambda x, z, d: p(x, d - 3.4, z), [(-2.4, 24), (2.4, 24), (3.6, 72), (-3.6, 72)], .9, rim, None, .5)
    rod(m, palm, p(0, 0, -17), p(0, 0, 17), 5.8, 0x94563e, rim, 14, ((0, .1, 1.24), (.9, 1, 1.24)))
    for i in range(5):
        segment(m, palm, p(0, 0, -12 + i * 5), p(0, 0, -8 + i * 5), [(0, 5.4, .55), (.2, 6.2, 1.1), (.8, 6.2, .95), (1, 5.4, .5)], 0x85503b, 14)
    c = p(0, 0, -57)
    m.sweep(palm, [c + V((14 * cos(a), 0, 14 * sin(a))) for a in (tau * i / 20 for i in range(21))], [(4.2, 5.)] * 21, steel, 12, 1)
    # The jaw, turned a little off the bar as real ones are.
    h = p(0, 0, 97)
    a = .3
    x_, z_ = V((cos(a), 0, sin(a))), V((-sin(a), 0, cos(a)))
    q = lambda x, z, d: h + x_ * x + z_ * z + ACROSS * d
    prism(m, palm, q, [(26 * cos(t), 24 * sin(t) - 2) for t in (tau * i / 16 for i in range(16))], 7.4, steel, dark, 2.4)
    for s in (-1, 1):
        prism(m, palm, q, [(s * x, z) for x, z in ((11.5, 6), (27, 0), (30, 16), (27, 36), (20, 43), (12.5, 40))], 7.2, steel, dark, 2.2, 1.05)
        for z in (20, 27, 34):
            prism(m, palm, q, [(s * 10.6, z - 2), (s * 13.6, z - 2.4), (s * 13.6, z + 2.4), (s * 10.6, z + 2)], 6.6, dark, steel, .6)
    for s in (-1, 1):
        f = lambda x, z, d, s=s: q(x * s, z - 4, s * (d + 7.6))
        gem(m, palm, f, 12.5, 12.5, rim, mix(rim, INK, .3), 2)
        gem(m, palm, lambda x, z, d, f=f: f(x, z, d + 2.4), 7.2, 7.2, glow, rim, 3)
    m.pivot("Impact", q(0, 40, 0), palm)


def bomb(m, bone, at, r, rim, glow, lit=True):
    at = V(at)
    m.oval(bone, at, (r, r, r), CAST, n=18)
    m.oval(bone, at + V((-r * .42, -r * .62, r * .5)), (r * .2, r * .12, r * .16), 0x8fa0bb, .4, 8)
    rod(m, bone, at + UP * r * .86, at + UP * r * 1.24, r * .36, rim, None, 12)
    tip = at + V((r * .5, -r * .1, r * 1.95))
    m.sweep(bone, [at + UP * r * 1.2, at + V((r * .05, 0, r * 1.6)), tip], [r * .1, r * .1, r * .08], 0xd9c08a, 6, 4)
    if lit:
        hot = (0xffd27a, .5, 0., 3.4)
        m.oval(bone, tip, (r * .2, r * .2, r * .24), hot, n=8)
        for i in range(7):
            a = tau * i / 7
            d = V((cos(a) * .8, sin(a) * .8, .5 + .5 * sin(i * 2.4)))
            m.sweep(bone, [tip, tip + d * r * (.42 + .16 * (i % 2))], [r * .07, .15], (glow[0], .5, 0., 3.), 5, 1)


def keg(m, cloth, rim, glow):
    """Forty pounds of black powder and the good sense to carry it at the back."""
    b = "Chest"
    a, e = V((45, -26, 133)), V((45, 26, 145))
    oak = 0x7d4a2c

    def staves(i, t, x, y, z, c, v):
        return x, y, z, c, v * (.94 + .14 * cos(12 * t))
    segment(m, b, a, e, [(0, 12, .5), (.005, 17, .8), (.05, 18.4, .9), (.3, 21.6, 1.02), (.5, 22.4, 1.06), (.7, 21.6, 1.02), (.95, 18.4, .9), (.995, 17, .8), (1, 12, .5)], oak, 26, .98, staves)
    for t, r in ((.06, 19.6), (.27, 22.), (.67, 22.6), (.88, 20.)):
        segment(m, b, a, e, [(t, r, .7), (t + .008, r + .8, 1.15), (t + .06, r + .8, 1.), (t + .068, r, .7)], CAST, 26)
    d = (e - a).normalized()
    n = BACK
    q = frame(a.lerp(e, .5) + n * 22.6, d, d.cross(n) * -1, n)
    gem(m, b, q, 9.5, 12., rim, mix(rim, INK, .3), 2.4)
    gem(m, b, lambda x, z, dd: q(x, z, dd + 2.2), 5.4, 7.4, glow, rim, 2.4)
    top = a.lerp(e, .5) + V((0, 0, 22))
    rod(m, b, top - UP * 2, top + UP * 5, 4., rim, None, 12)
    m.sweep(b, [top + UP * 4, top + V((4, -6, 14)), top + V((-2, -14, 12)), top + V((2, -20, 22))], [1.2, 1.2, 1.2, 1.], 0xd9c08a, 8, 5)
    for s, _ in SIDES:
        m.sweep(b, [V((33, 14 * s, 158)), V((8, 22 * s, 168)), V((-22, 23 * s, 158)), V((-37, 20 * s, 140)), V((-32, 26 * s, 120)), V((6, 31 * s, 108)), V((33, 20 * s, 118))], [(4.4, 1.6)] * 7, HIDE, 10, 4, UP)
    # A coil of line and a short pick, lashed either side.
    c = V((44, 33, 122))
    for k in range(3):
        m.sweep(b, [c + V(((13 - k) * cos(t), k * 3.2, (13 - k) * sin(t))) for t in (tau * i / 16 for i in range(17))], [1.9] * 17, 0xc9a86a, 8, 1)
    for i, (x, y, z) in enumerate(((-46, -9, 118), (-49, 0, 130), (-47, 10, 141))):
        bomb(m, b, (x, y, z), 6.4, rim, glow, False)


def pouches(m, rim):
    """Lockpicks, caltrops and a hammer at the belt."""
    for x, y, w in ((-14, -30, 9), (-6, 32, 9), (14, -33, 8)):
        s = -1 if y < 0 else 1
        q = side_frame(V((x, y + 4 * s, 88)), s)
        prism(m, "Body", q, [(-w, -11), (w, -11), (w * 1.05, 7), (-w * 1.05, 7)], 5, mix(HIDE, 0x8a5a34, .5), LACE, 1.8)
        prism(m, "Body", lambda a, b_, d, q=q: q(a, b_ + 4, d + 1.4), [(-w * 1.1, -4), (0, -8), (w * 1.1, -4), (w * 1.1, 5), (-w * 1.1, 5)], 4.8, HIDE, LACE, 1.)
        stud(m, "Body", q(0, -2.4, 6.8), 1.9, rim)


def leatherapron(m, rim):
    def front(u, v, d):
        x = u * 2 - 1
        z = 88 - v * 46 + 2. * sin(u * 5)
        return V((-22 - 6 * (1 - x * x) - d + 6 * v, x * (17 + 4 * v), z))
    sheet(m, "Body", front, 10, 10, lambda u, v: mix(HIDE, 0x8a5a34, .45), LACE, 1.4, lambda u, v: .84 + .2 * (1 - v) + .08 * sin(u * 17))
    for x in (.2, .8):
        stud(m, "Body", front(x, .06, 2), 2., rim)
