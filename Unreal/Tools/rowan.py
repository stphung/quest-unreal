"""Rowan's editable sculpt. Loaded by sculpt.py, X forward and Z up in cm.

The profile controls form one continuous head from chin to crown. Sculpted
folds, eyelids and clumps use the same skin surface as their attachment.
The side camera sees the edge of each feature, so no flat face decal is used.
"""
from functools import lru_cache
from math import atan2, cos, exp, pi, sin, sqrt, tau

from mathutils import Vector as V, noise

from figure import *

# Auburn, from the deepest overlap to the shine. The beard is darker and duller.
AUBURN = Dye(0x3c1a16, 0x743020, 0xa34a25, 0xc96f36, 0xeda664)
RUSSET = Dye(0x3a1815, 0x6e2d1e, 0x984222, 0xb75e2e, 0xd98a4c)


# Z, rear skull, forward plane at midline, half width, cheek squareness.
# Beneath the zygoma the mandible turns inward before the projecting chin.
SKULL = (
    (198.2, 22.6, 25.6, 2.4, .80), (198.8, 18.6, 28.1, 5.4, .79),
    (200.1, 13.3, 29.0, 8.4, .73), (202.2, 10.6, 29.15, 10.8, .72),
    (203.1, 9.1, 28.85, 11.4, .75), (205, 6.7, 29.2, 11.75, .77),
    (208.9, 4.1, 29.25, 12., .79), (211.8, 1.2, 29.55, 12.85, .77),
    (214.4, -.6, 29.8, 13.35, .78), (217.1, -1.8, 29.65, 13.15, .82),
    (220, -2., 30.2, 13.5, .81), (223.4, -1.5, 29.65, 13.65, .87),
    (227.2, -.2, 28.55, 13.3, .92), (231., 1.5, 26.95, 12.05, .96),
    (234.3, 4.8, 24., 9.65, .98), (236.4, 8.1, 20.55, 6.2, 1),
    (237.6, 12, 16.2, 2.6, 1), (237.75, 13.7, 14.5, .6, 1)
)
# Tip of the nose, central ridge, and width of the alar wing.
NOSE = ((208.1, 0, .7, 0), (208.65, .55, .80, .36), (209.1, 2.35, 1.29, 1.58),
        (209.65, 4.81, 1.68, 2.04), (210.5, 5.5, 1.81, 1.64),
        (211.36, 5.1, 1.77, .76), (213.1, 3.54, 1.56, .13),
        (216.7, 1.64, 1.45, 0.), (219.4, .65, 1.75, 0.), (221.2, 0., 2.5, 0.))


@lru_cache(maxsize=16384)
def section(z):
    return through(SKULL, z), through(NOSE, z)


def lip_line(y):
    return 205.18 + .15*bell(abs(y), 1.64, .91) - .14*(y/4.65)**2 + .032*y


def scar_height(x):
    return 212.61 + 1.11*(x-8.9) + .17*sin(x*3.17)


def face(y, z):
    """Sculpt each prominence and its adjoining recess into the same surface."""
    u = abs(y)
    (rear, front, width, power), (bridge, ridge, ala) = section(z)
    s = clamp(u/width)
    plane = ((front+rear) + (front-rear)*(1-s*s)**(power*.5))*.5
    if z < 198.5 or z > 230. or u >= width:
        return plane
    # Long brow, orbital socket and the plane from the zygoma to the ear.
    brow = bell(u, 5.66, 4.48)*bell(z, 219.45+.16*(u-4), 1.25)
    orbit = bell(u, 5.81, 3.49)*bell(z, 217.+.09*(u-5.5), 1.8)
    bone = bell(u, 8.27, 3.22)*bell(z, 213.46+.34*(u-8), 2.56)
    cheek = bell(u, 6.54, 2.95)*bell(z, 208.8+.48*(u-7), 2.73)
    inset = bell(u, 9.58, 2.27)*bell(z, 218.1, 2.54)
    wrinkle = bell(u, 1.74, .42)*bell(z, 220.8+.66*u, 1.71)
    offset = 1.62*brow-1.62*orbit+1.0*bone-.66*cheek-.50*inset-.05*wrinkle
    offset -= .20*bell(u, 3.33+.44*(211.2-z), .36)*bell(z, 210.04, .83)
    offset -= .03*bell(u, 6.78, 2.93)*bell(z, 214.86+.05*(u-6.75)**2, .4)
    offset -= .02*bell(u, 9.84, 1.51)*bell(z, 217.24+.35*(u-8.34), .30)
    # The lower lid transitions into a short orbital bag and cheek plane.
    offset += .08*bell(u, 6.65, 2.71)*bell(z, 215.52+.082*(u-6.46)**2, .63)
    offset -= .01*bell(u,8.94,1.16)*bell(z,216.65-.73*(u-8),.22)
    if 208.1 < z < 221.2:
        offset += .86*bridge*bell(u, 0, ridge*1.04) + 1.23*ala*bell(u, 2.54, 1.01)
        offset -= .50*bell(u, 1.98, .59)*bell(z, 209.14+.11*u, .30)
    if 199 < z < 214:
        # Nasolabial fold, philtrum, lips and labiomental crease.
        offset -= .16*bell(u, 3.23+.52*(209.46-z), .43)*bell(z, 208., 2.08)
        offset += .32*bell(u, .91, .47)*bell(z, 207.3, 1.1)
        offset += .48*bell(u, 1.73, 2.95)*bell(z, 206.5, 2.67)
        m = z-lip_line(y)
        offset += (1.22*bell(m, .5, .52)+1.22*bell(m, -.64, .56) -
                   .64*bell(m, 0, .19)) * exp(-(u/4.46)**4)
        offset -= .47*bell(u, 4.58, .57)*bell(m, -.09, .52)
        offset -= .4*bell(m, -1.65, .52)*bell(u, 0, 3.9)
        offset += .59*bell(z, 201.03, 1.48)*bell(u, 0, 3.89)
    if y < -6:
        offset -= .03*bell(z, scar_height(u), .56)*bell(u, 8.98, 1.15)
    return plane + offset*smooth(.995, .87, s)*smooth(198.5, 200., z)


