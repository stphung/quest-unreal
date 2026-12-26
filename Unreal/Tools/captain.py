"""The scarred captain of the mercenaries, and a hired hand under a hood.

Loaded by sculpt.py. X forward, Y left and Z up in cm, like the heroes. The
head starts from Rowan's, because a face takes the most work, and is aged,
weathered and scarred here. Clothes, hands and gear belong to the captain.
"""
from importlib.util import module_from_spec, spec_from_file_location
from math import cos, pi, sin, tau
from pathlib import Path

from mathutils import Vector as V, noise

from figure import *

SKIRT_FR, SKIRT_FL, SKIRT_BR, SKIRT_BL = range(20, 24)
STEEL, OILED, WOOL, BRASS = range(10, 14)
FINISHES_HERE = FINISHES + [(.42, .82, .02, .46, .42), (.57, 0, .02, .30, .72),
                            (.93, 0, .02, .10, .80), (.40, .74, .03, .46, .34)]


def bare_head():
    """Rowan's sculpting functions with a copy of their own to change."""
    spec = spec_from_file_location("captain_head", Path(__file__).with_name("rowan.py"))
    head = module_from_spec(spec)
    spec.loader.exec_module(head)
    return head


HEAD_KIT = bare_head()
# A longer, heavier jaw, a flatter crown and hollow temples.
HEAD_KIT.SKULL = tuple((z, rear, front + .5 * bell(z, 201.5, 2.2) - .35 * bell(z, 226., 5.), half * (1. + .055 * bell(z, 203., 4.5) - .03 * bell(z, 224., 4.)),
                        square) for z, rear, front, half, square in HEAD_KIT.SKULL)
# Broken once, and set by nobody.
HEAD_KIT.NOSE = tuple((z, bridge * (1.05 + .13 * bell(z, 215., 1.8)), ridge * 1.17, ala * 1.12) for z, bridge, ridge, ala in HEAD_KIT.NOSE)


SCAR = [1.]


def cut(z):
    """How far to the left the long scar runs at this height, and its width."""
    side = 4.3 + .33 * (z - 217.) * -.42 + .5 * sin(z * .55)
    return side, .34 + .16 * sin(z * 1.3) ** 2


def aged(plain):
    def face(y, z):
        x = plain(y, z)
        if not 198.5 < z < 230.:
            return x
        u = abs(y)
        # Lines of a forehead that has frowned for thirty years.
        for row, z0 in enumerate((222.6, 224.5, 226.3)):
            x -= .22 * bell(z, z0 + .35 * sin(u * .62 + row) - .012 * u * u, .46) * smooth(9., 5.5, u)
        x -= .34 * bell(u, 1.35 + .1 * (z - 219.), .3) * bell(z, 220.2, 1.6)
        # Hollow cheeks, deep folds beside the nose, bags and crow's feet.
        x -= .85 * bell(u, 7.9, 2.3) * bell(z, 207.6, 2.9)
        x -= .33 * bell(u, 3.9 + .62 * (209.2 - z), .42) * bell(z, 206.6, 2.7)
        x -= .20 * bell(z, 213.6 - .07 * (u - 6.) ** 2 * -1., .30) * bell(u, 6.2, 2.6)
        x += .26 * bell(z, 214.4, .6) * bell(u, 6.2, 2.2)
        for ray in (-.5, .05, .62):
            x -= .11 * bell(z, 217.2 + ray * (u - 9.3) * 1.5, .17) * smooth(9.5, 10.4, u) * smooth(12.6, 11.4, u)
        if y > 0 and 201.5 < z < 228.5:
            at, wide = cut(z)
            ends = SCAR[0] * smooth(201.5, 203.5, z) * smooth(228.5, 226., z)
            if not 215.1 < z < 219.2:
                x += ends * (.24 * (bell(y, at - 1.55 * wide, wide * .8) + bell(y, at + 1.55 * wide, wide * .8)) - .42 * bell(y, at, wide))
        return x
    return face


def weathered(y, z, front):
    """Brown skin that has seen more wind than sun lately."""
    u = abs(y)
    tone = mix(rgb(0x54301f), rgb(0x9c6240), .18 + .82 * front)
    tone = mix(tone, rgb(0xb0734b), .34 * bell(u, 3.4, 4.6) * bell(z, 224.6, 3.8))
    tone = mix(tone, rgb(0x6b3c2a), .62 * bell(u, 6., 3.9) * bell(z, 218.9, 1.7))
    tone = mix(tone, rgb(0x5d3427), .55 * bell(u, 6.2, 2.7) * bell(z, 214.2, 1.1))
    tone = mix(tone, rgb(0x8e4f36), .5 * bell(u, 7.6, 2.8) * bell(z, 211.6, 1.9))
    tone = mix(tone, rgb(0xb67a50), .42 * bell(u, 0., .95) * bell(z, 213.8, 3.6))
    tone = mix(tone, rgb(0x8f4b36), .5 * bell(u, 0., 2.7) * bell(z, 210.3, 1.2))
    tone = mix(tone, rgb(0x4b281e), .72 * bell(u, 0., 2.6) * bell(z, 208.9, .42))
    tone = mix(tone, rgb(0x4a2a20), .58 * bell(u, 8., 2.4) * bell(z, 207.4, 2.8))
    for z0 in (222.6, 224.5, 226.3):
        tone = mix(tone, rgb(0x5a3324), .36 * bell(z, z0 + .35 * sin(u * .62) - .012 * u * u, .5) * smooth(9., 5.5, u))
    if 201.3 < z < 207.7:
        m = z - HEAD_KIT.lip_line(y)
        lips = 2.718281828 ** (-(u / 4.4) ** 6)
        tone = mix(tone, rgb(0x71402f if m > 0 else 0x8f5641), .72 * lips * bell(m, -.1, .85))
        tone = mix(tone, rgb(0x27130f), lips * bell(m, 0, .19))
    if y > 0 and 201. < z < 229.:
        at, wide = cut(z)
        ends = SCAR[0] * smooth(201.2, 203.2, z) * smooth(228.8, 226.2, z)
        tone = mix(tone, rgb(0xcf9676), .85 * ends * bell(y, at, wide * .95))
        tone = mix(tone, rgb(0x7a3b2d), .45 * ends * (bell(y, at - 1.9 * wide, wide * .6) + bell(y, at + 1.9 * wide, wide * .6)))
    pores = noise.noise(V((y * 1.9, z * 1.7, 4.))) * .5 + noise.noise(V((y * 4.6, z * 4.4, 9.))) * .5
    tone = V((tone.x * .80, tone.y * .82, tone.z * .92))
    return tone * (1. + .075 * pores + .035 * noise.noise(V((y * .5, z * .45, 2.2))))


