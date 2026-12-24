"""Rowan's editable sculpt. Loaded by sculpt.py, X forward and Z up in cm.

The profile controls form one continuous head from chin to crown. Sculpted
folds, eyelids and clumps use the same skin surface as their attachment.
The side camera sees the edge of each feature, so no flat face decal is used.
"""
from functools import lru_cache
from math import acos, cos, exp, pi, sin, sqrt, tau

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
CLOTH, SKIN, HAIR, EYE, LIP, HIDE, SEAM, SCAR = range(8)
FINISHES = [(.89, 0, .05, .13, .65), (.59, 0, .075, .24, .10),
            (.74, 0, .05, .19, .28), (.26, 0, .09, .44, .01),
            (.49, 0, .06, .26, .08), (.68, 0, .04, .21, .55),
            (.94, 0, .03, .12, .64), (.64, 0, .07, .18, .10)]
TORSO, ARM_R, ARM_L, HAND_R, HAND_L, HEAD, NECK = range(7)
ELBOW_R, ELBOW_L, REAR, LEAD, SHOE_R, SHOE_L = range(7, 13)


class Sculpt:
    def __init__(self):
        self.vertices, self.faces, self.dyes = [], [], []
        self.regions, self.finishes, self.locks = [], [], []
        self.expression = []

    def patch(self, columns, rows, sample, finish, region=HEAD, *, loop=False, reverse=False, hair=False, control=None):
        """Sample a surface. The sample returns a coordinate and linear color."""
        stride = columns if loop else columns+1
        start = len(self.vertices)
        for j in range(rows+1):
            for i in range(stride):
                point, tint = sample(i/columns, j/rows)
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
        obj = new_mesh('Rowan', self.vertices, self.faces)
        m = obj.data
        colors = m.color_attributes.new(name='Dye', type='FLOAT_COLOR', domain='POINT')
        m.color_attributes.active_color = colors
        colors.data.foreach_set('color', self.dyes)
        for name, values in (('part_index', self.regions), ('finish_index', self.finishes),
                             ('hair_region', self.locks)):
            m.attributes.new(name, 'INT', 'POINT').data.foreach_set('value', values)
        return obj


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
    offset = 1.72*brow-1.72*orbit+1.09*bone-.78*cheek-.54*inset-.17*wrinkle
    offset -= .34*bell(u, 3.33+.44*(211.2-z), .36)*bell(z, 210.04, .83)
    offset -= .19*bell(u, 6.78, 2.93)*bell(z, 214.86+.05*(u-6.75)**2, .4)
    offset -= .12*bell(u, 9.84, 1.51)*bell(z, 217.24+.35*(u-8.34), .30)
    # The lower lid transitions into a short orbital bag and cheek plane.
    offset += .32*bell(u, 6.65, 2.71)*bell(z, 215.52+.082*(u-6.46)**2, .63)
    offset -= .08*bell(u,8.94,1.16)*bell(z,216.65-.73*(u-8),.22)
    if 208.1 < z < 221.2:
        offset += .86*bridge*bell(u, 0, ridge*1.04) + 1.23*ala*bell(u, 2.54, 1.01)
        offset -= .88*bell(u, 1.98, .59)*bell(z, 209.14+.11*u, .30)
    if 199 < z < 214:
        # Nasolabial fold, philtrum, lips and labiomental crease.
        offset -= .38*bell(u, 3.23+.52*(209.46-z), .43)*bell(z, 208., 2.08)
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
    u = abs(y)
    # Face painted in broad temperature zones. The temple recedes into a
    # muted purple brown, the weathered cheek and nose take the warmth.
    tone = mix(rgb(0x6f4147), rgb(0xe6a26c), .11+.67*front+.09*bell(z, 215, 12))
    tone = mix(tone, rgb(0x9d5543), .46*bell(u,10.47,2.96)*bell(z,218.2,4.13))
    tone = mix(tone, rgb(0xf4bd82), .31*bell(u,4.01,5.67)*bell(z,224.8,4.73))
    tone = mix(tone, rgb(0xa14635), .71*bell(u,2.81,1.21)*bell(z,210.7,1.15))
    tone = mix(tone, rgb(0x944841), .52*bell(u,4.71,.9)*bell(z,207.5,1.32))
    tone = mix(tone, rgb(0xcc5941), .55*bell(u,8.11,3.71)*bell(z,211.57,2.01))
    tone = mix(tone, rgb(0xba6246), .49*bell(u, 8.34, 3.11)*bell(z, 212.7, 2.29))
    tone = mix(tone, rgb(0x955a54), .48*bell(u, 6.79, 3.37)*bell(z, 215.52, .88))
    tone = mix(tone, rgb(0x652f29), .87*bell(u, 6.01, 4.81)*bell(z, 217.54, 2.19))
    tone = mix(tone, rgb(0x764334), .28*bell(u, 7.15, 2.17)*bell(z, 208.33+.61*(u-7.), 1.49))
    tone = mix(tone, rgb(0x602e2d), .47*bell(u, 6.78, 2.93)*bell(z, 214.86+.079*(u-6.75)**2, .34))
    tone = mix(tone, rgb(0xef996c), .53*bell(u,6.44,3.12)*bell(z,215.49+.078*(u-6.56)**2,.46))
    tone = mix(tone, rgb(0xf9bf86), .39*bell(u, 9.32, 2.84)*bell(z, 213.77+.35*(u-8.), 1.05))
    tone = mix(tone, rgb(0xffc588), .43*bell(u, 1.2, 1.)*bell(z, 213.78, 4.41))
    tone = mix(tone, rgb(0xd4724c), .66*bell(u, 0., 3.5)*bell(z, 210.68, 1.39))
    tone = mix(tone, rgb(0x632c28), .88*bell(u, 1.93, 2.64)*bell(z, 209.05, .58))
    beard_edge = 205.74 + .16*u + 4.4*smooth(6.3, 12.4, u)
    shade = smooth(beard_edge+2.55,beard_edge-.68,z)*smooth(3.2, 7.18, u)
    tone = mix(tone, rgb(0x674847), .83*shade)
    tone = mix(tone, rgb(0x654c50), .44*smooth(204.55,202.,z))
    grain = noise.noise(V((y*1.91,z*1.73,1.29)))
    tone *= 1.+.22*grain*shade
    # Dusting of sun spots across the nose and cheekbone avoids symmetry.
    tone = mix(tone, rgb(0x703429), .64*smooth(.39,.82,grain)*bell(z,212.93,1.45))
    tone = mix(tone, rgb(0xd7825a), .45*bell(z,210.5,.54)*bell(u, .0, 1.33))
    tone = mix(tone, rgb(0x78372b), .53*bell(z,217.85,1.52)*bell(u,1.44,1.12))
    if 201.3 < z < 207.7:
        m = z-lip_line(y)
        tone = mix(tone, rgb(0x8f3836 if m > 0 else 0xc6725c),
                   exp(-(u/4.58)**4)*bell(m, -.1, .87))
        tone = mix(tone, rgb(0x401c21), exp(-(u/4.78)**6)*bell(m, 0, .22))
        tone = mix(tone, rgb(0x481f1e), .93*bell(m,-1.57,.47)*bell(u,0.,4.18))
    if y < -6:
        w = bell(u, 9.1, 1.23)
        tone = mix(tone, rgb(0xa25137), .43*w*bell(z, scar_height(u), .47))
        tone = mix(tone, rgb(0xffcd96), .69*w*bell(z, scar_height(u)+.34, .21))
    return tone * smooth(.0, .9, .78+.35*front) * (.80+.2*front+.047*noise.noise(V((y*.68, z*.53, 2.2))))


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
        return V((face(-y,z)+.061, -y, z)), mix(rgb(0x883a2b),rgb(0xffc38c),smooth(.35,.77,v))
    m.patch(29,5,nick,SCAR,reverse=True)
    for s in (-1, 1):
        def nostril(u, v):
            y = s*lerp(1.04, 2.89, u)
            z = 209.17+.10*abs(y)+(2*v-1)*(.01+.17*sin(pi*u))
            return V((face(y, z)+.15, y, z)), rgb(0x522423)*(.65+.33*v)
        m.patch(16, 5, nostril, SKIN, reverse=s < 0)
        eye(m, s)
        ear(m, s)
        brow(m, s)