def complexion(y, z, front):
    """Flat, sunned skin in two values, like the cel painting on Aspen."""
    u = abs(y)
    tone = mix(rgb(0xa4573d), rgb(0xe09a68), .22+.78*front)
    tone = mix(tone, rgb(0xe9ab78), .30*bell(u, 3.6, 5.)*bell(z, 224.8, 4.4))
    tone = mix(tone, rgb(0xb8694a), .50*bell(u, 6., 4.2)*bell(z, 219.6, 1.5))
    tone = mix(tone, rgb(0xcf6b4a), .50*bell(u, 8., 3.)*bell(z, 211.9, 1.9))
    tone = mix(tone, rgb(0xf0b482), .40*bell(u, 0., 1.)*bell(z, 213.6, 3.8))
    tone = mix(tone, rgb(0xd0704e), .44*bell(u, 0., 2.6)*bell(z, 210.4, 1.2))
    tone = mix(tone, rgb(0x99513f), .70*bell(u, 0., 2.6)*bell(z, 208.9, .42))
    tone = mix(tone, rgb(0x9d5a40), .50*smooth(208., 204., z)*smooth(3., 7., u))
    if 201.3 < z < 207.7:
        m = z-lip_line(y)
        lips = exp(-(u/4.4)**6)
        tone = mix(tone, rgb(0xb5624e if m > 0 else 0xd08468), .80*lips*bell(m, -.1, .85))
        tone = mix(tone, rgb(0x4a2020), lips*bell(m, 0, .19))
    if y < -6:
        w = bell(u, 9.1, 1.3)
        tone = mix(tone, rgb(0xb9644a), .50*w*bell(z, scar_height(u), .36))
    return tone*(1.+.02*noise.noise(V((y*.5, z*.45, 2.2))))


def portrait(m):
    def skull(u, v):
        z = through(((0.,198.2),(.14,203.),(.36,209.),(.73,220.),(1.,237.75)), v)[0]
        a = (u-.5)*2
        # Spend most of the edge loops around the mouth and sockets.
        a = a*(1.37 + 1.27*a*a + (pi-2.64)*a**8)
        (rear, front, width, power), _ = section(z)
        y = width*sin(a)
        c = cos(a)
        if c < 0:
            x = (front+rear + (front-rear)*c)*.5
            tint = mix(complexion(y,z,0.), rgb(0x9b5841)*(.69+.17*c), smooth(0., -.36, c))
        else:
            x = face(y, z)
            tint = complexion(y, z, c)
        return V((x, y, z)), tint

    m.patch(148, 138, skull, SKIN, loop=True)
    # A narrow occlusion inside the mouth follows the natural asymmetry
    # of the corners, without a separate floating lip or pair of teeth.
    def mouth(u, v):
        y = (2*u-1)*4.69
        z = lip_line(y)+(2*v-1)*(.018+.146*sin(pi*u)**.58)
        return V((face(y, z)+.16, y, z)), rgb(0x461c1c if v < .7 else 0x622727)
    m.patch(42, 5, mouth, LIP)
    # Old cheek cut. The fine pale edge lives on the scar itself.
    def nick(u, v):
        y = 7.47+3.12*u
        z = scar_height(y)+(.014+.32*sin(pi*u))*(v-.43)
        return V((face(-y,z)+.061, -y, z)), mix(rgb(0xa9523c),rgb(0xffd3ac),smooth(.35,.77,v))
    m.patch(29,5,nick,SCAR,reverse=True)
    for s in (-1, 1):
        def nostril(u, v):
            y = s*lerp(1.04, 2.89, u)
            z = 209.17+.10*abs(y)+(2*v-1)*(.01+.17*sin(pi*u))
            return V((face(y, z)+.15, y, z)), rgb(0x7c4032)*(.80+.2*v)
        m.patch(16, 5, nostril, SKIN, reverse=s < 0)
        eye(m, s)
        ear(m, s)
        brow(m, s)