HEAD_KIT.face = aged(HEAD_KIT.face)
HEAD_KIT.complexion = weathered


def heavy_brow(m, s):
    """Thick, grey and uneven. The scar has left a gap in the left one."""
    for layer in range(3):
        def arc(u, v):
            a = sin(pi * clamp(u * .94 + .05)) ** .5
            y = 1.6 + 9.1 * u
            z = 218.75 + 1.05 * sin(pi * (u * .9 - .05)) + .28 * u + .16 * layer
            ragged = .30 * noise.noise(V((y * 2.7, layer * 3.1, s * 5.)))
            z += (.5 + 1.95 * a * (1.16 - u) + ragged) * (v - .5)
            d = a * (.12 + (.5 + .17 * layer) * sin(pi * v)) * (1. + .5 * noise.noise(V((y * 3.1 + 3. * v, layer * 2., s * 3.)))) - .03
            if s > 0 and SCAR[0]:
                d -= .9 * bell(y, cut(220.)[0], .5)
            tint = mix(rgb(0x2b2624), rgb(0x9a928a if SCAR[0] else 0x4a342a), .20 + .45 * v + .45 * noise.noise(V((y * 3.1 + 3. * v, layer * 2., s * 3.))))
            return V((HEAD_KIT.face(s * y, z) + d, s * y, z)), tint
        m.patch(96, 8, arc, HAIR, reverse=s < 0, hair=True, control=lambda u, v: (.09, 0.))


HEAD_KIT.brow = heavy_brow


def grizzle(m):
    """Hair cropped to the skull, and a short beard that follows the jaw."""
    face, section = HEAD_KIT.face, HEAD_KIT.section

    def crop(u, v):
        a = (u - .5) * tau
        c, sn = cos(a), sin(a)
        line = 205.2 + 22.3 * smooth(-.42, .84, c) + 7.4 * bell(c, .017, .28) + 2.4 * bell(c, .62, .16) - 3.4 * bell(c, .34, .13)
        line += .35 * noise.noise(V((a * 7., 1., 3.)))
        z = lerp(line, 237.78, v)
        (back, front, width, power), _ = section(z)
        nap = .5 + .5 * noise.noise(V((a * 26., z * 1.15, 0.))) + .25 * noise.noise(V((a * 61., z * 2.9, 5.)))
        lift = smooth(0., .09, v) * (.30 + .42 * nap) + .5 * smooth(.35, .9, v)
        half = (front - back) * .5
        x = (front + back) * .5 + half * (c if c < 0 else c ** power)
        if c > 0:
            x = face(width * sn, z)
        tint = mix(rgb(0x1d1a19), rgb(0x8d8882), clamp(.06 + .78 * nap - .14 * v + .16 * bell(abs(sn), 1., .3)))
        edge = smooth(.0, .085, v + .05 * noise.noise(V((a * 34., 3., 1.))))
        tint = mix(weathered(width * sn, z, smooth(-.1, .7, c)), tint, edge)
        lift = lift * edge - .10 * (1. - edge)
        return V((x + c * lift, sn * (width + lift), z + .9 * v * v)), tint
    m.patch(230, 54, crop, HAIR, loop=True, hair=True)

    def beard(u, v):
        a = (u - .5) * 2. * 1.42
        c, sn = cos(a), sin(a)
        # From under the chin up to the cheek, and higher toward the ear.
        high = 204.2 + 9.4 * smooth(.80, .12, c) + .5 * noise.noise(V((a * 6., 2., 0.)))
        z = lerp(197.2 + 2.6 * abs(sn), high, v)
        (back, front, width, power), _ = section(max(z, 198.3))
        y = width * sn
        base = face(y, max(z, 199.)) if c > .02 else (front + back) * .5 + (front - back) * .5 * c
        nap = .5 + .5 * noise.noise(V((a * 21., z * .9, 7.))) + .3 * noise.noise(V((a * 47., z * 2.1, 2.)))
        mouth = bell(y, 0., 4.6) * smooth(203.0, 204.0, z)
        lift = (.18 + 1.15 * smooth(0., .25, v) * smooth(1., .72, v) + .45 * nap * smooth(1., .8, v)) * (1. - .96 * mouth) - .12
        lift += .85 * bell(z, 200.4, 2.3) * bell(y, 0., 6.)
        chin = bell(y, 0., 4.4) * bell(z, 200.6, 3.)
        tint = mix(rgb(0x231f1e), rgb(0xa39d96), clamp(.04 + .66 * nap + .38 * chin))
        # Short stubble at the cheek, before the beard proper.
        edge = smooth(1., .80, v + .09 * noise.noise(V((a * 31., 5., 1.))) + .05 * noise.noise(V((a * 9., 1., 1.))))
        tint = mix(weathered(y, z, clamp(c + .2)), tint, .12 + .88 * edge)
        lift = lift * edge - .12 * (1. - edge)
        return V((base + lift * max(c, .1), y + lift * sn, z - .8 * smooth(.3, 0., v))), tint
    m.patch(170, 46, beard, HAIR, hair=True)

    for s in (-1, 1):
        def lip(u, v):
            y = lerp(.12, 6.6, u)
            z = 207.35 - .055 * y * y * .62 - 1.5 * smooth(.6, 1., u) + (1.55 - .75 * u) * (v - .42)
            strand = noise.noise(V((y * 5.2 + z * 1.1, z * .5, s * 3.)))
            d = (.18 + .72 * sin(pi * v)) * sin(pi * clamp(.12 + .86 * u)) ** .6 * (1. + .35 * strand)
            return V((face(s * y, z) + d, s * y, z)), mix(rgb(0x3a3330), rgb(0xaaa39c), .42 + .5 * strand + .2 * v)
        m.patch(54, 10, lip, HAIR, reverse=s < 0, hair=True)


def eyes(m, start):
    """One brown eye. The other has been blind since the scar."""
    for i in range(start, len(m.vertices)):
        if m.finishes[i] != IRIS_WET:
            continue
        r, g, b, _ = m.dyes[4 * i:4 * i + 4]
        grey = .2126 * r + .7152 * g + .0722 * b
        # Whatever is neither the white nor a highlight belongs to the iris.
        ring = smooth(.62, .34, min(r, g, b))
        if m.vertices[i].y > 0 and SCAR[0]:
            new = V((.24, .27, .28)) * (.6 + .9 * grey ** .5)
        else:
            new = V((.17, .062, .018)) * (.25 + 2.1 * grey ** .7)
        old = V((r, g * .97, b * .9)) * .70
        m.dyes[4 * i:4 * i + 3] = old.lerp(new, ring)