def eye(m, sign):
    # Two curved lids meet at a medial tear duct. The outer corner turns
    # around the temple, so the far eye recedes in a three-quarter view.
    def rim(u, v):
        un = clamp(u)
        y = 3.25+5.92*u
        arc = sin(pi*un)**.71
        center = 216.83+.27*u+.085*sin(tau*un)-.04*sign
        z = center+lerp(-.72*arc, .87*arc, v)+.032*(2*v-1)
        return y, z

    def globe(y, z):
        return 23.85 + sqrt(max(.06, 4.61**2 - (y-5.01)**2 - (z-217.16)**2)) - .33*(y-5.01)

    def sclera(u, v):
        y, z = rim(u, v)
        x = globe(y, z)
        # Amber reflected in the underside of a storm-blue iris.
        radius = sqrt(((y-6.15)/1.33)**2+((z-217.28)/1.22)**2)
        tint = mix(rgb(0x784c46), rgb(0xecceae), .86-.64*v-.83*abs(2*u-1)**2)
        iris = mix(rgb(0x1a303e), rgb(0x5faaab), .26 + 1.13*(1-v))
        iris *= .83+.14*sin(28*acos(min(1., max(-1., (y-6.15)/(1.33*radius+.001)))))
        iris = mix(iris, rgb(0x132435), smooth(.74, .98, radius))
        iris = mix(rgb(0x110f19), iris, smooth(.43, .62, radius))
        tint = mix(tint, iris, smooth(1.12, 1., radius))
        tint = mix(tint, rgb(0x9b4739), smooth(.135,.057,u))
        # The upper lid shades the pupil. A tiny cool sky reflection is
        # carried by the iris paint. The corneal glint remains dynamic.
        tint *= (.63+.37*sin(pi*u))*(1.02-.54*v**3)
        glint = bell(y,6.16-sign*.43,.18)*bell(z,217.56,.15)
        tint = mix(tint, rgb(0xffedd8), glint)
        return V((x, sign*y, z)), tint

    def gaze(u, v):
        # Constrain the outer corners. Surrounding eye white compresses into
        # the wet line when the upper lid closes over the iris.
        arc = sin(pi*u)**.71
        blink = (.038+.88*arc)*v
        focus = .63*(sin(pi*u)*sin(pi*v))**.69
        return blink, min(1.-blink, focus)

    m.patch(60, 19, sclera, EYE, reverse=sign < 0, control=gaze)
    for upper in (False, True):
        def lid(u, v):
            y, z = rim(u, float(upper))
            d = 1 if upper else -1
            outer = y + (.67+u*.72)*(2*u-1)
            height = 1.91 if upper else 2.17
            h = z+d*height*(.31+.69*sin(pi*u)**.67)*v
            a = lerp(y, outer, v)
            x = lerp(globe(y, z)+.04, face(sign*a, h)-.26, smooth(0.,1.,v)**.81)
            x -= .39*smooth(.86,.995,u)*sin(pi*v)
            x += (.42 if upper else .53)*sin(pi*v)*(.13+.87*sin(pi*u))
            tint = mix(rgb(0x572b2c if upper else 0x925047), complexion(sign*a, h, .82), v**.61)
            tint *= .94+.24*sin(pi*v)
            if upper:
                tint = mix(rgb(0x321a1b), tint, smooth(.035, .14, v))
            else:
                tint = mix(tint, rgb(0xffc194), .68*bell(v,.15,.09))
                tint = mix(tint, rgb(0x8a4544), .62*bell(v,.65,.14))
            tint = mix(tint, rgb(0xbc6454), smooth(.14, .01, u)*bell(v,.21,.2))
            return V((x, sign*a, h)), tint
        def blink(u, v):
            return ((.046+.95*sin(pi*u)**.71)*(1.-v)**1.47 if upper else 0., 0.)

        m.patch(42, 13, lid, SKIN, reverse=(sign < 0) == upper, control=blink)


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
    def arc(u, v):
        a = sin(pi*u)**.63
        y = 1.54+9.94*u
        z = 218.64+1.07*sin(pi*(u-.07))+.71*u-.28*s*bell(u,.38,.4)-.17*bell(u,.03,.2)
        z += (.33+2.02*a*(1.29-u))*(v-.5)+.48*(1-u)*(1-v)
        y += .48*v+.17*sin(9*u)*v
        d = a*(.13+.59*sin(pi*v)+.023*sin(32*u-3.1*v))-.04
        z += .28*bell(u,.62,.17) -.28*bell(u,.26,.24) + .044*sin(35*u+2.1*v)
        tint = mix(rgb(0x2f1a18), rgb(0x99462c), .18+.46*v+.16*sin(41*u-3.8*v)+.09*sin(67*u-2*v))
        return V((face(s*y,z)+d,s*y,z)), tint
    m.patch(44, 8, arc, HAIR, reverse=s < 0, control=lambda u,v:(.09,0.))

    # Lost edges along the high side break the stamped outline of the brow.
    for j in range(4):
        def feather(u, v):
            a = sin(pi*u)**.63
            y = 2.33+j*1.92+u*(2.86-.14*j)
            center = 218.75+1.15*sin(pi*((y-1.5)*.103-.06))+.058*y+.31*bell(y,7.56,1.2)-.31*bell(y,4.12,1.82)
            z = center+.67*(u-.3)-.16*j+.23*v*a-.2*s*bell(y,4,2.25)
            return V((face(s*y, z)+.19+.32*a,s*y,z)), rgb(0x763522)*(.86+.41*v)
        m.patch(10, 3, feather, HAIR, reverse=s < 0, control=lambda u,v:(.09,0.))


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

    def clump(path, size, facing, light, dark=0x391d1c, seed=0., detail=18, steps=15):
        guide = [V(v) for v in path]
        # Give adjacent locks a shared sweep but separate their tips.
        for i,p in enumerate(guide):
            p.x -= .71*smooth(204., 197., p.z)+.18*smooth(198.,193.,p.z)
            p.y += .41*sin(1.16*i+.31*p.y) * smooth(204., 197., p.z)
        detail = 2*detail if detail >= 16 else 14
        widths = [V(w) for w in size]
        animated = isinstance(facing, list)
        outward = None if animated else V(facing).normalized()

        @lru_cache(maxsize=steps+1)
        def frame(v):
            mid = cubic(guide,v)
            tangent = (cubic(guide, v+.002)-cubic(guide,v-.002)).normalized()
            outward_at = cubic(facing,v) if animated else outward
            across = tangent.cross(outward_at).normalized()
            normal = across.cross(tangent).normalized()
            return mid, normal, across, cubic(widths,v)

        def strand(u, v):
            a = tau*u
            phase = a+seed+.13*sin(3.8*v+seed)-.15*v
            mid, normal, across, radii = frame(v)
            width, depth = radii
            groove = .49*cos(6*phase-1.2*v)+.32*cos(4*phase-.7*v)+.19*cos(9*phase)
            strokes = .52*sin(12*phase+1.3*v)+.26*cos(7*phase-2.8*v)+.22*cos(5*phase+6.5*v)
            fluting = 1+.092*groove+.041*strokes
            edge = sin(a)*fluting*max(.034, width)
            ridge = cos(a)*fluting*max(.032, depth*.85)
            x = mid + normal*ridge + across*edge
            intensity = .10+.41*sin(pi*v*.92)+.23*max(cos(a),0)+.18*groove+.21*strokes
            intensity -= .20*smooth(.73,1.,v)
            tint = mix(rgb(dark), rgb(light), intensity)
            tint = mix(tint, rgb(0xe0ad72), .14*smooth(.52,.92,strokes)*smooth(.01,.47,v))
            if x.z > 220:
                tint *= 1.+.19*sin(8*phase+1.51*v)+.14*sin(11*phase+.77*v)
            return x, tint*(.9+.21*groove+.12*max(0.,cos(a))**7)
        m.patch(detail, steps, strand, HAIR, loop=True, hair=True)

    for s in (-1, 1):
        def sweep(path, size, facing, *args, **kwargs):
            clump([(x, s*y, z) for x,y,z in path], size, (facing[0], s*facing[1], facing[2]),
                  *args, **kwargs)

        # Sideburn, hollow below the cheek and two unequal low forks.
        sweep([(16,12.3,223.2),(18.3,12.9,218.2),(19.3,13,210.1),(18.7,12.6,204.6),(18.4,10.6,200.1)],
              [(.8,.44),(2.14,.92),(2.09,1.07),(1.71,.87),(.07,.09)], (.31,1,.0), 0x944429)
        sweep([(19.8,11.2,211.2),(18.5,12.4,206.4),(17.8,11.2,201.6),(19.1,10.2,196.2)],
              [(.67,.32),(2.24,1.23),(2.51,1.78),(.04,.06)], (.02,1,.0), 0x893822, seed=2.4)
        sweep([(20.5,12.3,214.44),(21.7,12.,209.48),(22.9,11.5,204.8),(22.2,11.5,200.12),
               (21.2,9.3,195.44+.5*s)],
              [(.1,.06),(2.02,.84),(2.96,1.68),(2.52,1.78),(.07,.06)], (.45,1,.03), 0xb65a2e, seed=1.25)
        sweep([(23.04,10.31,209.41),(24.61,10.12,206.91),(25.28,10.71,202.68),
               (25.33,10.41,198.45),(23.81,7.65,193.6+.4*s)],
              [(.47,.13),(2.11,1.34),(2.72,1.69),(2.43,1.40),(.04,.04)], (.53,1,0), 0xc05f32, seed=5.11)
        sweep([(26.99,6.87,206.27),(28.47,7.32,203.42),(28.07,8.17,199.3),
               (27.2,7.56,196.35),(24.84,6.46,193.3-.47*s)],
              [(.67,.28),(2.29,1.39),(2.55,1.76),(1.69,1.22),(.06,.04)], (.87,.82,0), 0xbd572b, seed=1.8)
        sweep([(29.06,3.18,203.76),(29.95,4.05,201.12),(29.71,4.42,197.48),
               (29.43,4.55,195.21),(27.19,4.68,192.72+.72*s)],
              [(.91,.43),(2.67,1.55),(2.52,1.8),(1.59,1.39),(.04,.06)], (1,.38,0), 0xcf6633, seed=3.6)
        # A short moustache parts at the philtrum and turns down just
        # beyond the corner of the mouth, leaving the lower lip in light.
        sweep([(29.44,-.17,207.61),(30.3,1.41,207.17),(30.34,3.47,206.72),
               (28.88,5.62,205.31),(27.94,7.31,203.68),(27.16,8.46,202.18+.43*s)],
              [(.51,.52),(1.12,.85),(1.06,.84),(1.24,.94),(.84,.76),(.06,.04)], (1,.21,.08),
              0xbf542b,seed=1.1,detail=24)
        sweep([(29.04,.07,208.38),(30.32,2.59,207.75),(29.35,5.65,206.52),(27.12,8.52,205.06),
               (26.68,9.35,203.45)],
              [(.22,.16),(.72,.51),(.92,.76),(.81,.81),(.02,.06)], (1,.34,.1),
              0xcd6936,seed=2.52,detail=16)
        sweep([(26.01,6.35,206.56),(28.63,6.71,206.34),(27.93,8.91,205.24),(27.21,10.27,202.87),
               (26.03,11.17,201.15)],
              [(.2,.07),(.83,.73),(1.31,1.02),(.98,.75),(.05,.06)], (1,.54,.17),
              0xad522e,seed=-.3,detail=16)
        sweep([(27.73,5.47,205.51),(29.46,5.29,204.69),(29.24,6.13,201.55),(27.58,8.32,199.71)],
              [(.19,.18),(.92,.61),(.93,.65),(.03,.04)], (1,.42,0),
              0xaf5c28,seed=-.55,detail=16)
        # Several strands nestle across the main forms, with short
        # pale-tipped locks at the temple and at the corner of the jaw.
        sweep([(18.87,12.61,219.2),(19.37,13.88,213.82),(19.6,13.61,208.4),(18.7,13.53,204.64)],
              [(.65,.31),(.78,.53),(.71,.48),(.03,.04)], (.21,1.,.01),
              0xa5532e,seed=1.14,detail=16)
        sweep([(20.53,12.47,212.1),(20.67,13.01,209.71),(20.8,13.01,205.4),(19.1,12.93,201.2)],
              [(.17,.31),(.67,.52),(.71,.53),(.04,.04)], (.31,1.,.01),
              0xb55f35,seed=4.21,detail=16)
        sweep([(22.38,12.19,210.3),(23.31,12.62,206.03),(23.96,12.7,202.66),(24.31,11.79,198.92),
               (21.73,10.92,196.53+s*.4)],
              [(.16,.14),(.71,.54),(.92,.64),(.68,.57),(.03,.04)], (.48,1.,.01),
              0xc77142,seed=1.33,detail=16)
        sweep([(24.43,10.84,208.7),(25.56,11.21,205.76),(26.88,11.19,201.79),
               (26.98,10.66,199.63),(25.74,10.29,196.55)],
              [(.16,.14),(.74,.55),(1.21,.67),(.91,.72),(.04,.04)], (.51,1.,0),
              0xb1572c,seed=5.63,detail=16)
        sweep([(27.21,7.95,205.67),(28.33,9.1,202.76),(28.86,9.51,199.48),
               (28.41,8.39,196.96),(27.72,6.61,193.66+.33*s)],
              [(.12,.11),(.94,.65),(1.04,.8),(.61,.62),(.04,.04)], (.84,.72,.01),
              0xbe612f,seed=3.82,detail=16)
        sweep([(28.89,5.12,204.68),(29.45,6.82,201.81),(30.15,6.38,198.69),
               (29.66,6.17,196.15),(28.03,5.86,193.59-.44*s)],
              [(.18,.12),(.79,.73),(1.16,.91),(.61,.72),(.03,.04)], (1,.49,.01),
              0xc76b31,seed=1.51,detail=16)
        sweep([(29.81,1.01,203.66),(30.65,2.24,201.1),(31.57,2.46,197.84),(31.12,2.38,195.33),
               (29.32,1.59,192.1+s*.40)],
              [(.15,.11),(.87,.48),(.93,.71),(.64,.58),(.05,.04)], (1,.06,.0),
              0xd87935,seed=4.11,detail=16)
        # Short hairs grow off the larger carved masses.
        for i in range(4):
            x, y, z = [(22.75,12.42,210.2), (25.9,10.85,207.), (28.4,8.73,202.82),
                       (30.55,5.73,200.44)][i]
            sweep([(x,y,z),(x+.46,y+.48,z-2.24),(x+.84,y+.46,z-4.16),(x+.11,y-.38,z-6.7)],
                  [(.1,.08),(.51,.34),(.52,.36),(.04,.03)], (i*.31+.16,1-.18*i,.04),
                  0xc27c49 if i == 1 else 0xb4592b, seed=i+.72, detail=10,steps=9)

    clump([(29.28,-.08,204.23),(30.26,-.12,201.83),(30.63,-.42,198.57),
           (30.47,-.18,195.28),(28.43,.96,191.82)],
          [(.76,.16),(2.83,1.11),(3.23,1.73),(2.94,1.72),(.04,.06)],
          (1,0,.1), 0xcd632e,seed=5.8,detail=24)

    clump([(29.12, .23,204.06),(29.71,.37,203.25),(30.04,.14,202.34),(30.68,-.24,200.5)],
          [(1.25,.17),(1.75,.34),(1.34,.58),(.07,.04)], (1,0,0), 0xac4c25,seed=.35,detail=16)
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
        line += .11*sin(12*a)+.15*cos(22*a)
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
        tint = mix(rgb(0x321a1d),rgb(0x87402a),.17+.64*v+.12*c+.59*tuft)
        return p,tint

    m.patch(116, 32, scalp, HAIR, loop=True)

    def tuft(guide, widths, dye, seed):
        path, normals = [], []
        for angle,v,lift in guide:
            p,_ = scalp(.5+angle/tau,v)
            normal = V((cos(angle),sin(angle),.07+1.79*v**2)).normalized()
            path.append(p+normal*lift)
            normals.append(normal)
        clump(path,widths,normals,dye,seed=seed,detail=15,steps=18)

    # The side locks flow behind the temple and separate around the ear.
    for s in (-1,1):
        for j in range(7):
            a = .88-.029*j+.067*sin(3.35*j)
            h = .04*s
            v = .083*j
            tuft([(s*a, .01+.012*j, -.11),
                  (s*(a+.25),.15+.79*v+h,.37),
                  (s*(a+.78),.16+.82*v+h,.49),
                  (s*(a+1.24),.235+.93*v,.63),
                  (s*(a+1.69),.24+.76*v,.47),
                  (s*(a+2.04),.143+.73*v,.19)],
                 [(.16,.09),(1.05,.58),(1.63,.76),(1.79,1.01),(1.06,.69),(.03,.04)],
                 [0x8e3f23,0xa44d25,0x923b20][j%3],1.23*j)
        for j in range(6):
            a = 1.87+.23*j+.03*s
            h = .23+.14*sin(5*j)
            tuft([(s*(a-.46),.34+h,.06),(s*(a-.16),.36,.39),
                  (s*a,.16,.32),(s*(a+.092),.03,.52),
                  (s*(a+.12),-.06-.075*sin(j),.17)],
                 [(.17,.08),(1.71,.9),(1.89,.85),(1.15,.71),(.03,.05)],
                 [0x8e3f23,0xad502c,0x834129][j%3],1.51*j+.18*s)
        # Short temple curls break the long surface along the ear.
        tuft([(s*1.12,.55,.24),(s*1.21,.33,.77),(s*1.3,.1,.98),
              (s*1.25,-.16,.36),(s*1.19,-.32,.17)],
             [(.23,.21),(1.42,.76),(1.61,.94),(1.2,.86),(.04,.07)],0x944424,1.22*s)
        tuft([(s*.69,.2,.32),(s*.96,.28,.71),(s*1.12,.26,.95),(s*1.41,.18,1.21),
              (s*1.71,.08,1.04)],
             [(.31,.19),(1.61,.93),(1.47,.97),(.74,.59),(.07,.06)],0xb7582e,1.1*s)

        clump([(25.8,s*8.45,227.9),(23.7,s*10.71,230.5),(17.4,s*13.16,231.42),
               (10.01,s*13.21,230.3),(5.11,s*11.76,227.49),(2.51,s*9.25,223.74)],
              [(.43,.24),(2.03,.99),(2.36,1.06),(1.81,1.23),(1.30,.75),(.04,.07)],
              (.07,s,.39),0x98441f,seed=s*.79,detail=16,steps=22)
        clump([(25.01,s*8.43,227.05),(22.2,s*11.01,228.2),(16.07,s*13.97,228.8),
               (10.92,s*14.14,227.48),(6.06,s*12.82,224.94)],
              [(.25,.16),(1.48,.99),(1.56,1.23),(1.07,.78),(.07,.06)],
              (.16,s,.22),0xb2562c,seed=s*1.8,detail=16,steps=18)

    # Sweep the crown forward then back, with fewer ridges toward the nape.
    # The split runs obliquely across the head rather than straight down it.
    for j in range(-5,6):
        k = abs(j)
        a = .14*j
        z = .37*sin(j*1.75)
        lead = -.88+2.02*j+.32*sin(2.37*j)
        w = 1.0-.01*k*k+.11*cos(2.4*j)
        path = [scalp(.5+a/tau,.03)[0],
                V((30.47-.158*k*k,lead,228.32+.44*k+z)),
                V((28.64-.136*k*k,lead-.83,233.52-.083*k*k+.61*z)),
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
        clump(path,[(.27,.16),(1.77*w,1.07),(2.34*w,1.49),(2.79*w,1.58),
                    (2.49*w,1.34),(2.11*w,1.08),(1.67*w,.84),(1.81*w,.99),
                    (1.96*w,.96),(1.44*w,.85),(.74*w,.5),(.05,.04)],
              [V((c,a,h)).normalized() for c,h in ((1,0),(1,.18),(.81,.71),(.53,.91),
                                                   (.05,1),(-.42,.91),(-.77,.62),(-.9,.38),
                                                   (-1,.21),(-1,.16),(-1,.07),(-1,-.31))],
              [0xa74924,0xb35b2a,0x9c4c25][j%3],seed=1.81*j,detail=16,steps=36)

    for s in (-1,1):
        tuft([(s*1.33,.63,.03),(s*1.71,.76,.71),(s*2.09,.78,1.29),
              (s*2.36,.67,1.46),(s*2.58,.49,1.25),(s*2.64,.32,.67)],
             [(.17,.09),(1.61,.73),(1.9,.93),(1.79,.84),(1.07,.71),(.05,.04)],0x9e4a22,1.84*s)
        tuft([(s*1.22,.59,.03),(s*1.61,.63,.68),(s*2.,.66,1.31),
              (s*2.29,.57,1.71),(s*2.52,.39,1.43),(s*2.55,.24,.93)],
             [(.23,.04),(1.14,.76),(1.72,.81),(1.58,.87),(.83,.57),(.04,.04)],0xaf5329,2.83*s)

    # Short locks sweep across the nape to soften the edge of the crop.
    for j in range(-2,3):
        a = .147*j
        tuft([(pi+a-.16,.54,.49),
              (pi+a+.01,.383,1.27),
              (pi+a+.08,.295,1.47),
              (pi+.78*a+.06,.18,1.21),
              (pi+.69*a-.01,.063+.09*sin(2.41*j),.63)],
             [(.12,.09),(1.44,.62),(1.61,.74),(1.17,.66),(.05,.04)],
             [0x9c4223,0x8b3e21,0x9b4927][j%3],1.91*j+.16)

    tuft([(-.12,.5,1.02),(-.26,.32,1.56),(-.41,.19,2.31),(-.58,.018,1.5),(-.64,-.31,.6)],
         [(.37,.2),(1.87,1.09),(1.34,.97),(.78,.61),(.03,.04)],0xbc5e2e,3.17)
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
    m = Sculpt()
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