def eye(m, sign):
    """The same construction as Aspen's: one dark lash over a large iris.

    His opening is lower and more level, so it still reads as a hard look.
    """
    yc, zc, ry, rz = 6.02, 217.18, 1.50, 1.72

    def rim(u, v):
        un = clamp(u)
        arc = sin(pi*un)**.66
        return 3.05+6.25*u, 216.80+.42*u+lerp(-1.02*arc, 1.20*sin(pi*un**.9)**.60, v)

    def globe(y, z):
        return 24.05 + sqrt(max(.06, 4.61**2-(y-5.01)**2-(z-217.16)**2))-.33*(y-5.01)

    def sclera(u, v):
        y, z = rim(u, v)
        a, b = (y-yc)/ry, (z-zc)/rz
        r = sqrt(a*a+b*b)
        high = rim(u, 1.)[1]
        tint = mix(rgb(0xd9bdb0), rgb(0xfbefe4), 1.3*sin(pi*clamp(u)))
        tint = mix(tint, rgb(0x84707f), .75*smooth(high-.85, high-.05, z))
        if r < 1.12:
            iris = mix(rgb(0x58b9b4), rgb(0x14505f), smooth(-.65, .45, b))
            iris = mix(iris, rgb(0xa6ecdc), .75*bell(b, -.58, .30)*smooth(1., .45, abs(a)))
            iris *= 1.+.09*sin(24*atan2(b, a)+.6)*smooth(.35, .6, r)
            iris = mix(iris, rgb(0x0d2532), smooth(.77, .95, r))
            iris = mix(iris, rgb(0x0b1520), smooth(1.12, .88, sqrt((a/.42)**2+((b+.02)/.45)**2)))
            iris = mix(iris, rgb(0x0f2a36), .78*smooth(.20, .66, b))
            tint = mix(tint, iris, smooth(1.07, .97, r))
        side = -1 if sign > 0 else 1
        glint = smooth(1.12, .74, sqrt(((a+side*.36)/.23)**2+((b-.18)/.21)**2))
        spark = smooth(1.15, .6, sqrt(((a-side*.36)/.13)**2+((b+.46)/.12)**2))
        tint = mix(tint, V((1.02, 1., .98)), glint)
        return V((globe(y, z), sign*y, z)), mix(tint, rgb(0xe2fbf4), .7*spark)

    def gaze(u, v):
        arc = sin(pi*u)**.71
        focus = .63*(sin(pi*u)*sin(pi*v))**.69
        blink = (.038+.88*arc)*v
        return blink, min(1.-blink, focus)

    m.patch(80, 44, sclera, IRIS_WET, reverse=sign < 0, control=gaze)
    for upper in (False, True):
        def lid(u, v):
            y, z = rim(u, float(upper))
            d = 1 if upper else -1
            outer = y+(.67+u*.72)*(2*u-1)
            h = z+d*(1.75 if upper else 2.0)*(.31+.69*sin(pi*u)**.67)*v
            a = lerp(y, outer, v)
            x = lerp(globe(y, z)+.06, face(sign*a, h)-.20, smooth(0., 1., v)**.81)
            x -= .30*smooth(.86, .995, u)*sin(pi*v)
            x += (.36 if upper else .26)*sin(pi*v)*(.13+.87*sin(pi*u))
            tint = complexion(sign*a, h, .82)
            if upper:
                tint = mix(tint, rgb(0xa35c45), .60*bell(v, .55, .09)*smooth(.05, .3, u))
            else:
                tint = mix(tint, rgb(0xc4785e), .55*smooth(.30, .03, v))
            return V((x, sign*a, h)), tint

        def blink(u, v):
            return ((.046+.95*sin(pi*u)**.71)*(1.-v)**1.47 if upper else 0., 0.)

        m.patch(48, 13, lid, SKIN, reverse=(sign < 0) == upper, control=blink)

    def lash(u, v):
        t = lerp(-.01, 1.09, v)
        c, over = clamp(t), clamp((t-1.)/.09)
        y, z = rim(c, 1.)
        heavy = (.16+.52*smooth(.02, .55, c))*(1-over)**.8*smooth(-.03, .05, t)
        a = tau*u
        up, out = .48+.52*sin(a), .5+.5*cos(a)
        return V((globe(y, z)+.08-.5*over+heavy*.55*out, sign*(y+.62*over), z-.12*heavy+up*heavy+.05*over)), rgb(0x24110f)

    def close(u, v):
        t = clamp(lerp(-.01, 1.09, v))
        return .046+.95*sin(pi*t)**.71 if t < 1 else .046, 0.

    m.patch(8, 64, lash, HAIR, loop=True, reverse=sign < 0, control=close)

    def lower(u, v):
        t = lerp(.42, 1., u)
        y, z = rim(t, 0.)
        z -= .02+.15*sin(pi*clamp(u*.94+.04))**.8*v
        return V((globe(y, z)+.14+.06*sin(pi*v), sign*y, z)), mix(rgb(0x9b5542), rgb(0x46221c), smooth(.1, .7, u))
    m.patch(24, 4, lower, HAIR, reverse=sign > 0)


def ear(m, s):
    # Helix, antihelix and concha. The tilted rear lobe disappears under the hood.
    def shell(u, v):
        a = u*tau
        r = .02+v
        x = 14.5 + r*(2.71*cos(a)-1.25*sin(a)+.36*sin(2*a))
        y = 13.83+1.08*bell(v,.79,.18)+.58*bell(v+.075*cos(a),.47,.14)-.19*bell(v,.21,.22)
        y += .82*max(sin(a)*r, 0)-.81*cos(a)*r-2.35*v**13
        z = 213.56 + r*(5.31*sin(a)+.61*cos(a)+.37*cos(2*a))
        # Antihelix forms a Y, with a notch below the tragus and a free lobe.
        notch = bell(x, 16.54, .71)*bell(z, 211.32, .57)
        lobe = bell(x, 15.35, 1.29)*bell(z, 209.57, 1.37)
        concha = bell(x, 15.07, 1.23)*bell(z, 213.21, 1.67)
        helix = bell(v, .81, .135)
        bend = bell(x, 13.42+.15*(z-214)**2, .47)*bell(z, 213.44, 2.24)
        forks = (bell(x, 13.51+.83*(z-214),.46)+bell(x,13.61-.51*(z-214),.39))*bell(z,215.31,1.31)
        tragus = bell(x, 16.64,.74)*bell(z,213.52,1.29)
        y += .57*bend+.45*forks+.76*tragus+.85*lobe-.25*concha-.44*notch
        z -= .28*notch+.54*lobe
        x -= .71*notch
        tint = mix(rgb(0x733b31), rgb(0xe49567), .27+.66*helix+.36*bend+.39*forks+.51*tragus+
                   .35*lobe-.68*concha-.31*notch)
        return V((x, s*y, z)), tint
    m.patch(54, 24, shell, SKIN, loop=True, reverse=s < 0)


def brow(m, s):
    """One solid stroke, heavy at the nose and tapered at the temple."""
    def arc(u, v):
        a = sin(pi*clamp(u*.94+.05))**.55
        y = 1.75+8.75*u
        z = 218.95+1.10*sin(pi*(u*.92-.05))+.62*u-.24*s*bell(u, .38, .4)
        # The hairs lean outward, so the inner end is cut on a slant and the
        # upper edge breaks into a few short points.
        y += .55*(v-.5)*smooth(.35, 0., u)
        points = .15*sum(clamp(1-abs(u-at)/.085) if u < at else clamp(1-(u-at)/.03) for at in (.40, .62, .81))
        z += (.30+1.75*a*(1.24-u))*(v-.5)*lerp(.62, 1., smooth(0., .16, u))+points*v*v
        d = a*(.10+.34*sin(pi*v))-.03
        hairs = .5+.5*sin(58*u-7.5*v)
        tint = mix(rgb(0x4f2118), rgb(0x8e3f25), .24+.52*v-.20*hairs*smooth(.1, .5, v))
        return V((face(s*y, z)+d, s*y, z)), tint
    m.patch(88, 10, arc, HAIR, reverse=s < 0, control=lambda u, v: (.09, 0.))