def ears(m, start):
    """They come with the paler skin of another person."""
    for i in range(start, len(m.vertices)):
        p = m.vertices[i]
        if m.finishes[i] == SKIN and abs(p.y) > 11.6 and p.x < 17. and 203. < p.z < 223.:
            for k, tone in enumerate((.60, .50, .47)):
                m.dyes[4 * i + k] *= tone


def neck(m):
    rows = ((176, 5, 22, 15), (185, 5.6, 17.5, 13.4), (192, 6.8, 13.6, 11.6), (197, 8.2, 11.6, 11.),
            (204, 10.8, 11.2, 11.6), (210, 12.4, 10.3, 10.8), (214, 13, 6.4, 7.6))

    def throat(u, v):
        z = lerp(176., 214., v)
        x, width, depth = through(rows, z)
        a = tau * (u - .5)
        c, sn = cos(a), sin(a)
        tendon = bell(abs(a), lerp(.22, 1.3, clamp((z - 186) / 19)), .2) * bell(z, 195, 9)
        crease = .22 * bell(z, 199.5 + .8 * c, .4) + .18 * bell(z, 195.8 + .6 * c, .4)
        tone = mix(rgb(0x3b2118), rgb(0x8b563a), .5 + .28 * c + .16 * tendon) * (1. - .55 * smooth(196., 205., z) * (.7 + .3 * c))
        r = 1.05 * tendon + .5 * bell(z, 197.4, 1.9) * bell(a, 0, .3) - crease
        return V((x + (depth + r) * c, (width + r) * sn, z)), tone
    m.patch(64, 40, throat, SKIN, NECK, loop=True)


def tube(m, path, radii, finish, region, tints, columns=18, rows=None, flat=1., bump=None):
    """A bent tube through the points, such as a finger, a strap or a pipe."""
    path = [V(p) for p in path]
    rows = rows or 6 * (len(path) - 1)
    up = V((0., 0., 1.)) if abs((path[-1] - path[0]).normalized().z) < .8 else V((1., 0., 0.))

    def skin(u, v):
        p = cubic(path, v)
        along = (cubic(path, min(v + .01, 1.)) - cubic(path, max(v - .01, 0.))).normalized()
        side = along.cross(up).normalized()
        high = side.cross(along)
        r = cubic([V((q, 0., 0.)) for q in radii], v).x
        a = tau * u
        more = bump(u, v) if bump else 0.
        tone = mix(rgb(tints[0]), rgb(tints[1]), .5 + .4 * sin(a) + .5 * more)
        return p + side * (cos(a) * r) + high * (sin(a) * (r * flat)) + (side * cos(a) + high * sin(a)) * more, tone
    m.patch(columns, rows, skin, finish, region, loop=True)


def plate(m, sample, thick, finish, region, columns, rows, low, high, trim=None):
    """A curved sheet with a rolled edge. The sample gives a point and its outside."""
    def skin(u, v):
        # Across the front, around the edge and back behind it.
        rim = min(u, 1. - u, v, 1. - v)
        p, n = sample(u, v)
        roll = bell(rim, .035, .028)
        dent = .16 * noise.noise(p * .21) + .08 * noise.noise(p * .55)
        shine = .5 + .38 * n.z + .16 * n.x + .5 * dent
        tone = mix(rgb(low), rgb(high), clamp(shine))
        if trim is not None:
            tone = mix(tone, rgb(trim), smooth(.075, .055, rim))
        tone = tone * (1. - .45 * bell(rim, .088, .012))
        return p + n * (thick * smooth(0., .03, rim) + roll * .75 + dent), tone
    m.patch(columns, rows, skin, finish, region)


BODY = ((100, .5, 25.5, 20.), (110, .4, 26.4, 20.6), (118, .2, 25., 19.8), (126, .4, 24.6, 20.4), (138, 1.2, 26.4, 21.4),
        (150, 2.2, 28.8, 23.), (162, 3.2, 32., 24.4), (171, 4., 33.4, 24.), (178, 4., 31., 21.4), (184, 4.2, 24.6, 17.6),
        (189, 5., 17.6, 14.6), (194, 6., 14.2, 12.8))
ARM = {1: ((2., 31., 178.), (-1., 40., 134.), (12., 45., 95.)), -1: ((2., -31., 178.), (-1., -40., 134.), (12., -45., 95.))}


def coat(m, hired):
    """A long oiled coat, belted at the waist, worn over wool and mail."""
    low, high = (0x1c1511, 0x5e4431) if not hired else (0x1b1d1e, 0x4b4a42)
    body = BODY

    def folds(a, z):
        w = 1.15 * sin(3. * a + .07 * z + 1.4 * sin(.05 * z)) * bell(z, 128., 13.)
        w += .85 * sin(.31 * z + 2.2 * a + 1.6 * cos(2. * a)) * bell(z, 136., 16.)
        w += .7 * sin(.24 * z - 3.1 * a) * bell(z, 160., 14.) * smooth(.4, 1.2, abs(a))
        return w + .55 * noise.noise(V((a * 3.1, z * .09, 2.))) + .16 * noise.noise(V((a * 13., z * .41, 6.)))

    def jacket(u, v):
        z = lerp(100., 194., v)
        x, width, depth = through(body, z)
        a = tau * (u - .5)
        c, sn = cos(a), sin(a)
        fold = folds(a, z)
        # The right side closes over the left, with a stitched edge.
        over = smooth(-.19, -.13, a) * smooth(2.4, .3, a)
        edge = bell(a, -.155, .016)
        stitch = bell(a, -.095, .008) + bell(abs(a), 1.42, .01) + bell(abs(a), 2.2, .008)
        r = fold + 1.25 * over - .3 * stitch
        wear = noise.noise(V((x * .11 + sn * 4., sn * 3.4, z * .10))) + .6 * noise.noise(V((sn * 9., c * 9., z * .33)))
        tone = mix(rgb(low), rgb(high), clamp(.36 + .15 * c + .17 * fold + .20 * wear + .4 * edge + .16 * smooth(166., 184., z)))
        return V((x + (depth + r) * c, (width + r) * sn, z)), tone * (1. - .5 * stitch - .32 * bell(z, 119., 3.2))
    m.patch(150, 96, jacket, OILED, TORSO, loop=True)

    for z in (126., 137., 148., 159.):
        for a in (-.42, .16):
            x, width, depth = through(body, z)
            middle = V((x + (depth + folds(a, z) + 1.3) * cos(a), (width + 1.3) * sin(a), z))

            def button(u, v, middle=middle, a=a):
                b, t = tau * u, v * pi * .5
                up, side = V((0., 0., 1.)), V((-sin(a), cos(a), 0.))
                return (middle + (up * sin(b) + side * cos(b)) * (1.7 * cos(t)) + V((cos(a), sin(a), 0.)) * (.95 * sin(t)),
                        mix(rgb(0x3c2c14), rgb(0xa9854a), .3 + .6 * v))
            m.patch(16, 6, button, BRASS if not hired else HIDE, TORSO, loop=True)

    # Four skirts, split in front, behind and at the hips, so that legs can
    # walk between them.
    for part, s, front in ((SKIRT_FR, -1, True), (SKIRT_FL, 1, True), (SKIRT_BR, -1, False), (SKIRT_BL, 1, False)):
        def skirt(u, v, inside=0.):
            a = lerp(.09, 1.60, u) if front else lerp(1.52, 3.10, u)
            if front and s < 0:
                a = lerp(-.02, 1.60, u)
            z = lerp(119., 47. + (0. if front else -4.) + 1.4 * sin(5. * a), v)
            flare = 1. + .30 * v + .10 * v * v
            wave = (1.1 + 2.8 * v) * sin(5.2 * a + (.7 if front else 2.) + .5 * v) * smooth(0., .4, v)
            r = wave + .5 * noise.noise(V((a * 4., z * .08, part))) + .14 * noise.noise(V((a * 17., z * .37, part)))
            c, sn = cos(a), sin(a)
            hem = smooth(.955, .97, v)
            edge = max(bell(u, .02, .012), bell(u, .98, .012))
            stitch = max(bell(u, .055, .006), bell(u, .945, .006), bell(v, .94, .005))
            out = r + .5 * hem + .5 * edge - .25 * stitch - inside
            mud = smooth(.72, 1., v + .1 * noise.noise(V((a * 6., 0., part))))
            wear = noise.noise(V((c * 5., sn * 5., z * .11)))
            tone = mix(rgb(low), rgb(high), clamp(.40 + .13 * c + .10 * wave / (1. + 2. * v) + .20 * wear + .35 * edge))
            tone = mix(tone, rgb(0x4d4238), .55 * mud) * (1. - .5 * stitch) * (.45 if inside else 1.)
            return V((.3 + (20.2 * flare + out) * c, s * (25.3 * flare + out) * sn, z)), tone
        m.patch(46, 58, skirt, OILED, part, reverse=s > 0)
        m.patch(30, 30, lambda u, v: skirt(u, v, .7), WOOL, part, reverse=s < 0)

    # A belt with a worn buckle, and a second one that hangs for the lantern.
    def belt(u, v):
        a = tau * (u - .5)
        z = 119.2 + 6.4 * (v - .5) + .5 * sin(a)
        c, sn = cos(a), sin(a)
        r = 1.75 + .55 * sin(pi * v) + .10 * noise.noise(V((a * 9., v * 6., 1.)))
        tone = mix(rgb(0x20120c), rgb(0x7a4c2c), .3 + .3 * sin(pi * v) + .25 * noise.noise(V((a * 6., v * 3., 0.))))
        return V((.2 + (19.8 + r) * c, (25. + r) * sn, z)), tone * (1. - .55 * max(bell(v, .13, .05), bell(v, .87, .05)))
    m.patch(96, 12, belt, HIDE, PELVIS, loop=True)
    for s in (-1, 1):
        tube(m, [(23.2, s * 3.9, 115.), (23.6, s * 4.1, 119.2), (23.2, s * 3.9, 123.4)], (.8, .85, .8), BRASS, PELVIS, (0x5b431c, 0xd9ad5c))
    for z in (115., 123.4):
        tube(m, [(23.2, -3.9, z), (23.7, 0., z), (23.2, 3.9, z)], (.8, .85, .8), BRASS, PELVIS, (0x5b431c, 0xd9ad5c))
    tube(m, [(23.4, -3.9, 119.2), (24.3, 0., 119.3), (23.3, 5.6, 119.2)], (.6, .55, .3), BRASS, PELVIS, (0x5b431c, 0xd9ad5c))


PELVIS, MANTLE = 24, 25


def sleeves(m, hired):
    low, high = (0x1f1813, 0x64492f) if not hired else (0x26282a, 0x55534a)
    for s in (-1, 1):
        root, elbow, wrist = (V(p) for p in ARM[s])
        axis, out = (elbow - root).normalized(), (wrist - elbow).normalized()
        zone, fore = (ARM_R, ELBOW_R) if s < 0 else (ARM_L, ELBOW_L)

        def cloth(start, end, girth, region, columns, rows, slack, dyes, dye=OILED, seam=True):
            """A sleeve. Folds run across it where it bends, and along it elsewhere."""
            line = (end - start).normalized()
            front = V((0., 1., 0.)).cross(line).normalized()
            side = line.cross(front)

            def skin(u, v):
                a = tau * u
                w = through(girth, v)[0]
                p = start.lerp(end, v)
                q = V((cos(a) * 1.6, sin(a) * 1.6, v * 5. + s * 3.))
                pinch = bell(v, slack, .16)
                ring = sin(24. * v + 1.9 * sin(a) + 2.2 * noise.noise(q)) * pinch
                long = sin(3. * a + 4. * v + 2. * noise.noise(q * .7)) * (1. - pinch)
                r = .85 * ring + .55 * long + .5 * noise.noise(q * 2.1) + .13 * noise.noise(q * 9.)
                sew = bell(u, .62, .006) if seam else 0.
                wear = noise.noise(q * 1.3 + V((7., 0., 0.))) + .5 * noise.noise(q * 5.)
                tone = mix(rgb(dyes[0]), rgb(dyes[1]), clamp(.40 + .20 * r + .22 * wear + .10 * cos(a)))
                return p + (front * cos(a) + side * sin(a)) * (w + r - .4 * sew), tone * (1. - .45 * sew)
            m.patch(columns, rows, skin, dye, region, loop=True)
        cloth(root - axis * 3., elbow + axis * 6.5, ((0., 4., 0), (.12, 11., 0), (.28, 13.7, 0), (.55, 12.4, 0), (.85, 11.4, 0), (.95, 10.8, 0), (1., 7., 0)),
              zone, 44, 64, .82, (low, high))
        cloth(elbow - out * 4., elbow.lerp(wrist, .92), ((0., 8., 0), (.1, 10.7, 0), (.35, 10.6, 0), (.8, 8.9, 0), (1., 8.3, 0)), fore, 44, 54, .12, (low, high))
        # A turned cuff over the glove.
        cloth(elbow.lerp(wrist, .60), elbow.lerp(wrist, .95),
              ((0., 9.2, 0), (.06, 10.6, 0), (.12, 10.5, 0), (.5, 10.9, 0), (.9, 11.5, 0), (.96, 11.3, 0), (1., 9.6, 0)), fore, 44, 30, .5,
              (0x33211a, 0x7c5a41) if not hired else (0x34302a, 0x6a6152), OILED, False)
        hand(m, s, wrist, out)