def locks(m):
    first = len(m.vertices)
    # Build the base along the jaw instead of hanging a beard from the nose.
    # The opening follows the lower lip and the line toward each temple.
    def beard(u, v):
        a = (u-.5)*tau
        c, sn = cos(a), sin(a)
        top = 203.12+6.43*smooth(.97, .26, c)+2.22*bell(c,.28,.13)
        base = 195.91+2.21*abs(sn)+.44*sin(5*a)-.24*c
        z = lerp(base, top, v)
        q = .53+.48*sin(v*2.24)
        y = sn*q*(11.7+1.1*v)
        x = 24.13-5.72*v+(9.55+2.24*v)*c*q
        x -= .55*bell(v,.51,.31)
        if c > 0 and z > 199.6:
            x = lerp(x, face(y,z)+.21, smooth(199.6,204.3,z)*smooth(.1,.54,c))
        tint = mix(rgb(0x351d20), rgb(0x98442a), .09+.59*v+.15*c+.08*sin(17*a-.84*v))
        return V((x,y,z)), tint

    m.patch(66, 19, beard, HAIR, loop=True, hair=True)

    def clump(path, size, facing, tone=0., seed=0., dye=RUSSET, **more):
        """One lock along a curve. The size gives its half width and depth."""
        guide = [V(v) for v in path]
        # Give adjacent locks a shared sweep but separate their tips.
        for i,p in enumerate(guide):
            p.x -= .71*smooth(204., 197., p.z)+.18*smooth(198.,193.,p.z)
            p.y += .41*sin(1.16*i+.31*p.y) * smooth(204., 197., p.z)
        faces = facing if isinstance(facing, list) else [facing]*len(guide)
        spot, _ = ribbon(guide, [w for w, _ in size], faces, bow=.22)
        depths = [V((d, 0., 0.)) for _, d in (*size[:-1], (0., .7*size[-2][1]))]
        look = dict(dict(outer=22, steps=30, lines=3, riders=2, point=.45, root=.34, neck=.12), **more)
        tress(m, spot, lambda v: max(.05, .62*cubic(depths, v).x), 7.+seed, dye, tone=tone, **look)

    for s in (-1, 1):
        def sweep(path, size, facing, *args, **kwargs):
            clump([(x, s*y, z) for x,y,z in path], size, (facing[0], s*facing[1], facing[2]),
                  *args, **kwargs)

        # Sideburn, hollow below the cheek and two unequal low forks.
        sweep([(16,12.3,223.2),(18.3,12.9,218.2),(19.3,13,210.1),(18.7,12.6,204.6),(18.4,10.6,200.1)],
              [(.8,.44),(2.14,.92),(2.09,1.07),(1.71,.87),(.07,.09)], (.31,1,.0), -.04)
        sweep([(19.8,11.2,211.2),(18.5,12.4,206.4),(17.8,11.2,201.6),(19.1,10.2,196.2)],
              [(.67,.32),(2.24,1.23),(2.51,1.78),(.04,.06)], (.02,1,.0), -0.05, seed=2.4)
        sweep([(20.5,12.3,214.44),(21.7,12.,209.48),(22.9,11.5,204.8),(22.2,11.5,200.12),
               (21.2,9.3,195.44+.5*s)],
              [(.1,.06),(2.02,.84),(2.96,1.68),(2.52,1.78),(.07,.06)], (.45,1,.03), .02, seed=1.25)
        sweep([(23.04,10.31,209.41),(24.61,10.12,206.91),(25.28,10.71,202.68),
               (25.33,10.41,198.45),(23.81,7.65,193.6+.4*s)],
              [(.47,.13),(2.11,1.34),(2.72,1.69),(2.43,1.40),(.04,.04)], (.53,1,0), .03, seed=5.11)
        sweep([(26.99,6.87,206.27),(28.47,7.32,203.42),(28.07,8.17,199.3),
               (27.2,7.56,196.35),(24.84,6.46,193.3-.47*s)],
              [(.67,.28),(2.29,1.39),(2.55,1.76),(1.69,1.22),(.06,.04)], (.87,.82,0), .03, seed=1.8)
        sweep([(29.06,3.18,203.76),(29.95,4.05,201.12),(29.71,4.42,197.48),
               (29.43,4.55,195.21),(27.19,4.68,192.72+.72*s)],
              [(.91,.43),(2.67,1.55),(2.52,1.8),(1.59,1.39),(.04,.06)], (1,.38,0), 0.05, seed=3.6)
        # A short moustache parts at the philtrum and turns down just
        # beyond the corner of the mouth, leaving the lower lip in light.
        sweep([(29.44,-.17,207.61),(30.3,1.41,207.17),(30.34,3.47,206.72),
               (28.88,5.62,205.31),(27.94,7.31,203.68),(27.16,8.46,202.18+.43*s)],
              [(.51,.52),(1.12,.85),(1.06,.84),(1.24,.94),(.84,.76),(.06,.04)], (1,.21,.08),
              0.03,seed=1.1)
        sweep([(29.04,.07,208.38),(30.32,2.59,207.75),(29.35,5.65,206.52),(27.12,8.52,205.06),
               (26.68,9.35,203.45)],
              [(.22,.16),(.72,.51),(.92,.76),(.81,.81),(.02,.06)], (1,.34,.1),
              0.05,seed=2.52)
        sweep([(26.01,6.35,206.56),(28.63,6.71,206.34),(27.93,8.91,205.24),(27.21,10.27,202.87),
               (26.03,11.17,201.15)],
              [(.2,.07),(.83,.73),(1.31,1.02),(.98,.75),(.05,.06)], (1,.54,.17),
              0.0,seed=-.3)
        sweep([(27.73,5.47,205.51),(29.46,5.29,204.69),(29.24,6.13,201.55),(27.58,8.32,199.71)],
              [(.19,.18),(.92,.61),(.93,.65),(.03,.04)], (1,.42,0),
              0.,seed=-.55)
    clump([(29.7,-.08,204.6),(31.0,-.12,201.83),(31.4,-.42,198.57),
           (31.0,-.18,195.28),(28.6,.96,191.82)],
          [(.76,.16),(2.83,1.11),(3.23,1.73),(2.94,1.72),(.04,.06)],
          (1,0,.1), .02,seed=5.8,riders=3,neck=.45)

    clump([(29.12, .23,204.06),(29.71,.37,203.25),(30.04,.14,202.34),(30.68,-.24,200.5)],
          [(1.25,.17),(1.75,.34),(1.34,.58),(.07,.04)], (1,0,0), 0.,seed=.35,riders=1)
    # A broken undercoat tucks under the nasal septum and ties both
    # moustache wings to the cheek. Leave the mouth seam unobstructed.
    def undercoat(u, v):
        y = lerp(-6.18,6.18,u)
        high = 208.79-.059*y*y-.08*cos(2.51*y)
        low = 206.11+.45*bell(y,.14,.83)-.039*y*y+.16*sin(1.48*y)
        z = lerp(low, high, v)
        x = face(y,z)+.09+.29*sin(pi*v)
        tint = mix(rgb(0x432019),rgb(0x9d4622),.28+.17*sin(5.48*y+1.44*v)+.32*v)
        return V((x,y,z)),tint
    m.patch(48,10,undercoat,HAIR,hair=True)
    # Sweep both cheeks into a single twisting point. Trim the dense
    # side locks with the jaw line while keeping every root fixed.
    for p in m.vertices[first:]:
        x, y, z = p
        side = max(smooth(1.3,12.5,abs(y)), smooth(29.,16.,x))
        lower = smooth(205., 192., z)
        if 203.5 < z < 218 and x > 18.5:
            # Cheek roots follow the actual plane up to the skin, moving
            # back from the upper lip when they overlap the moustache.
            a = smooth(205.,207.6,z)*smooth(218.,212.,z)
            p.x -= a*.14
            p.z -= a*.27
        if 205.25 < z < 209.42 and abs(y) > 3:
            p.x -= .33*smooth(2.,6.,abs(y))*bell(z,206.4,1.3)
        if z < 206.2:
            p.z += lower*(3.52*side-.06+.34*sin(.83*y+.84))
            p.y = y*(1-.19*lower)+sin((z-192)*.48+.13*y)*lower*.73
            p.x += lower*(1.41*side+.97*sin((z-191.)*.49-.65) - .44)


    hair(m, clump)