def hand(m, s, wrist, along, size=1.26):
    """A gloved fist around a bar that lies across the palm, front to back."""
    region = HAND_R if s < 0 else HAND_L
    inward = V((0., -s, 0.))
    inward = (inward - along * inward.dot(along)).normalized()
    front = along.cross(inward) * (1. if along.cross(inward).x > 0 else -1.)
    dark, light = 0x2c1a11, 0x80553a

    def at(a, f, i):
        return wrist + (along * a + front * f + inward * i) * size

    def palm(u, v):
        a = tau * u
        w, d = through(((0., 5.2, 4.9), (.18, 5.0, 4.4), (.5, 5.9, 3.9), (.82, 6.1, 3.5), (1., 5.0, 2.6)), v)
        crease = .22 * sin(9. * v * pi + 2. * sin(a)) * smooth(.35, .05, v)
        r = crease + .16 * noise.noise(V((a * 2., v * 5., s)))
        knuckles = .5 * bell(v, .86, .1) * max(0., cos(a - pi / 2.) * -1.) * (.6 + .4 * cos(4. * pi * cos(a)))
        p = at(lerp(-5.5, 12.4, v), (w + r) * cos(a), (d + r + knuckles) * sin(a) - 1.2 * v)
        return p, mix(rgb(dark), rgb(light), clamp(.42 - .28 * sin(a) + .5 * r + .4 * knuckles))
    m.patch(40, 30, palm, HIDE, region, loop=True)
    for k in range(4):
        f = 4.7 - 3.1 * k
        long = (1., 1.07, 1.02, .86)[k]
        path = [at(10.4, f, -2.2), at(13.6, f * .98, -2.4), at(16.2 * long + .4, f * .96, .5), at(15.6 * long, f * .95, 4.2),
                at(12.2, f * .95, 5.6), at(9.6, f * .95, 4.6)]
        tube(m, path, tuple(size * 1.13 * r for r in (1.75, 1.9, 1.76, 1.66, 1.56, 1.1)), HIDE, region, (dark, light), 14, 30,
             bump=lambda u, v: .13 * (bell(v, .24, .03) + bell(v, .52, .03)) + .10 * sin(38. * v) * bell(v, .4, .3))
    tube(m, [at(2.6, 4.6, .6), at(6.2, 7.0, 3.0), at(9.6, 6.9, 5.6), at(12.4, 4.2, 7.4), at(13.3, 1.7, 7.5)],
         tuple(size * r for r in (2.5, 2.4, 2.1, 1.85, 1.3)), HIDE, region, (dark, light), 16, 26, bump=lambda u, v: .12 * bell(v, .55, .04))


def legs(m):
    for s in (-1, 1):
        rows = ((10, 0., 8.6, 8.4), (24, 0., 9.6, 9.2), (40, 1.2, 12.2, 11.6), (54, 1.8, 12., 11.6), (64, 2.6, 13., 12.2),
                (74, 2.2, 13.8, 13.), (92, 1., 13.4, 11.4), (108, .4, 12., 9.), (120, 0., 10., 8.))

        def breeches(u, v):
            a = tau * u
            z = lerp(46., 120., v)
            x, w, h = through(rows, z)
            y = s * lerp(16.4, 13., smooth(14., 116., z))
            pull = sin(.45 * z + 2.2 * cos(a) + s) * (.5 * bell(z, 66., 9.) + .25) + .4 * noise.noise(V((cos(a) * 2., sin(a) * 2., z * .09)))
            tone = mix(rgb(0x191a1d), rgb(0x47464a), .42 + .2 * cos(a) + .22 * pull)
            return V((x + (w + pull) * cos(a), y + (h + pull) * sin(a), z)), tone
        m.patch(40, 50, breeches, WOOL, REAR if s < 0 else LEAD, loop=True)

        boot = ((4., 3., 9.4, 9.), (12, 0., 10., 9.2), (18, -.6, 9.7, 9.2), (30, -.6, 10.9, 10.4), (46, .8, 13.2, 12.6), (56, 1.4, 13.6, 13.))

        def shaft(u, v):
            a = tau * u
            z = lerp(8., 57., v)
            x, w, h = through(boot, z)
            y = s * lerp(16.4, 13., smooth(14., 116., z))
            fold = .75 * sin(.62 * z + 1.7 * cos(a)) * bell(z, 19., 8.) + .3 * noise.noise(V((cos(a) * 3., sin(a) * 3., z * .13)))
            top = .9 * smooth(.88, .92, v)
            strap = 1.1 * max(smooth(.44, .46, v) * smooth(.53, .51, v), smooth(.72, .74, v) * smooth(.81, .79, v))
            r = fold + top + strap
            tone = mix(rgb(0x140d0a), rgb(0x573822), clamp(.36 + .16 * cos(a) + .25 * fold + .20 * strap + .15 * top))
            tone = mix(tone, rgb(0x5a4d41), .5 * smooth(20., 8., z))
            return V((x + (w + r) * cos(a), y + (h + r) * sin(a), z)), tone
        m.patch(48, 60, shaft, OILED, SHOE_R if s < 0 else SHOE_L, loop=True)

        def foot(u, v):
            a = tau * u
            x = lerp(-10., 27.5, v)
            w, h, low = through(((0., 3., 4., 6.), (.07, 6.6, 8.2, 7.), (.28, 8., 9.4, 8.), (.5, 7.8, 7.4, 6.6), (.72, 9., 5.7, 5.4), (.9, 7.8, 4.5, 4.6),
                                 (1., 2.6, 2.2, 4.)), v)
            c, sn = cos(a), sin(a)
            z = max(low + h * sn, 1.4)
            crease = .35 * sin(1.5 * x) * bell(v, .56, .1) * max(sn, 0.)
            sole = smooth(3.4, 2.6, z)
            tone = mix(rgb(0x140d0a), rgb(0x4f3421), clamp(.3 + .4 * sn + .4 * crease)) * (1. - .55 * sole)
            y = s * (16.6 + 2.2 * v) + (w + .7 * sole) * c
            return V((x, y, z - .8 + crease)), mix(tone, rgb(0x5a4d41), .45)
        m.patch(40, 46, foot, OILED, SHOE_R if s < 0 else SHOE_L, loop=True, reverse=True)


def armor(m):
    """A gorget, one shoulder of plates and the straps that hold them."""
    def gorget(u, v):
        a = lerp(-1.2, 1.2, u)
        z = lerp(168. + 7. * abs(sin(a)) ** 1.5, 187., v)
        x, w, d = through(BODY, z)
        lift = 2.6 + 1.6 * bell(v, 1., .2)
        p = V((x + (d + lift) * cos(a), (w + lift) * sin(a), z))
        return p, V((cos(a), sin(a), .5)).normalized()
    plate(m, gorget, 1.1, STEEL, TORSO, 64, 24, 0x1e2226, 0x8b9094, 0x9c7a3f)
    for k in range(4):
        def lame(u, v):
            a = lerp(-1.45, 1.75, u)
            tilt = lerp(.98, .30, v) - .40 * k + .12
            r = 20.4 + .5 * k
            n = V((sin(a) * cos(tilt), cos(a) * cos(tilt), sin(tilt)))
            p = V((1.4, 31.4, 172.4 - 1.7 * k)) + V((n.x * (r + 1.), n.y * (r - 1.4), n.z * (r - .4)))
            return p, n
        plate(m, lame, .9, STEEL, ARM_L, 50, 14, 0x1c2024, 0x92979a, 0x9c7a3f if k == 0 else None)
    # A strap over the chest, with pouches.
    path = [(3., 26., 183.), (29., 20., 178.), (33., 9., 166.), (30., -4., 150.), (25.4, -17., 134.), (15., -26., 124.), (-4., -27.5, 121.)]
    back = [(3., 26., 181.), (-14., 18., 176.), (-23.8, 4., 160.), (-22.2, -12., 140.), (-4., -27.5, 121.)]
    for run in (path, back):
        def strap(u, v, run=[V(p) for p in run]):
            p = cubic(run, v)
            along = (cubic(run, min(1., v + .01)) - cubic(run, max(0., v - .01))).normalized()
            out = V((p.x - 2., p.y, 0.)).normalized()
            wide = along.cross(out).normalized()
            q = p + wide * (3.0 * (2. * u - 1.)) + out * (.7 + .55 * sin(pi * u))
            line = max(bell(u, .14, .05), bell(u, .86, .05))
            return q, mix(rgb(0x24140d), rgb(0x86562f), .4 + .3 * noise.noise(q * .3)) * (1. - .5 * line)
        m.patch(10, 60, strap, HIDE, TORSO)
    for t, (w, h) in ((.47, (4.4, 5.2)), (.62, (4., 4.8))):
        middle = cubic([V(p) for p in path], t)
        out = V((middle.x - 2., middle.y, 0.)).normalized()
        wide = V((0., 0., 1.)).cross(out).normalized()

        def pouch(u, v):
            a, b = tau * u, pi * (v - .5)
            c, sn, e = cos(a), sin(a), cos(b)
            box = (abs(c) ** 5 + abs(sn) ** 5) ** -.2
            flap = .45 * smooth(-.1, 0., sin(b))
            p = middle + out * (2.6 + (2.6 + flap) * e * box * c) + wide * ((w + flap) * e ** .5 * box * sn) + V((0., 0., h * sin(b) - 1.5))
            return p, mix(rgb(0x2a180f), rgb(0x8c5b34), .45 + .3 * c + .2 * flap) * (1. - .6 * bell(sin(b), -.06, .05))
        m.patch(36, 22, pouch, HIDE, TORSO, loop=True)
    # Rolled maps in a case on the back.
    a, b = V((-27., -21., 140.)), V((-25., 17., 187.))
    tube(m, [a, a.lerp(b, .33), a.lerp(b, .66), b], (6., 6.2, 6.2, 6.), HIDE, TORSO, (0x2a170e, 0x7c4c2b), 28, 30,
         bump=lambda u, v: .5 * (bell(v, .06, .02) + bell(v, .93, .02) + bell(v, .3, .015) + bell(v, .7, .015)))
    for k, (dx, dy, r, more) in enumerate(((-1.6, 1.6, 2.1, 9.), (2., -.6, 1.7, 6.), (-.4, -2.4, 1.5, 12.))):
        off = V((dx, dy * .77, -dy * .63))
        along = (b - a).normalized()
        tube(m, [b + off - along * 4., b + off + along * more], (r, r), WOOL, TORSO, (0x8b744e, 0xe0cba0), 16, 4)


def scarf(m, dye):
    """Wound twice around the neck, with an end tucked into the coat."""
    def wrap(z0, turn, seed, fat, region):
        def cloth(u, v):
            a, b = tau * u, tau * v
            c, sn = cos(a), sin(a)
            z = z0 + turn * sin(a + .6) - 1.9 * c
            x, w, d = through(BODY, min(z, 194.))
            q = V((c * 1.5, sn * 1.5, seed))
            slack = fat * (1. + .22 * sin(2. * a + seed) + .3 * noise.noise(q * 1.4))
            # Pleats follow the cloth around the neck and cross each other.
            pleat = .50 * sin(5. * b + 2.4 * a + seed + 2. * noise.noise(q)) + .26 * sin(9. * b - 3. * a) + .4 * noise.noise(V((c * 4., sn * 4., b + seed)))
            weave = .05 * sin(150. * a) * sin(24. * b)
            r = slack + pleat + weave
            out = slack * .72 + r * cos(b)
            p = V((x + (d + out) * c, (w + out) * sn, z + 1.15 * r * sin(b)))
            tone = mix(rgb(dye[0]), rgb(dye[1]), clamp(.42 + .34 * pleat + .2 * sin(b) + .3 * noise.noise(V((c * 3., sn * 3., b * 2.)))))
            return p, tone
        return cloth
    m.patch(150, 44, wrap(184.6, 1.6, 1., 3.5, TORSO), WOOL, TORSO, loop=True, reverse=True)
    m.patch(150, 44, wrap(190.8, -1.8, 4., 3.3, NECK), WOOL, TORSO, loop=True, reverse=True)

    def tail(u, v):
        z = lerp(186., 146. + 1.2 * sin(u * 19.), v)
        x, w, d = through(BODY, z)
        wave = sin(3.3 * pi * u + 1.6 * v)
        a = lerp(-.42, -.08, u) - .10 * v
        r = 6.4 + .8 * wave * (.4 + v) + .3 * noise.noise(V((u * 4., v * 6., 1.))) - 2.6 * smooth(.12, 0., v)
        tone = mix(rgb(dye[0]), rgb(dye[1]), clamp(.42 + .3 * wave + .2 * noise.noise(V((u * 5., v * 9., 4.)))))
        return V((x + (d + r) * cos(a), (w + r) * sin(a), z)), tone * (1. - .45 * bell(v, .95, .012))
    m.patch(30, 46, tail, WOOL, TORSO, reverse=True)