def hair(m, clump):
    """Short auburn crop, combed back from an off-centre part."""
    start = len(m.vertices)

    def scalp(u, v):
        a = (u-.5)*tau
        c, sn = cos(a), sin(a)
        line = 204.8+21.4*smooth(-.44,.81,c)
        line += 7.68*bell(c,.017,.28)+1.87*bell(c,.73,.11)
        line -= 4.1*bell(c,.34,.16) + 1.3*bell(a,-.23,.23)
        line += 2.5*smooth(.35,.95,c)+.11*sin(12*a)+.15*cos(22*a)
        z = lerp(line,237.72,v)
        (back, front, width, power), _ = section(z)
        distance = .21+.54*smooth(.0,.48,v)+.47*bell(v,.75,.22)
        height = (front-back)*.5
        x = (front+back)*.5+height*(c if c < 0 else c**power)
        if c > 0:
            x = face(width*sn,z)
        phase = 37*a+.37*sin(21*a)+.61*cos(9*a-.24*v)
        tuft = .11*sin(phase)+.12*cos(11*a+.46*v)
        p = V((x+c*(distance+tuft),sn*(width+distance+.34*tuft),z+1.04*v*v))
        tint = mix(rgb(0x4a2019),rgb(0x87402a),.24+.55*v+.10*c+.50*tuft)
        return p,tint

    m.patch(116, 32, scalp, HAIR, loop=True)

    def tuft(guide, widths, tone, seed, **more):
        path, normals = [], []
        for angle,v,lift in guide:
            p,_ = scalp(.5+angle/tau,v)
            normal = V((cos(angle),sin(angle),.07+1.79*v**2)).normalized()
            path.append(p+normal*lift)
            normals.append(normal)
        clump(path, widths, normals, tone, seed=seed, dye=AUBURN, **dict(dict(shine=235., neck=.25), **more))

    # The side locks flow behind the temple and separate around the ear.
    for s in (-1,1):
        for j in range(10):
            up = .075*j
            front = .80-.035*j+.05*sin(3.3*j+s)
            back = 2.62+.13*sin(2.1*j+.6*s)-.05*j
            drop = .10+.05*sin(4.*j)
            lift = .34+.10*sin(2.7*j+s)
            tuft([(s*lerp(front, back, t), up+rise, lift*g) for t, rise, g in (
                      (0., .02, -.3), (.18, .115, .9), (.42, .135, 1.2), (.66, .10, 1.3), (.85, .10-.5*drop, 1.2), (1., .08-drop, .8))],
                 [(.5, .3), (1.5, .8), (2.0, 1.), (2.1, 1.), (1.8, .9), (.03, .04)],
                 .03*sin(2.3*j+s), 1.23*j+.4*s, steps=38, lines=4, outer=24, point=.58, neck=.3, shine=.30 if j > 2 else None)
        # Two more close the hollow where the sides pass under the crown.
        for j in range(2):
            tuft([(s*(1.95+.2*j), .70-.05*j, .2), (s*(2.3+.17*j), .62-.05*j, .8), (s*(2.58+.12*j), .46, 1.), (s*(2.74+.10*j), .26, 1.), (s*(2.78+.08*j), .08, .6)],
                 [(.5, .4), (1.8, .8), (2.1, .9), (1.7, .8), (.05, .04)], -.03, 4.4*j+.7*s, neck=.4)
        for j in range(2):
            tuft([(s*(2.02+.22*j), .46-.04*j, .1), (s*(2.26+.2*j), .40-.03*j, .8), (s*(2.44+.17*j), .29, 1.), (s*(2.54+.15*j), .14, 1.), (s*(2.56+.15*j), .0, .9)],
                 [(.4, .3), (1.6, .8), (1.9, .9), (1.4, .7), (.05, .04)], .01, 3.1*j+1.7*s, neck=.4, riders=1)
        # Below them the hair behind the ear turns down toward the neck.
        for j in range(5):
            a = 1.78+.20*j+.03*s
            tuft([(s*(a-.42), .40-.02*j, .1), (s*(a-.22), .33, .5), (s*(a-.05), .22, .62), (s*(a+.05), .09, .6), (s*(a+.06+.05*sin(3*j)), -.07-.035*(j % 2), .30)],
                 [(.4, .3), (1.5, .8), (1.7, .9), (1.2, .7), (.03, .05)],
                 -.03+.02*(j % 2), 1.51*j+.18*s, riders=1, neck=.4)
        # Short temple curls break the long surface along the ear.
        tuft([(s*1.12,.55,.24),(s*1.21,.33,.77),(s*1.3,.1,.98),
              (s*1.25,-.16,.36),(s*1.19,-.32,.17)],
             [(.23,.21),(1.42,.76),(1.61,.94),(1.2,.86),(.04,.07)],-.04,1.22*s)
        tuft([(s*.69,.2,.32),(s*.96,.28,.71),(s*1.12,.26,.95),(s*1.41,.18,1.21),
              (s*1.71,.08,1.04)],
             [(.31,.19),(1.61,.93),(1.47,.97),(.74,.59),(.07,.06)],.02,1.1*s)

        clump([(25.8,s*8.45,227.9),(23.7,s*10.71,230.5),(17.4,s*13.16,231.42),
               (10.01,s*13.21,230.3),(5.11,s*11.76,227.49),(2.51,s*9.25,223.74)],
              [(.43,.24),(2.03,.99),(2.36,1.06),(1.81,1.23),(1.30,.75),(.04,.07)],
              (.07,s,.39),-.035,seed=s*.79,dye=AUBURN,shine=230.5)
        clump([(25.01,s*8.43,227.05),(22.2,s*11.01,228.2),(16.07,s*13.97,228.8),
               (10.92,s*14.14,227.48),(6.06,s*12.82,224.94)],
              [(.25,.16),(1.48,.99),(1.56,1.23),(1.07,.78),(.07,.06)],
              (.16,s,.22),.008,seed=s*1.8,dye=AUBURN,shine=228.)

    # Sweep the crown forward then back, with fewer ridges toward the nape.
    # The split runs obliquely across the head rather than straight down it.
    for j in (-5., -3., -1., 1., 3., 5.):
        k = abs(j)
        a = .14*j
        z = .37*sin(j*1.75)
        lead = -.88+2.02*j+.32*sin(2.37*j)
        w = 1.62-.016*k*k+.10*cos(2.4*j)
        path = [scalp(.5+a/tau,.03)[0],
                V((30.05-.158*k*k,lead,230.4+.36*k+z)),
                V((28.2-.136*k*k,lead-.83,234.6-.083*k*k+.61*z)),
                V((23.17-.097*k*k,lead-.74,238.59-.18*k*k+z)),
                V((15.06-.046*k*k,lead+.5,240.52-.21*k*k+z)),
                V((7.31+.046*k*k,lead+.81,238.29-.225*k*k+.48*z)),
                V((1.15+.081*k*k,lead+.27,234.38-.196*k*k+z)),
                scalp(1.0-.028*j,.756-.028*k)[0]+V((-1.1,.07,.32)),
                scalp(.989-.026*j,.61-.014*k+.10*z)[0]+V((-1.51+.027*k*k,.02,.07)),
                scalp(.984-.021*j,.38+.023*k+.24*z)[0]+V((-1.49+.031*k*k,0,.09)),
                scalp(.991-.018*j,.208+.027*k+.22*z)[0]+V((-1.51+.036*k*k,.03,.09)),
                scalp(1.000-.015*j,.094+.031*k+.26*z)[0]+V((-1.36+.029*k*k,.13,-.08))]
        path[0].x -= .65
        # The outer two rise from under the sides, away from the forehead.
        skip = 2 if k == 5 else 0
        clump(path[skip:],[(.20,.12),(1.12*w,.86),(1.95*w,1.36),(2.79*w,1.58),
                    (2.49*w,1.34),(2.11*w,1.08),(1.67*w,.84),(1.81*w,.99),
                    (1.96*w,.96),(1.44*w,.85),(.74*w,.5),(.05,.04)][skip:],
              [V((c,a,h)).normalized() for c,h in ((1,0),(1,.18),(.81,.71),(.53,.91),
                                                   (.05,1),(-.42,.91),(-.77,.62),(-.9,.38),
                                                   (-1,.21),(-1,.16),(-1,.07),(-1,-.31))][skip:],
              (-.02, .02)[int(j+5)//2%2],seed=1.81*j,dye=AUBURN,shine=.27,outer=36,steps=60,lines=4,riders=3 if abs(j) < 5 else 0,point=.6,neck=.55 if abs(j) < 5 else .2)

    for s in (-1,1):
        tuft([(s*1.33,.63,.03),(s*1.71,.76,.71),(s*2.09,.78,1.29),
              (s*2.36,.67,1.46),(s*2.58,.49,1.25),(s*2.64,.32,.67)],
             [(.17,.09),(1.61,.73),(1.9,.93),(1.79,.84),(1.07,.71),(.05,.04)],-.02,1.84*s)
        tuft([(s*1.22,.59,.03),(s*1.61,.63,.68),(s*2.,.66,1.31),
              (s*2.29,.57,1.71),(s*2.52,.39,1.43),(s*2.55,.24,.93)],
             [(.23,.04),(1.14,.76),(1.72,.81),(1.58,.87),(.83,.57),(.04,.04)],.00,2.83*s)

    # Short uneven points soften the edge of the crop at the nape. They end
    # on the neck, which stands behind the skull there.
    for j in range(9):
        a = pi+.165*(j-4)+.03*sin(5*j)
        out, b = V((cos(a), sin(a), 0.)), 1.+.35*sin(4.3*j)
        path = [scalp(.5+a/tau, v)[0]+out*lift for v, lift in ((.38, .55), (.27, 1.))]
        for z, lift in ((211.2, .8), (208.2, 1.), (204.6-1.5*sin(2.4*j), .45)):
            path.append(V((10.8+(10.7+lift)*cos(a+.06*sin(3*j)), (11.5+lift)*sin(a+.06*sin(3*j)), z)))
        clump(path, [(w*b, d) for w, d in ((.6, .4), (1.4, .6), (1.6, .7), (1.4, .6), (.05, .04))], [out]*5,
              (-.02, -.04, 0.)[j % 3], 1.91*j+.16, AUBURN, riders=1, lines=2, outer=18, steps=28, point=.4)

    tuft([(-.12,.5,1.02),(-.26,.32,1.56),(-.41,.19,2.31),(-.58,.018,1.5),(-.64,-.31,.6)],
         [(.37,.2),(1.87,1.09),(1.34,.97),(.78,.61),(.03,.04)],.025,3.17,riders=0)
    m.locks[start:] = [2]*(len(m.vertices)-start)


def outfit(m):
    """Tailor the cloth in local rings around the rig, under the removable gear."""
    # Narrow neck under the jaw with two tendon planes and a hollow between
    # the clavicles. Head yaw fades through the neck instead of shearing skin.
    neck = ((176, 7, 24, 16), (185, 7, 19, 14), (192, 7, 13, 11),
            (197, 8.6, 10.5, 10.6), (204, 11.1, 10.6, 11.7),
            (210, 12.6, 10., 10.9), (214, 13, 6.3, 7.8))

    def throat(u, v):
        z = lerp(176.,214.,v)
        x, width, depth = through(neck,z)
        a = tau*(u-.5)
        c, sn = cos(a), sin(a)
        tendon = bell(abs(a), lerp(.19,1.31,clamp((z-186)/19)), .23)*bell(z,196,9)
        prominence = .46*bell(z,197.,1.96)*bell(a,0,.31)
        r = .91*tendon + prominence
        tint = mix(rgb(0x683036),rgb(0xd78657), .53+.25*c+.15*tendon)
        tint *= 1.-.71*smooth(194., 204., z)*(.78+.22*c)
        tint = mix(tint, rgb(0x723e34), .68*smooth(194.,208.,z)*smooth(.7,-.31,c))
        return V((x+(depth+r)*c,(width+r)*sn,z)), tint

    m.patch(46,25,throat,SKIN,NECK,loop=True)

    torso = ((104,0,23.,16.), (111,0,27.2,19.5), (123,-.3,26.4,21.2),
             (136,1.5,23.9,20.3), (148,2.,26.4,22.1), (158,4.,30.7,23.3),
             (172,6.7,34.1,25.5), (180,6.2,34.6,24.6), (186,5.2,31.7,20.1),
             (192,5.6,21.6,15.), (195,6.9,12.1,10.))

    def tunic(u,v):
        z = lerp(104.,195.,v)
        x, width, depth = through(torso,z)
        a = tau*(u-.5)
        c, sn = cos(a), sin(a)
        fold = .48*sin(.39*z+2.4*a+1.7*cos(3*a))+.31*cos(.67*z-3*a+.3*sin(9*a))
        pleat = bell(z,143,12)*sin(7*a+.04*z)
        seam = exp(-((abs(a)-1.23+.23*sin(.048*z))/.054)**2)
        armpit = bell(z,169.,9)*bell(abs(a),1.5,.37)
        chest = bell(z,173.,7.2)*bell(abs(a),.51,.36)
        r = 1.52*pleat+.64*fold+1.08*chest-.31*seam-2.6*armpit
        tint = mix(rgb(0x1d2f43),rgb(0x5b8090),.39+.18*c+.18*fold+.11*pleat+.16*chest)
        tint *= 1-.48*seam-.24*armpit-.23*bell(z,186,7)
        return V((x+(depth+r)*c,(width+r)*sn,z)),tint

    m.patch(54,44,tunic,CLOTH,TORSO,loop=True)

    def sleeve(start, end, bulges, zone, finish, low, high, count=26):
        origin, tip = V(start), V(end)
        tangent = (tip-origin).normalized()
        transverse = V((0,1,0))
        front = transverse.cross(tangent).normalized()
        out = tangent.cross(front)
        def fabric(u,v):
            p = origin.lerp(tip,v)
            a = tau*u
            w, h = through(bulges,v)
            crease = sin(8.4*pi*v-1.55*sin(a+v)+.88*sin(a*3))
            crease *= .31+.61*bell(v,.74,.15)+.36*bell(v,.11,.12)
            ridge = sin(a*5+v*2.9)+.51*cos(3*a-.56*v)
            r = .92*crease+.42*ridge
            tint = mix(rgb(low),rgb(high),.41+.27*crease+.15*ridge+.09*cos(a))
            p += front*((w+r)*cos(a))+out*((h+r)*sin(a))
            return p, tint
        m.patch(29,count,fabric,finish,zone,loop=True)

    for s in (-1,1):
        right = s < 0
        shoulder = (-3,-29,178) if right else (10,25,175)
        elbow = (-3,-29,132) if right else (37,22,131)
        grip = (45,-29,132) if right else (58,14,165)
        root = V(shoulder)
        axis = (V(elbow)-root).normalized()
        sleeve(root-axis*12., V(elbow)+axis*7.,
               ((0.,4.2,4.8),(.12,13.9,13.3),(.23,16.3,15.67),(.46,15.08,14.76),
                (.61,13.56,13.41),(.84,11.72,11.48),(.91,11.4,11.),(1.,6.4,5.5)),
               ARM_R if right else ARM_L,CLOTH,0x1a3145,0x52778a)
        sleeve(elbow,grip,
               ((0.,10.,9.5),(.27,10.7,10.8),(.55,9.4,9.),(.84,6.6,6.6),(1.,5.5,5.5)),
               ELBOW_R if right else ELBOW_L,HIDE,0x44251f,0x895336,18)
        sleeve(V(grip)-V((5,0,0)),V(grip)+V((5,0,0)),
               ((0.,2.,2.),(.29,5.,5.),(.72,5.,5.),(1.,1.6,1.6)),
               HAND_R if right else HAND_L,HIDE,0x42201b,0x865436,9)

        # Each trouser leg is separately tagged. The inside of a thigh
        # must not acquire the other thigh's bend as the legs cross.
        knee, ankle = (36,28) if s > 0 else (-14,-34)
        widths = ((11,8.8,8.1), (21,10.1,9.5), (35,13.2,12.1),
                  (46,14.3,13.5), (56,12.2,12.), (63,14.1,13.2),
                  (72,14.43,13.85),(86,16.35,15.41),(102,18.3,16.7),
                  (111,17.75,16.8), (120,15.3,14.),(128,9.11,9.25))

        def trousers(u,v):
            a = tau*u
            z = lerp(11.,128.,v)
            calf = clamp((62.-z)/49.)
            thigh = clamp((116.-z)/54.)
            x = knee*thigh+(ankle-knee)*calf
            y = s*(13+4*thigh+4*calf)
            w, h = through(widths,z)
            c, sn = cos(a), sin(a)
            kneecap = bell(z,63.,6.3)*max(0.,c)**3
            hollow = bell(z,64.,8.)*max(0.,-c)**3
            seam = bell(abs(a-pi),1.61-.19*cos(.061*z),.087)
            angle = .52*z + .8*s + .34*cos(4*a+.032*z)
            pull = sin(angle+2.51*c)+.36*sin(1.49*angle+1.79*sn)
            bias = bell(z,71.,9.42) + .6*bell(z,52.,6.35) + .24
            wrinkle = pull*bias*(1.-.73*kneecap)
            diagonal = .57*sin(4*a-.18*z)+.43*sin(8*a-.24*z)
            contour = 1.89*kneecap-1.78*hollow+.89*wrinkle+.63*diagonal-.26*seam
            point = V((x+(w+contour)*c, y+(h+contour)*sn, z))
            tint = mix(rgb(0x1c304b),rgb(0x526e7d),
                       .35+.18*c+.13*wrinkle+.086*diagonal+.19*kneecap)
            tint *= (1-.42*seam-.29*hollow)*(1-.35*smooth(85.,106.,z))
            return point,tint

        m.patch(40,61,trousers,CLOTH,REAR if right else LEAD,loop=True)
        # Insole flexes with the toe bones under the removable boot shells.
        sleeve((ankle-9,s*21,9),(ankle+29,s*21,6),
               ((0.,3.,3.),(.27,6.,9.),(.56,4.8,9.3),(.85,3.,8.),(1.,2.,5.6)),
               SHOE_R if right else SHOE_L,HIDE,0x2b1a19,0x512c22,13)


def skeleton():
    # The rigid clothing in Traveler.cpp and the two-hand IK in Meadow.cpp
    # share these pivots. Keep the lower arm axes and grip distances exact.
    bones = [
        ('Root',(0,0,0),(0,0,28),None),
        ('Pelvis',(0,0,116),(0,0,134),'Root'),
        ('Spine',(0,0,134),(5,0,158),'Pelvis'),
        ('Chest',(5,0,158),(7,0,181),'Spine'),
        ('Neck',(7,0,181),(11,0,201),'Chest'),
        ('Head',(11,0,201),(14,0,238),'Neck'),
        ('Blink',(26,0,217),(26,0,219),'Head'),
        ('Focus',(28,0,217),(28,0,219),'Head'),
        ('Jaw',(15,0,209),(29,0,201),'Head'),
        ('ClavicleR',(8,-5,174),(-3,-29,178),'Chest'),
        ('SwordArm',(-3,-29,178),(-3,-29,132),'ClavicleR'),
        ('Forearm',(-3,-29,132),(45,-29,132),'SwordArm'),
        ('ForearmTwistR',(21,-29,132),(45,-29,132),'Forearm'),
        ('Grip',(45,-29,132),(58,-29,145),'Forearm'),
        ('ClavicleL',(10,5,174),(10,25,175),'Chest'),
        ('GuardArm',(10,25,175),(37,22,131),'ClavicleL'),
        ('GuardForearm',(37,22,131),(58,14,165),'GuardArm'),
        ('ForearmTwistL',(47.5,18,148),(58,14,165),'GuardForearm'),
        ('GuardGrip',(58,14,165),(69,14,173),'GuardForearm')]
    for key, s, knee, ankle in [('Rear',-1,-14,-34),('Lead',1,36,28)]:
        bones.extend([(key+'Thigh',(0,s*13,116),(knee,s*17,62),'Pelvis'),
                      (key+'Calf',(knee,s*17,62),(ankle,s*21,13),key+'Thigh'),
                      (key+'Foot',(ankle,s*21,13),(ankle+24,s*21,6),key+'Calf'),
                      (key+'Toe',(ankle+16,s*21,25/3),(ankle+31,s*21,5),key+'Foot')])
    return bones


def build(new_mesh):
    m = Sculpt('Rowan')
    portrait(m)
    locks(m)
    outfit(m)
    m.create(new_mesh)

    def weights(x,y,z,part,index):
        if part == HEAD:
            blink, focus = m.expression[index]
            jaw = smooth(205.5,204.32,z)*smooth(15.,26.,x)
            return {'Head':max(0.,1-blink-focus-jaw),'Blink':blink,'Focus':focus,'Jaw':jaw}
        if part == NECK:
            head = smooth(193.,205.,z)
            chest = smooth(194.,181.,z)
            return {'Chest':chest,'Neck':1-chest-head,'Head':head}
        if part in (HAND_R,HAND_L):
            return {'Grip' if part == HAND_R else 'GuardGrip':1.}
        if part in (ARM_R,ARM_L):
            right = part == ARM_R
            clavicle = .47*smooth(166.,184.,z)*smooth(40.,16.,abs(y))
            return {'ClavicleR' if right else 'ClavicleL':clavicle,
                    'SwordArm' if right else 'GuardArm':1.-clavicle}
        if part in (ELBOW_R,ELBOW_L):
            right = part == ELBOW_R
            t = (x+3)/48 if right else ((x-37)*21-(y-22)*8+(z-131)*34)/(21**2+8**2+34**2)
            twist = smooth(.24,.91,t)
            return {'Forearm' if right else 'GuardForearm':1-twist,
                    'ForearmTwistR' if right else 'ForearmTwistL':twist}
        if part in (REAR, LEAD, SHOE_R, SHOE_L):
            key = 'Rear' if part in (REAR,SHOE_R) else 'Lead'
            if part in (SHOE_R,SHOE_L):
                toe = smooth(13.,23.,x-(-34 if part == SHOE_R else 28))
                return {key+'Toe':toe,key+'Foot':1-toe}
            hip = smooth(101.,127.,z)
            shin = smooth(76.,50.,z)
            ankle = smooth(24.,12.,z)
            return {'Pelvis':hip,key+'Thigh':1-hip-shin,key+'Calf':shin-ankle,key+'Foot':ankle}
        pelvis = smooth(144.,123.,z)
        ribs = smooth(140.,166.,z)
        shoulder = .32*smooth(161.,182.,z)*smooth(18.,34.,abs(y))
        return {'Pelvis':pelvis,'Spine':1.-pelvis-ribs,'Chest':ribs-shoulder,
                'ClavicleR' if y < 0 else 'ClavicleL':shoulder}

    return skeleton(), weights, FINISHES