def mantle(m, low, high):
    """A short cape of heavy cloth. It carries the rain past the shoulders."""
    def cape(u, v, inner=0.):
        a = lerp(.40, tau - .40, u)
        c, sn = cos(a), sin(a)
        long = 1. - .16 * bell(a, .4, .5) - .16 * bell(a, tau - .4, .5)
        # Down over the shoulder and then almost straight.
        fall = through(((0., 0., 0.), (.2, 10., 3.6), (.42, 25., 9.5), (.62, 33., 20.), (1., 36.5, 46.)), v)
        wide = 14. + fall[0]
        deep = 13.6 + (.62 if c < 0 else .56) * fall[0]
        # Square shoulders, not the edge of a plate.
        square = (abs(c) ** 2.6 + abs(sn) ** 2.6) ** (-1. / 2.6)
        wide, deep = wide * (1. + .3 * (square - 1.)), deep * square
        fold = sin(9. * a + 1.7 * sin(2. * a) + 1.4 * v) * smooth(.3, 1., v)
        r = 1.9 * fold + .7 * noise.noise(V((a * 2., v * 4., 3.))) + .16 * noise.noise(V((a * 14., v * 17., 3.))) - inner
        hem = bell(v, .965, .012)
        p = V((4.8 + (deep + r) * c, (wide + r) * sn, 190. - fall[1] * long + .3 * r))
        tone = mix(rgb(low), rgb(high), clamp(.42 + .30 * fold * smooth(.3, 1., v) + .22 * noise.noise(V((a * 4., v * 7., 8.))) + .12 * c))
        return p, tone * (1. - .45 * hem) * (.4 if inner else 1.)
    m.patch(170, 46, cape, WOOL, MANTLE)
    m.patch(110, 22, lambda u, v: cape(u, .3 + .7 * v, .9), WOOL, MANTLE, reverse=True)


def hood(m):
    """A deep wool hood over a masked face, for people who stay in the dark."""
    def cowl(u, v, inner=0.):
        a = lerp(-2.62, 2.62, u)  # Zero is the crown, the ends meet under the chin.
        back = lerp(33.5, -15., v ** .8)
        w, h = through(((0., 13.4, 13.8), (.12, 16.4, 20.5), (.4, 20.4, 25.6), (.7, 19.6, 24.), (.9, 12., 14.), (1., 1.2, 1.4)), v)
        fold = .9 * sin(5. * a + 6. * v) * smooth(0., .35, v) + .8 * noise.noise(V((a * 1.6, v * 4., 3.))) + .2 * noise.noise(V((a * 7., v * 15., 3.)))
        r = fold - inner + 1.1 * bell(v, .025, .018)
        low = smooth(1.6, 2.62, abs(a))
        y = (w + r) * sin(a) * (1. + .12 * low)
        z = 216.5 + (h + r) * cos(a) - 6. * low + 2.6 * bell(a, 0., .4) * (1. - v)
        x = back - 5. * low * (1. - v) - 3.5 * bell(a, 0., .8) * (1. - v)
        tone = mix(rgb(0x1b1e1e), rgb(0x56564b), clamp(.40 + .26 * fold + .12 * cos(a)))
        return V((x, y, z)), tone * (.35 if inner else 1.) * (1. - .4 * bell(v, .07, .012))
    m.patch(110, 56, cowl, WOOL, HEAD)
    m.patch(50, 20, lambda u, v: cowl(u, v * .9, 1.1), WOOL, HEAD, reverse=True)

    def mask(u, v):
        a = (u - .5) * 2.7
        z = lerp(194.5, 214.2 - 1.3 * a * a, v)
        (rear, front, width, power), (bridge, *_) = HEAD_KIT.section(max(z, 198.3))
        y = (width + 2.) * sin(a)
        x = (front + rear) * .5 + ((front - rear) * .5 + 2.7) * cos(a) + 4.2 * bell(y, 0., 3.4) * bell(z, 210.5, 3.4)
        fold = .35 * sin(1.7 * z + 2. * a) + .3 * noise.noise(V((y * .4, z * .5, 1.)))
        return V((x + fold, y, z)), mix(rgb(0x241d1a), rgb(0x6d5a48), .45 + .4 * fold)
    m.patch(60, 26, mask, WOOL, HEAD)


def pack(m):
    def bag(u, v):
        a, b = tau * u, pi * (v - .5)
        c, sn, e = cos(a), sin(a), max(cos(b), 0.) ** .45
        box = (abs(c) ** 4 + abs(sn) ** 4) ** -.25
        lump = .9 * noise.noise(V((c * 1.6, sn * 1.6, b * 1.4))) + .3 * noise.noise(V((c * 5., sn * 5., b * 4.)))
        p = V((-33. + (10. * e * box + lump) * c, (17. * e * box + lump) * sn, 158. + 22. * sin(b)))
        return p, mix(rgb(0x2b2a20), rgb(0x736a4c), .45 + .25 * sin(b) + .3 * lump)
    m.patch(60, 36, bag, WOOL, TORSO, loop=True)
    tube(m, [(-34., -23., 184.), (-37., -8., 185.6), (-37., 8., 185.6), (-34., 23., 184.)], (5.6, 6.2, 6.2, 5.6), WOOL, TORSO, (0x3a1c18, 0x8d4c38), 24, 26,
         bump=lambda u, v: .25 * sin(9. * tau * u * .5 + 14. * v))
    for y in (-13., 13.):
        tube(m, [(-42., y, 142.), (-44.5, y, 160.), (-42., y, 176.), (-36., y, 190.6), (-30., y, 186.)], (1.1, 1.1, 1.1, 1.1, 1.), HIDE, TORSO,
             (0x23140d, 0x7c4e2b), 10, 30, 1.)
        side = 1 if y > 0 else -1
        tube(m, [(-24., side * 13., 176.), (-6., side * 21., 187.), (15., side * 22., 180.), (24., side * 21., 164.), (15., side * 27., 146.), (-12., side * 24., 138.)],
             (1.8, 2.2, 2.4, 2.2, 1.9, 1.6), HIDE, TORSO, (0x23140d, 0x7c4e2b), 14, 40, .8)


def skeleton():
    bones = [
        ('Root', (0, 0, 0), (0, 0, 28), None),
        ('Pelvis', (0, 0, 116), (0, 0, 134), 'Root'),
        ('Spine', (0, 0, 134), (3, 0, 158), 'Pelvis'),
        ('Chest', (3, 0, 158), (5, 0, 181), 'Spine'),
        ('Neck', (6, 0, 184), (11, 0, 201), 'Chest'),
        ('Head', (11, 0, 201), (14, 0, 238), 'Neck'),
        ('Blink', (26, 0, 217), (26, 0, 219), 'Head'),
        ('Focus', (28, 0, 217), (28, 0, 219), 'Head'),
        ('Jaw', (15, 0, 209), (29, 0, 201), 'Head')]
    for side, s in (('R', -1), ('L', 1)):
        root, elbow, wrist = ARM[s]
        bones += [('Clavicle' + side, (5, s * 6, 177), root, 'Chest'), ('Arm' + side, root, elbow, 'Clavicle' + side),
                  ('Forearm' + side, elbow, wrist, 'Arm' + side),
                  ('Hand' + side, wrist, (wrist[0] + 4, wrist[1] + s, wrist[2] - 14), 'Forearm' + side),
                  ('Thigh' + side, (0, s * 13, 116), (2, s * 15, 64), 'Pelvis'),
                  ('Calf' + side, (2, s * 15, 64), (-1, s * 16.4, 14), 'Thigh' + side),
                  ('Foot' + side, (-1, s * 16.4, 14), (14, s * 18, 5), 'Calf' + side),
                  ('Toe' + side, (14, s * 18, 5), (27, s * 18, 4), 'Foot' + side),
                  ('SkirtF' + side, (12, s * 12, 117), (17, s * 16, 48), 'Pelvis'),
                  ('SkirtB' + side, (-12, s * 12, 117), (-20, s * 16, 44), 'Pelvis')]
    return bones


def sculpt(name):
    hired = name != 'Captain'
    SCAR[0] = 0. if hired else 1.
    m = Sculpt(name)
    if not hired:
        first = len(m.vertices)
        HEAD_KIT.portrait(m)
        eyes(m, first)
        ears(m, first)
        grizzle(m)
        armor(m)
        mantle(m, 0x24221f, 0x6b6153)
    else:
        HEAD_KIT.portrait(m)
        eyes(m, 0)
        hood(m)
        mantle(m, 0x1b1e1e, 0x56564b)
        pack(m)
    neck(m)
    coat(m, hired)
    sleeves(m, hired)
    legs(m)
    scarf(m, (0x3d0f0d, 0xa2352a) if not hired else (0x272a24, 0x6d6a55))
    return m


def build(new_mesh, name='Captain'):
    m = sculpt(name)
    m.create(new_mesh)

    def weights(x, y, z, part, index):
        side = 'R' if y < 0 else 'L'
        if part == HEAD:
            blink, focus = m.expression[index]
            jaw = smooth(205.5, 204.32, z) * smooth(15., 26., x)
            return {'Head': max(0., 1 - blink - focus - jaw), 'Blink': blink, 'Focus': focus, 'Jaw': jaw}
        if part == NECK:
            head, chest = smooth(192., 206., z), smooth(194., 182., z)
            return {'Chest': chest, 'Neck': 1 - chest - head, 'Head': head}
        if part in (HAND_R, HAND_L):
            return {'HandR' if part == HAND_R else 'HandL': 1.}
        if part in (ARM_R, ARM_L):
            side = 'R' if part == ARM_R else 'L'
            clavicle = .55 * smooth(166., 186., z) * smooth(42., 18., abs(y))
            bend = smooth(140., 128., z) * .5
            return {'Clavicle' + side: clavicle, 'Arm' + side: 1. - clavicle - bend, 'Forearm' + side: bend}
        if part in (ELBOW_R, ELBOW_L):
            side = 'R' if part == ELBOW_R else 'L'
            bend = smooth(128., 140., z) * .5
            return {'Forearm' + side: 1. - bend, 'Arm' + side: bend}
        if part in (SHOE_R, SHOE_L):
            side = 'R' if part == SHOE_R else 'L'
            toe = smooth(11., 17., x) * smooth(14., 11., z)
            calf = smooth(12., 22., z)
            return {'Toe' + side: toe * (1 - calf), 'Foot' + side: (1 - toe) * (1 - calf), 'Calf' + side: calf}
        if part in (REAR, LEAD):
            side = 'R' if part == REAR else 'L'
            hip, shin = smooth(104., 122., z), smooth(74., 54., z)
            return {'Pelvis': hip, 'Thigh' + side: 1 - hip - shin, 'Calf' + side: shin}
        if part in (SKIRT_FR, SKIRT_FL, SKIRT_BR, SKIRT_BL):
            free = smooth(116., 92., z)
            key = {SKIRT_FR: 'SkirtFR', SKIRT_FL: 'SkirtFL', SKIRT_BR: 'SkirtBR', SKIRT_BL: 'SkirtBL'}[part]
            other = key[:5] + ('B' if key[5] == 'F' else 'F') + key[6]
            # Skirts share the seam at the hip, so that it does not gape.
            near = .5 * smooth(16., 2., abs(x))
            return {'Pelvis': 1 - free, key: free * (1. - near), other: free * near}
        if part == MANTLE:
            out = smooth(12., 30., abs(y)) * smooth(186., 168., z)
            return {'Chest': 1. - .9 * out, 'Clavicle' + side: .5 * out, 'Arm' + side: .4 * out}
        if part == PELVIS:
            return {'Pelvis': 1.}
        pelvis, ribs = smooth(142., 122., z), smooth(138., 164., z)
        shoulder = .42 * smooth(162., 182., z) * smooth(16., 34., abs(y))
        return {'Pelvis': pelvis, 'Spine': 1. - pelvis - ribs, 'Chest': ribs - shoulder, 'Clavicle' + side: shoulder}

    return skeleton(), weights, FINISHES_HERE
