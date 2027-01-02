"""Silhouettes for the last encounter of each region.

Each piece is built into the existing skinned figure, in centimetres.
-X faces Rowan, -Y faces the camera. Keep every moving part on its parent
chain so talons, jaws, nubs and their impact pivots remain in register.
"""
from functools import partial
from math import sin, cos, pi, tau, sqrt

from fabrics import Fabric

from .skin import V, UP, ACROSS, FRONT, SIDES, INK, IVORY, GOLD, STEEL, SUN, ICE, FIRE, Coat, Textile, pigment
from .elders import crystal
from .silk import DYES
from .rift import ivory_tine, scute
from .spirits import arc, AMBER, AZURE, BRONZE, LILAC, NIGHT, OPAL, PEARL


# Reserve polished metal for a few bevels and enamel for the cut lines.
SHALE = (0x29233b, .87, .07, .015)
SILVER = (0xc0d7e4, .51, .41, .05)
COBALT = (0x2b4c78, .6, .36, .02)
IRON = (0x363849, .63, .36, .02)
EMBER = (0xa43820, .74, .18, .07)
SCAR = (0xef3648, .67, .06, .84)
BLOOD = (0x711d36, .86, .13, .03)
BONE = (0xd5b894, .85, .02, .03)
LAPIS = (0x2a2355, .61, .23, .01)
TURQUOISE = (0x317585, .66, .31, .04)
ABYSS = (0x151327, .9, .01, .01)
PALE = (0xa0dfeb, .61, .17, .38)
SUNSET = (0xf5ae70, .64, .13, .48)
# The Loom's shuttles inherit a cloth palette. Keep their hardware
# independent of the dye used by carve() on existing woven panels.
FITTING = Coat('Bronze', BRONZE)
NEAR = -ACROSS


def at(m, bone):
    return m.bones[bone][0]


def carve(m, parts, centre, size, dye=None, shift=(0, 0, 0)):
    """Adapt a rest silhouette, preserving skin weights and joint centres.

    Accumulate the weights at seams before moving a point. Retain the
    original relief painting, luminous eyes and attack focus.
    """
    weights = {}
    for (bone, weight), indices in m.influences.items():
        if bone.startswith(parts):
            for i in indices:
                weights[i] = weights.get(i, 0.) + weight
    origin, offset = V(centre), V(shift)
    if dye is not None:
        tint, finish = pigment(dye)
    for i, w in weights.items():
        v = m.coords[i] - origin
        target = origin + V((v.x * size[0], v.y * size[1], v.z * size[2])) + offset
        m.coords[i] = m.coords[i].lerp(target, w)
        if dye is not None and m.finish[i][2] < .32:
            rgb = V(m.colors[i * 4:i * 4 + 3])
            tint_value = .46 + .82 * sqrt(max(rgb))
            m.colors[i * 4:i * 4 + 3] = rgb.lerp(tint * tint_value, .85 * w)
            if w > .5:
                m.finish[i] = finish
                if dye in m.materials:
                    # Some finale inlays replace the cloth underneath.
                    m.roles[i] = m.materials[dye]
                    m.cuts.pop(i, None)


def relief(m, bone, centre, profile, depth, plate, edge, side=-1):
    """Hammered, bevelled plate. The lip turns back into the body."""
    seat = V(centre)
    out = ACROSS * side
    ring = [V((x, 0, z)) for x, z in profile]
    # The signed area determines winding in the XZ plane.
    if sum(a.cross(b).dot(out) for a, b in zip(ring, ring[1:] + ring[:1])) < 0:
        ring.reverse()
    spine = m.vertex(seat + out * depth, plate, bone, 1.27)
    back = m.vertex(seat - out * depth, plate, bone, .53)
    for i, u in enumerate(ring):
        v = ring[i - 1]
        value = .86 + .43 * (u + v).normalized().z
        a = m.vertex(seat + v * .82 + out * depth * .49, plate, bone, value)
        b = m.vertex(seat + u * .82 + out * depth * .49, plate, bone, value)
        m.faces.append((spine, a, b))
        c = m.vertex(seat + v * .82 + out * depth * .49, edge, bone, value * 1.2)
        d = m.vertex(seat + u * .82 + out * depth * .49, edge, bone, value * 1.2)
        e = m.vertex(seat + v, edge, bone, value)
        f = m.vertex(seat + u, edge, bone, value)
        m.faces.append((c, e, f, d))
        g = m.vertex(seat + v, plate, bone, .72)
        h = m.vertex(seat + u, plate, bone, .72)
        j = m.vertex(seat + v * .91 - out * depth, plate, bone, .48)
        k = m.vertex(seat + u * .91 - out * depth, plate, bone, .48)
        m.faces.extend(((g, j, k, h), (back, k, j)))


def shard(m, bone, root, tip, width, rock, edge):
    """Split stone with an off-centre ridge and a long sheared edge."""
    a, b = V(root), V(tip)
    d = (b-a).normalized()
    side = d.cross(NEAR).normalized()
    normal = side.cross(d)
    points = [a, a.lerp(b, .09)+side*width*.83,
              a.lerp(b, .43)+side*width, b,
              a.lerp(b, .62)-side*width*.69, a.lerp(b, .13)-side*width]
    for s, _ in SIDES:
        out = normal*s
        peak = a.lerp(b, .37)+side*width*.2+out*width*.78
        for j, p in enumerate(points):
            q = points[j-1]
            if (p-peak).cross(q-peak).dot(out) < 0:
                p, q = q, p
            lit = 1.22 if j in (3, 4) else .87 if j in (2, 5) else .61
            paint = edge if j == 4 else rock
            u = m.vertex(peak, paint, bone, 1.08*lit)
            v = m.vertex(p, paint, bone, lit*(1.12 if p == b else .81))
            w = m.vertex(q, paint, bone, lit*(1.12 if q == b else .81))
            m.faces.append((u, v, w))


def stud(m, bone, centre, radius, rim, stone):
    p = V(centre)
    m.oval(bone, p, (radius, .55 * radius, radius), rim, n=14)
    m.oval(bone, p + NEAR * (.4 * radius), (.68 * radius, .39 * radius, .68 * radius), stone, n=14)


def seam(m, bone, path, width, dye):
    m.sweep(bone, path, [width] * len(path), dye, 8, 1)


def fin(m, bone, start, bend, end, width, paint, line, s=-1):
    """A tapered lobe with a narrow ridge on its outer face."""
    a, b, c = map(V, (start, bend, end))
    m.sweep(bone, [a, a.lerp(b, .55), b, c],
            [(width * .42, width * .48), (width * .52, width),
             (width * .39, width * .78), (.24, .5)], paint, 13, 4)
    m.sweep(bone, [a, a.lerp(b, .55) + ACROSS * s * width * .51,
                   b + ACROSS * s * width * .4, c],
            [width * .19, width * .16, width * .11, .16], line, 7, 4)


def web(m, bone, p, q, r, thread):
    """Sag each cross strand slightly between its anchors."""
    for end in (p, r):
        seam(m, bone, [q, end], 1.6, thread)
    for i in (1, 2, 3):
        a = q.lerp(p, i / 3.)
        b = q.lerp(r, i / 3.)
        m.sweep(bone, [a, a.lerp(b, .5) - UP * (i * 1.4), b], [1.2, .96, 1.2], thread, 6, 4)



# Forest, mountaintop and the first kingdoms.

def broodmother(m):
    # A swollen clutch, suspended between ribs of black thorn. Both
    # anchors of the oldest webs move with the abdomen.
    carve(m, 'Tail', (61, 0, 99), (1.05, 1.08, .86), 0x521c36)
    for s, _ in SIDES:
        for j, (x, z, r) in enumerate(((30, 154, 22), (70, 171, 31), (109, 146, 24))):
            p = V((x, s * 18, z))
            m.oval('Tail', p, (.87*r, .95*r, 1.28*r), (0xa8816c, 0xd4b694, 0xb99785)[j], -.23, 18)
            for k in (-1, 1):
                m.sweep('Tail', [p + V((-r*.8, 0, r*.4*k)), p + ACROSS*s*r,
                                 p + V((r*.8, 0, -r*.4*k))], [1, 2, 1], IVORY, 7, 5)
        a = V((5, 20*s, 121))
        b = V((15, 34*s, 203))
        c = V((91, 42*s, 225))
        d = V((151, 22*s, 156))
        m.horn('Tail', a, a + V((-9, 12*s, 43)), b, 15, INK, 14)
        m.horn('Tail', a + V((67, 0, 11)), c - UP*29, c, 16, INK, 14)
        m.horn('Tail', a + V((81, 0, -13)), d - UP*20, d, 17, INK, 14)
        web(m, 'Tail', b, V((54, s*48, 127)), c, BONE)
        web(m, 'Tail', c, V((101, s*46, 114)), d, BONE)
        m.horn('Head', (-53, 22*s, 91), (-59, 36*s, 119), (-39, 34*s, 130), 11, 0x891e34, 13)
    # A red hourglass on the near flank.
    for d in (-1, 1):
        p = V((60, -68, 106))
        relief(m, 'Tail', p + UP*12*d, [(-17, d*11), (17, d*11), (0, -12*d)], 5, BLOOD, SCAR)


def prism(m):
    # A mirror facet opens out of each side of the carapace. The four
    # knees overlap their lower tips, like the shards in the landscape.
    carve(m, 'Tail', (55, 0, 97), (.95, .89, .67), COBALT)
    carve(m, 'Leg', (0, 0, 0), (1, 1, 1), 0x34426b)
    carve(m, ('Body', 'Head'), (0, 0, 0), (1, 1, 1), LAPIS)
    rgb, glass = pigment(ICE)
    for (bone, _), ids in m.influences.items():
        if bone == 'Head':
            for i in ids:
                if m.finish[i] == pigment(FIRE)[1]:
                    m.colors[i*4:i*4+3] = rgb
                    m.finish[i] = glass
                    m.roles[i] = 'Crystal'
    for s, side in SIDES:
        for i, (dx, dz) in enumerate(((-46, 80), (-11, 119), (35, 120), (75, 91), (100, 45))):
            a = V((24+i*14, s*26, 125-5*i))
            p = a + V((dx, s*(20-i), dz))
            shard(m, 'Tail', a, p, 21 if i in (0, 4) else 29,
                    (0x6c8cc7, 0x4ebfbf, 0x6677ae)[i % 3], PEARL if i % 2 else PALE)
        for j in range(4):
            b = f'Leg{j}{side}Shin'
            a, t, _ = m.bones[b]
            shard(m, b, a.lerp(t, .39), a + V((17, 12*s, 14)), 15, TURQUOISE, PALE)
        m.horn('Jaw'+side, (-74, 18*s, 69), (-100, 31*s, 65), (-113, 28*s, 37), 8, PALE, 12)
    relief(m, 'Tail', (65, -53, 106), [(-44, 9), (-21, 38), (17, 44), (40, 12),
           (30, -22), (-11, -34)], 13, LAPIS, PEARL)
    relief(m, 'Tail', (65, -66, 111), [(-18, 0), (3, 25), (20, 7), (0, -17)], 8, PALE, SILVER)


def summit(m):
    # Rime has frozen the wing spars into long blue, ice-edged pennants.
    carve(m, ('Wrist', 'Fan'), (-15, 0, 118), (1., 1., 1.), COBALT)
    carve(m, 'Neck', (-60, 0, 119), (1., 1.18, 1.26), PEARL)
    for s, side in SIDES:
        root = V((-83, 20*s, 143))
        m.sweep('Head', [root, root + V((6, 12*s, 41)), root + V((41, 21*s, 62)),
                         root + V((54, 25*s, 86))], [14, 11, 7, .45], IVORY, 17, 5)
        for j in range(3):
            a = root + V((19*j, 11*s, 6*j))
            fin(m, 'Neck', a, a + V((9, 14*s, 41)), a + V((28, 29*s, 61-j*7)),
                11, TURQUOISE, PALE, s)
        # Rime follows each of the four actual spars in flight.wings().
        # This keeps the web clear through the full folding stroke.
        bone = 'Fan'+side
        wrist = at(m, bone)
        for i, (x, y, z) in enumerate(((143, 80, 28), (159, 111, 58),
                                       (149, 146, 89), (121, 178, 136))):
            tip = at(m, 'Breast')+V((x, s*y, z))*1.05
            mid = wrist.lerp(tip, .5)+UP*13
            outside = ACROSS*s*3.8+UP*2
            m.sweep(bone, [wrist, mid, tip], [8, 6, .6], 0x3a7597, 13, 6)
            m.sweep(bone, [wrist+outside, mid+outside, tip], [4, 3, .3],
                    PALE if i%2 else TURQUOISE, 9, 6)
            m.horn(bone, tip.lerp(mid, .31), tip, tip+(tip-mid).normalized()*19+UP*9, 5, PALE)
    for i in range(4):
        key = 'Rudder'+str(i)
        a = at(m, key)
        shard(m, key, a, a+V((29, 0, 43-i*3)), 17, COBALT, PALE)


def shade(m):
    # A breached, still-chained funerary slab trails the shade. The
    # catacomb seals are scored into the stone, with a gap at its centre.
    carve(m, ('Robe', 'Coat'), (9, 0, 85), (.83, 1., .92), 0x234349)
    carve(m, ('Chest', 'Cape'), (0, 0, 124), (1., 1.08, 1.), 0x37314e)
    for j, (x, z, h) in enumerate(((48, 172, 84), (96, 163, 68))):
        p = V((x, 3, z))
        relief(m, 'Chest', p, [(-19, -h), (-21, h*.74), (0, h), (22, h*.65),
               (15, -h*.74), (4, -h*.83)], 13, IRON, BRONZE)
        for k in range(3):
            a = p + V((-9, -15, k*22-16))
            seam(m, 'Chest', [a, a+V((10, 0, 9)), a+V((17, 0, 1))], 1.8, PALE)
        shard(m, 'Chest', p + UP*h*.6, p + V((11, 0, h+14)), 15, TURQUOISE, PALE)
    for i in range(8):
        p = V((14+12*i, -21, 161-25*sin(i*pi/7)))
        arc(m, 'Chest', p, FRONT*9, UP*(5 if i % 2 else 8), 0, tau, 2, 2, GOLD, 10)
    for j in range(3):
        p = V((22, -32, 79-j*11))
        fin(m, 'Robe', p, p+V((47, 5, -36)), p+V((110, 14, -8-j*13)), 11, 0x225052, PALE)


# Fittings for the three giant chieftains. Work in the face of each
# fitting, where +x leads toward the cape and +z toward the crest.
def _boss_plate(m, bone, centre, profile, depth, body, rim, edge, *, cleaver=False):
    """A dished steel shell with a rolled return and a recessed inner rail.

    Return the same surface used to forge the shell so that engraving,
    channels and stone settings can follow it without floating at the ends.
    """
    ring = [V((x, 0., z)) for x, z in profile]
    if sum(a.cross(b).dot(NEAR) for a, b in zip(ring, ring[1:]+ring[:1])) < 0:
        ring.reverse()
    lip = []
    for i, p in enumerate(ring):
        a = p.lerp(ring[i-1], .24)
        b = p.lerp(ring[(i+1) % len(ring)], .24)
        for j in range(7):
            t = j/6
            lip.append(a.lerp(p, t).lerp(p.lerp(b, t), t))
        lip.append(b.lerp(ring[(i+1) % len(ring)], .3))

    # Signed distance to each supporting line, divided by its distance
    # from the seat. The largest value is the exact local radius.
    normals = []
    for a, b in zip(lip, lip[1:]+lip[:1]):
        n = (b-a).cross(NEAR)
        normals.append(n / n.dot(a))

    def surface(x, z, lift=0.):
        u = max(x*n.x + z*n.z for n in normals)
        rise = depth*(.96 - .79*u*u)
        if cleaver:
            rise -= depth*min(1.,max(0.,.36-x*.083))*max(0.,u-.59)*1.46
        return centre + V((x, -rise-lift, z))

    # Radius, forward projection, enamel, hand-painted light.
    rows = [(.77,-.97,body,.36), (.94,-.78,body,.52), (.985,-.39,body,.46),
            (1.,-.16,rim,.57), (1.,.07,rim,.86), (.986,.21,edge,1.26),
            (.956,.31,edge,1.11), (.925,.365,rim,.94), (.893,.38,rim,.69),
            (.872,.365,rim,.56), (.857,.33,body,.36), (.838,.35,body,.42),
            (.823,.41,edge,.91), (.804,.46,body,.72), (.753,.512,body,.93),
            (.64,.636,body,1.03), (.5,.763,body,1.09), (.33,.874,body,1.14),
            (.16,.94,body,1.19)]
    start = len(m.coords)
    count = len(lip)
    for j, (radius, rise, paint, light) in enumerate(rows):
        row = len(m.coords)
        for v in lip:
            n = v.normalized()
            rake = .86 + radius*(.25*n.z - .12*n.x + .086*sin(3*n.x-1.3*n.z))
            projection, colour, wash = rise, paint, light*rake
            if cleaver:
                # Grind the forward edge to a broad steel bevel. The
                # spine stays as thick as the guard around the fault.
                bevel = min(1., max(0., .36-v.x*.083))
                projection -= bevel * max(0., radius-.59)*1.46*max(0., min(1., (j-2.)*.52))
                if bevel > .55 and 3 <= j <= 14:
                    colour = (0xdfb481, .49, .52, .04) if j < 9 else IRON if j == 14 else STEEL
                    wash = (.69+1.32*max(0., radius-.64))*(1.+.32*n.z+.16*n.x)
                    if j == 5 or j == 11:
                        wash *= 1.44
            m.vertex(centre+v*radius+NEAR*(projection*depth), colour, bone, wash)
        if j:
            m.band(row-count, count)
    pole = m.vertex(centre+NEAR*(.96*depth), body, bone, 1.04)
    back = m.vertex(centre-NEAR*depth, body, bone, .43)
    for i in range(count):
        k = (i+1) % count
        m.faces.extend(((row+i, row+k, pole), (start+k, start+i, back)))
    return surface


def _boss_inlay(m, bone, face, path, width, paint, edge, *, height=1.4):
    """A chisel cut with a deep return, rising to a narrow painted crest."""
    # Round the two rails rather than offsetting a curved centreline.
    # A wide fault otherwise turns inside out at the heel of the notch.
    points = [V((x, z)) for x, z, scale in path]
    guide = []
    for i, p in enumerate(points):
        a = (p-points[max(0, i-1)]).normalized()
        b = (points[min(len(points)-1, i+1)]-p).normalized()
        v = (a+b).normalized()
        guide.append(V((-v.y, v.x))*path[i][2]*width)

    def rounding(controls):
        result = [controls[0]]
        for j in range(1, len(controls)-1):
            p = controls[j]
            a, b = p.lerp(controls[j-1], .23), p.lerp(controls[j+1], .23)
            result.extend([result[-1].lerp(a, .5), a])
            for i in range(1, 7):
                t = i/6
                result.append(a.lerp(p, t).lerp(p.lerp(b, t), t))
        return result+[result[-1].lerp(controls[-1], .5), controls[-1]]

    cuts = [(-1.,-.41,INK,.39),(-.93,.18,INK,.56),(-.69,.51,edge,.93),
            (-.52,.68,paint,1.01),(-.14,1.,paint,1.19),(.47,.82,paint,.83),
            (.63,.46,edge,.91),(.87,.24,INK,.54),(1.,-.46,INK,.43)]
    n = len(cuts)
    for i, (v, axis) in enumerate(zip(rounding(points), rounding(guide))):
        q = len(m.coords)
        rise = height*min(1., axis.length/width+.21)
        for u, h, dye, light in cuts:
            x, z = v+axis*u
            m.vertex(face(x, z, h*rise), dye, bone, light)
        if i:
            for k in range(q, q+n-1):
                m.faces.append((k-n, k, k+1, k-n+1))


def _boss_seal(m, bone, centre, radius, metal, edge, stone, glint, depth=1.):
    """A lathed socket, dark annular groove and split-cut jewel."""
    rings = [(.79,-.48,metal,.46),(.96,-.19,metal,.69),(1.,.03,metal,.74),
             (.98,.17,edge,1.21),(.934,.23,edge,1.08),(.878,.246,metal,.66),
             (.84,.21,metal,.51),(.807,.188,INK,.46),(.769,.214,metal,.67),
             (.736,.29,edge,1.27),(.71,.35,metal,.88),(.676,.33,INK,.63),
             (.64,.36,stone,.48),(.615,.433,stone,.73)]
    n = 40
    start = len(m.coords)
    for i, (width, h, dye, light) in enumerate(rings):
        row = len(m.coords)
        for j in range(n):
            a = j*tau/n
            bevel = 1.-.12*(.5-.5*cos(4.*a))*max(0., (i-8)/5.)
            v = V((cos(a), 0., sin(a)))*bevel
            wash = light*(.86 + .31*v.z - .18*v.x + .09*cos(6*a))
            m.vertex(centre+(v*width+NEAR*(h*depth))*radius, dye, bone, wash)
        if i:
            m.band(row-n, n)
    back = m.vertex(centre+ACROSS*.51*depth*radius, metal, bone, .49)
    for i in range(n):
        m.faces.append((start+(i+1)%n, start+i, back))
    # Ten planes meet around an offset polished table. Keep the dark
    # lower rail visible even against the infernal backlight.
    def table(t):
        return centre+V((.278*cos(t)-.066, -.675*depth, .31*sin(t)+.073))*radius

    for i in range(10):
        a, b = i*tau/10, (i+1)*tau/10
        light = (.81,1.12,1.36,1.22,.62,.39,.19,.47,.84,.51)[i]
        k = len(m.coords)
        for j in range(5):
            p = m.coords[row+(4*i+j)%n]
            m.vertex(p, stone, bone, light*(.62+.074*j))
        l = m.vertex(table(b), stone, bone, 1.16*light)
        r = m.vertex(table(a), glint if i in (2,3) else stone, bone, light)
        m.faces.extend(((k, k+1, r), (k+1,k+2,l,r), (k+2,k+3,l), (k+3,k+4,l)))
    head = m.vertex(centre+V((-.077,-.755*depth,.094))*radius, stone, bone, 1.09)
    for i in range(10):
        m.vertex(table(i*tau/10), glint if i == 3 else stone, bone, .97+.23*sin(i*tau/10))
    for i in range(10):
        m.faces.append((head, head+1+i, head+1+(i+1)%10))


def _boss_plume(m, bone, a, b, c, width, body, edge, side=-1, thick=.68, *, soft=False):
    """An arched, tapered blade, fully formed on the reverse as well."""
    profile = [(-1.,0.,.48),(-.94,.24,1.16),(-.82,.35,1.04),(-.72,.32,.67),
               (-.6,.36,.71),(-.27,.66,.94),(-.12,.83,1.21),(-.04,.92,1.39),
               (.06,.88,1.09),(.24,.63,.66),(.57,.39,.62),(.84,.3,.76),
               (.94,.18,1.09),(1.,.02,.83),(.87,-.27,.68),(.27,-.45,.59),
               (-.22,-.48,.51),(-.8,-.36,.54)]
    if soft:
        # A lock of hide has a rounder cross section than a metal vane.
        profile = [(-1.,.02,.57),(-.82,.44,.87),(-.39,.83,1.19),(-.19,.95,1.32),
                   (.16,.83,1.04),(.51,.49,.81),(.91,.29,.76),(1.,0.,.65),
                   (.65,-.38,.63),(.0,-.52,.53),(-.76,-.33,.54)]
    start = len(m.coords)
    n = len(profile)
    steps = (11 if width > 10. else 8) if soft else 15
    for j in range(steps):
        t = j/steps
        p, q = a.lerp(b, t), b.lerp(c, t)
        v = p.lerp(q, t)
        d = (q-p).normalized()
        u = d.cross(ACROSS*side).normalized()
        normal = u.cross(d)
        r = width*(.018 + .51*(1.-t) + .55*sin(pi*t))*(1.-.11*t)
        if soft:
            r *= 1.12-.37*t
        row = len(m.coords)
        for k, (x, y, value) in enumerate(profile):
            if soft:
                coat = edge if 2 <= k <= 4 else body
                value = .62*value + .34 + .13*cos(4*x+.42*j)
            else:
                coat = edge if k in (1,2,7,12) else body
            m.vertex(v+(u*x+normal*(thick*y))*r, coat, bone, value*(.68+.56*t))
        if j:
            m.band(row-n, n)
    base = m.vertex(a, body, bone, .49)
    tip = m.vertex(c, edge, bone, 1.22)
    for j in range(n):
        k = (j+1)%n
        m.faces.extend(((start+k,start+j,base), (row+j,row+k,tip)))


def _caldera(m, foot, mouth, radius, molten):
    """An uneven column of slag with a folded clinker lip and hot core."""
    height = (mouth-foot).z
    # Distance below the opening, width, mineral and ambient value.
    rows = [(-height,1.32,SHALE,.48),(-height*.63,1.07,SHALE,.71),
            (-height*.51,1.,SHALE,.84),(-25,.84,SHALE,.61),
            (-20,.88,IRON,.63),(-18,.96,EMBER,.87),(-16,1.04,EMBER,1.02),
            (-14,1.066,EMBER,.63),(-13.1,1.074,SHALE,.54),
            (-11,1.083,EMBER,.77),(-7,1.057,EMBER,1.09),
            (-3,1.02,EMBER,1.17),(-1,.961,EMBER,1.14),
            (0,.917,SUNSET,.89),(.3,.866,FIRE,.76),(-2,.81,EMBER,.57),
            (-2.4,.74,FIRE,.87),(-1,.63,molten,1.08),(-.1,.38,molten,1.22)]
    n = 34
    for i, (z, r, paint, value) in enumerate(rows):
        row = len(m.coords)
        seat = mouth.lerp(foot, max(0., -z-13.)/(height-13.))
        for j in range(n):
            a = j*tau/n
            seam = .5+.5*cos(5*a+.042*z)
            scale = r*radius*(.955+.025*sin(3*a)+.019*sin(9*a)+.025*seam)
            rise = (1.39*sin(3*a+.9)+.87*sin(7*a))*min(1.,r)
            p = V((seat.x+scale*cos(a), seat.y+scale*sin(a), mouth.z+z+rise))
            hot = seam > .927 and i in (5,6,7,9,10,11,12)
            m.vertex(p, FIRE if hot else paint, 'Chest', value*(.69+.34*seam+.081*sin(4*a)))
        if i:
            m.band(row-n, n)
        else:
            m.faces.append(tuple(reversed(range(row, row+n))))
    pole = m.vertex(mouth+UP*2., molten, 'Chest', 1.22)
    for j in range(n):
        m.faces.append((row+j, row+(j+1)%n, pole))
    for s in (-1, 1):
        start = mouth+FRONT*radius*.3*s
        mid = start+V((-5.*s, 0., 15.))
        end = start+V((14., 0., 22.-s*5))
        _boss_plume(m, 'Chest', start-UP*2., mid, end, radius*.46, molten, FIRE, soft=True)
        _boss_plume(m, 'Chest', start+NEAR*1.9, mid+NEAR*4.,
                    end.lerp(mid, .44)+NEAR*1.68, radius*.216, SUN, SUNSET, soft=True)


def titan(m):
    # A walking caldera, lit through thin splits between slag plates.
    carve(m, ('Chest', 'Bicep', 'Elbow'), (0, 0, 126), (1.14, 1.08, 1.02), 0x442434)
    for i, (x, z, r) in enumerate(((8, 246, 17), (45, 224, 21), (82, 197, 15))):
        _caldera(m, V((x*.6, 0, 143)), V((x, -5, z)), r, SUN if i == 1 else FIRE)
    bone = 'BicepNear'
    p = at(m, bone)+NEAR*48
    m.oval(bone, p+ACROSS*12, (33.6, 14.85, 29.8), 0x512533, .17, 28)
    clinker = (0x4d3348, .72, .22, .02)
    slag = (0xb34b29, .63, .33, .06)
    face = _boss_plate(m, bone, p, [(-31,9),(-20,26),(12,36),(38,27),
                        (42,-11),(17,-29),(-22,-23)], 11, clinker, slag, EMBER)
    # Three faults widen as they break across the face. Preserve the
    # original triple lightning silhouette, but taper into the seat.
    for i in (-1, 0, 1):
        x = 15*i
        _boss_inlay(m, bone, face, [(x+3+i, 22-3*i*i, .11), (x-5, 5-1.5*i, 1.),
                    (x+4, -1-i, .89), (x-1+i, -20+2*i*i, .12)], 3.82, FIRE, EMBER, height=2.23)
    # Iron dogs bite into the hot casting at the rear of the pauldron.
    for z in (11., -7.):
        boss = face(26., z)
        m.oval(bone, boss, (3.4, 1.87, 3.4), SHALE, n=16)
        m.oval(bone, boss+NEAR*1.18, (2.43, 1.58, 2.43), slag, n=14)
    _boss_seal(m, 'Maul', at(m, 'Maul')+NEAR*19, 15, EMBER, SUNSET,
               (0xff9d24,.36,.09,.97), SUN)


def frozen(m):
    # A burial mantle in white pelt and blue-black ice hangs in long
    # tusks over the sleeping king's shoulders.
    from .gouache import fluted
    carve(m, ('Chest', 'Body', 'Leg'), (0, 0, 93), (1.12, 1.03, 1.), 0x2c4868)
    down = (0xcddde2, .92, .03, .02)
    rime = (0x83a8c4, .81, .08, .03)
    for s, side in SIDES:
        root = V((25, s*21, 152))
        b = root + V((39, s*14, 43))
        c = root + V((75, s*13, 51))
        d = root + V((104, s*19, 77))
        fluted(m, 'Chest', [root,b,c,d], [21.3,15.68,11.54,.24],
               0x244568, 0x77b9d3, n=26, steps=6, rings=5, rough=.58)
        m.sweep('Chest', [root, b+UP*15, c+UP*10, d], [4.6,5.3,2.67,.22], PALE, 13, 5)
        # The burial pelt gathers over the horn. A soft, broken
        # upper tier peels away from the five longer teeth beneath.
        for i in range(5):
            a = V((47+i*14, s*35, 191+10*sin(i*.65)))
            q = a+V((18, 3*s, -28))
            tip = q+V((13.24, 1.*s, -18-i*8))
            dye = rime if i%2 else down
            _boss_plume(m, 'Chest', a-UP*4., q+V((1., s*4, 12.-i)), tip,
                        14.1, dye, down, s, .74, soft=True)
            pin = a+V((-2.,s*(4.-i*.46),-8.6+i))
            turn = q+V((5., s*9.77, 18.+4.*sin(i)))
            end = tip.lerp(q, .62+.11*sin(i*1.7))+ACROSS*s*5
            _boss_plume(m, 'Chest', pin, turn, end, 11., rime, PEARL, s, .67, soft=True)
        bone = 'Bicep'+side
        p = at(m, bone)
        for i in range(6):
            a = p+V((i*10-24, s*21, 24-4*abs(i-2)))
            tip = a+V((19.7, s*11, -37.5-i%3*7))
            dye = down if i%2 else rime
            _boss_plume(m, bone, a+V((-3,0,13)), a+V((-4,s*14,-11)), tip, 14.3, dye, down, s, .8, soft=True)
            _boss_plume(m, bone, a+UP*11+ACROSS*s*6, a+V((-3,s*19,-7)),
                        tip.lerp(a,.35+.07*sin(i))+ACROSS*s*4, 8.4, rime, down, s, soft=True)

    # Set the boss above the existing mail motif without moving the arm.
    p = at(m, 'BicepNear')+V((0, -45.7, 6))
    _boss_plate(m, 'BicepNear', p, [(-28,3),(-11,19),(5,21),(25,10),
                (26,-4),(8,-20),(-13,-17)], 6.21, COBALT, SILVER, PALE)
    _boss_seal(m, 'BicepNear', p+NEAR*5.37, 13, SILVER, PALE,
               (0x295591,.34,.24,.13), ICE, depth=.205)
    p = at(m, 'Maul')+V((0, -25, 15))
    face = _boss_plate(m, 'HandNear', p, [(-40,22),(0,33),(37,21),
                       (29,-24),(-33,-31)], 10, TURQUOISE, SILVER, PALE)
    for s in (-1, 1):
        _boss_inlay(m, 'HandNear', face, [(26*s,14,.08),(17*s,8,.93),
                    (14*s,0,1.),(17*s,-8,.79),(22*s,-13,.1)], 2.91, PALE, SILVER)
        pin = p+V((s*21.3,-11.1,3))
        m.oval('HandNear', pin, (4.3,2.9,4.3), SILVER, n=16)
        m.oval('HandNear', pin+NEAR*2., (3.18,2.,3.21), COBALT, n=16)
    _boss_seal(m, 'HandNear', p+NEAR*10, 15, SILVER, PALE,
               (0x56ccc9,.34,.14,.72), ICE)
    for i in range(4):
        a = V((-44+9*i, -25, 181))
        fluted(m, 'Jaw', [a,a+V((-1,-4,-26)),a+V((8,0,-48+4*i))],
               [6.55,4.2,.18], 0x4e97b9, 0xcdf4ee, n=14, steps=6, rings=2)


def geode(m):
    # The Heart Crystal is a nave of amethyst growing out of a body of
    # stone. Folds over each fist hinge separately from the shoulder.
    from .elder_craft import jewel, plate
    violet = (0x78489a, .52, .27, .06)
    carve(m, ('Heart', 'Leg', 'Head'), (0, 0, 132), (1.09, 1.07, 1.))
    carve(m, 'Arm', (-4, 0, 150), (.97, 1., .74))
    p = V((24, 0, 136))
    m.oval('Basalt', p, (47, 51, 58), LAPIS, .14, 23)
    for i, (x, z) in enumerate(((0, 257), (40, 273), (84, 242), (123, 190), (128, 145))):
        a = p+V((6*i, -13, 11-i*5))
        b = V((x, -18, z))
        jewel(m, 'Basalt', a, b, 33-i*2, violet if i%2 else LAPIS, 0xb0b1fa)
        jewel(m, 'Basalt', a+NEAR*19, b.lerp(a,.28)+NEAR*31, 14, COBALT, PALE)
    for s, side in SIDES:
        b = 'Arm'+side
        q = at(m, b)+ACROSS*33*s
        plate(m, b, q, [(-36, 7), (-21, 31), (9, 42), (42, 11), (27, -26),
               (-5, -36), (-31, -15)], 15, 0x31204f, violet, s)
        a = q+ACROSS*14*s
        jewel(m, b, a-UP*26, a+UP*33, 23, COBALT, ICE)
        b = 'Crook'+side
        for i in range(3):
            a = at(m, b)+V((-17*i, 19*s, -9*i))
            jewel(m, b, a+V((-11, 0, -13)), a+V((16, s*9, 29-i*5)), 13, violet, SILVER)


def tempest(m):
    # A clean eye inside a broken storm sail. The weather vane is
    # suspended off the spine while the tail of the robe whips forward.
    carve(m, ('Cape', 'Robe', 'Coat'), (17, 0, 102), (1.17, 1., .93), 0x286375)
    carve(m, 'Head', (-17, 0, 170), (.96, .98, .98), 0x365c80)
    hub = V((84, 0, 185))
    for j in range(3):
        a = j*tau/3
        arc(m, 'Chest', hub, FRONT*54, UP*54, a, a+1.95, 12, 2, SILVER, 20)
        arc(m, 'Chest', hub, FRONT*45, UP*45, a+.3, a+1.97, 2.5, 1, ICE, 14)
        t = FRONT*cos(a) + UP*sin(a)
        r = UP*cos(a) - FRONT*sin(a)
        p = hub+t*52
        fin(m, 'Chest', p, p+t*27+r*24, p+t*32+r*61, 12, COBALT, GOLD)
    p = V((49, -23, 121))
    for j in range(3):
        a = p - UP*19*j
        fin(m, 'CapeNear', a, a+V((51, -3, -31)), a+V((110-18*j, 0, 6-j*18)), 13, STEEL, PALE)
    p = at(m, 'Gem')
    for s in (-1, 1):
        a = p + FRONT*14*s
        m.sweep('HandNear', [a-UP*17, a+UP*6, a+V((-8*s, 0, 16)), a+V((4*s, 0, 36))],
                [4, 7, 4, .1], GOLD, 9, 1)


# Splintered Rim through the Black Mouth.

def stalker(m):
    # The first wound runs like a hot fissure from the neck to the tail.
    carve(m, ('Spine', 'Neck'), (-27, 0, 100), (1., 1.17, 1.27), 0x5c2736)
    for s, side in SIDES:
        a = V((-65, s*24, 117))
        m.sweep('Neck', [a, a+V((23, s*12, 48)), a+V((42, s*17, 86)),
                         a+V((47, s*21, 122))], [18, 21, 14, .3], SHALE, 14, 4)
        m.horn('Neck', a+V((22, s*11, 56)), a+V((8, s*22, 72)), a+V((11, s*23, 96)), 11, BLOOD)
        b = 'Front'+side
        p = at(m, b)+V((2, s*47, 11))
        m.oval(b, p-ACROSS*s*13, (24, 17, 27), BLOOD, -.21, 17)
        relief(m, b, p, [(-24, 27), (3, 29), (32, 16), (24, -16), (-5, -32), (-18, -21)],
               13, SHALE, EMBER, s)
        q = p+ACROSS*s*13
        seam(m, b, [q+V((-16, 0, 20)), q, q+V((11, 0, -2)), q+V((2, 0, -23))], 2.3, SCAR)
    for i in range(5):
        b = 'Spine' if i < 3 else 'Body'
        p = V((-24+i*23, -9, 140-i*6))
        shard(m, b, p, p+V((36, 0, 64-i*8)), 19-i, SHALE, EMBER)
        seam(m, b, [p+V((0, -26, -12)), p+V((11, -23, 4)), p+V((23, -26, -9))], 2.4, FIRE)
    for j in range(4):
        b = 'Brush'+str(j)
        a, t, _ = m.bones[b]
        m.sweep(b, [a+NEAR*11, t+NEAR*11], [3.5, 2.2], EMBER if j%2 else FIRE, 9, 1)


def furnace(m):
    # Bellows expand inside a broken cage of cinders. The front ribs
    # follow the throat's compression, the rear set stays on the torso.
    carve(m, ('Body', 'Gullet'), (17, 0, 105), (1., 1.11, 1.19), 0x6b2121)
    m.oval('Body', (30, 0, 121), (70, 61, 70), 0xb8421e, n=27)
    for s, _ in SIDES:
        for i in range(5):
            b = 'Gullet' if i == 0 else 'Body'
            p = V((-15+i*20, s*21, 182-9*abs(i-2)))
            q = p+V((8, s*31, -26))
            lower = p+V((-3, s*42, -60))
            end = p+V((-34, s*26, -98+6*abs(i-2)))
            m.sweep(b, [p, q, lower, end], [10, 14, 10, .4], 0x3f202d, 15, 4)
            m.sweep(b, [p+V((4, 6*s, -1)), q+ACROSS*13*s, lower+ACROSS*9*s, end],
                    [1, 3.5, 2, .25], FIRE, 8, 4)
    for i in range(5):
        p = V((4+i*16, -5, 178-6*abs(2-i)))
        fin(m, 'Body', p, p+V((14+i*3, 0, 39-i*5)), p+V((42+i*4, 0, 78-i*10)),
            16, EMBER, SUN if i == 0 else FIRE)
    # A sickle tusk raised from the jaw, opening opposite the upper teeth.
    m.horn('Hinge', (-61, -48, 79), (-89, -61, 54), (-128, -57, 75), 12, BONE, 15)


def tyrant(m):
    # The Tyrant carries a piece of the fault as a cleaver, exposed core
    # toward its victim. The opposite shoulder spills into a scarlet train.
    carve(m, ('Chest', 'Head', 'Leg'), (0, 0, 131), (1.05, 1.08, 1.), 0x56202b)
    carve(m, ('Coat', 'Cape'), (10, 0, 145), (1.67, 1., .96), BLOOD)
    lacquer = (0x911c34, .58, .23, .07)
    brass = (0xcb7334, .56, .46, .03)
    p = at(m, 'HandNear') + V((0, -7, 79))
    face = _boss_plate(m, 'HandNear', p, [(-11,-48),(-24,-14),(-25,39),
                       (-5,58),(20,43),(12,-24),(6,-38)], 6, lacquer, BRONZE, GOLD, cleaver=True)
    _boss_inlay(m, 'HandNear', face, [(-6,-32,.09),(4,-10,.93),
                (-9,9,1.),(-3,42,.07)], 5.3, FIRE, EMBER, height=2.3)
    _boss_inlay(m, 'HandNear', face, [(-12.6,-14,.04),(-12,0,.61),(-9,9,.32)],
                2.52, SUNSET, EMBER)
    # The cool spine of the casting runs parallel with the back of the
    # blade, contrasting against the open fault on the cutting face.
    _boss_inlay(m, 'HandNear', face, [(7.,-8.,.07),(8.,23.,.97),(4.,37.,.08)],
                3.8, IRON, brass)
    p = at(m, 'BicepNear')+NEAR*39
    face = _boss_plate(m, 'BicepNear', p, [(-27,18),(1,32),(43,17),(34,-20),
                       (8,-38),(-26,-17)], 11, lacquer, brass, GOLD)
    for s in (-1, 1):
        _boss_inlay(m, 'BicepNear', face, [(2,s*21,.09),(17,s*14,.92),
                    (27,s*9,.76),(33,s*7,.1)], 3.27, brass, GOLD)
    _boss_seal(m, 'BicepNear', p+NEAR*11, 16, IRON, brass,
               (0xf04721,.36,.11,.77), SUN)
    for j in range(3):
        a = p+V((11, 0, 14-12*j))
        _boss_plume(m, 'BicepNear', a, a+V((37, 7, 26-10*j)),
                    a+V((64+14*j, 15, 76-28*j)), 13, IRON, GOLD)
        p0 = V((29., -26, 103.22-13*j))
        _boss_plume(m, 'CapeNear', p0, p0+V((55, 0, -45)),
                    p0+V((119.72-12*j, 0, -30.02-14*j)), 16, BLOOD, EMBER, thick=.59)


def mirror(m):
    # Three stepped panes turn with the large outer dial. Their reflections
    # are offset in depth, leaving the central lens open throughout the cast.
    carve(m, 'Dial', (0, 0, 97), (.84, 1., .84), 0x426383)
    p = at(m, 'Dial2')
    for i in range(3):
        a = i*tau/3
        d = FRONT*cos(a)+UP*sin(a)
        side = UP*cos(a)-FRONT*sin(a)
        for j in range(3):
            q = p+d*(87+j*14)+side*(j*12-15)+NEAR*(19+j*7)
            w = 44-9*j
            corners = [q-side*w-d*11, q+side*w-d*11, q+side*(w+7),
                       q+side*w*.72+d*13, q-side*w*.59+d*15, q-side*(w+5)]
            relief(m, 'Dial2', q, [((v-q).x, (v-q).z) for v in corners], 7,
                   (COBALT, TURQUOISE, PEARL)[j], SILVER)
            seam(m, 'Dial2', [q+NEAR*6-side*w*.48-d*7, q+NEAR*7+d*7], 1.6, PALE)
    for s, side in SIDES:
        p = V((-11, -49, 97+27*s))
        shard(m, 'Lid'+side, p, p+V((56, 0, 21*s)), 15, COBALT, PALE)


def hollow(m):
    # A furnace long burned out. Broken plates describe the rim of a
    # dark cavity while the old fire survives in the knuckles.
    from .elders import chimney, hollow_rim
    from .elder_craft import glow, plate
    carve(m, ('Head', 'Arm', 'Heart'), (0, 0, 139), (1.11, 1., 1.08))
    shoulder = at(m, 'ArmNear')
    p = shoulder+V((0, -38, 1))
    m.oval('ArmNear', p, (39, 9, 40), ABYSS, n=25)
    hollow_rim(m, 'ArmNear', shoulder)
    for j in (1, 2, 3, 6):
        a = tau*j/7
        d = FRONT*cos(a)+UP*sin(a)
        q = p+d*46
        chimney(m, 'ArmNear', q-d*13, q+d*(42 if j == 1 else 29), 15, a)
    for i in range(3):
        bone = f'Finger{i}Near'
        p = at(m, bone)+V((-14, -12, 6))
        plate(m, bone, p, [(-11, -5), (-8, 8), (0, 11), (9, 6), (7, -8), (-3, -10)],
              7, 0x512e3a, 0xa86452, -1, nick=.048)
        q = p+NEAR*6
        m.sweep(bone, [q+V((-4, 1, -4)), q, q+V((4, 1, 6))],
                [.36, 2.1, .21], glow(0xff6927, .77), 9, 3)
    m.oval('Basalt', (38, 0, 140), (48, 40, 43), 0x413345, -.26, 23)
    for j in range(3):
        a = V((17+j*15, 7, 134-j*10))
        chimney(m, 'Basalt', a, a+V((25+j*22, 0, 100-j*19)), 27-j*3, j*1.82)


def night(m):
    # The sovereign is framed by the world's throat. Curving dark ribs
    # fold toward the small lights orbiting the vortex.
    from .elder_craft import glow, inset, lock
    carve(m, 'Smoke', (-10, 0, 140), (.76, 1., .68))
    carve(m, 'Whirl', (10, 0, 96), (1.26, 1.16, 1.))
    for i in range(4):
        p = V((17+17*i, 21, 72))
        b = p+V((59, 16, 105-19*i))
        c = V((14+i*43, 0, 274-26*i))
        a = V((5+i*4, 0, 120))
        # Continue the ribs into the spine, including when the lower
        # mantle is swept away by the cast.
        lock(m, 'Vortex', [a, p, b, c], [14, 18, 15-i, .35], ABYSS, 0x63407f,
             n=16, steps=6)
        lock(m, 'Vortex', [a, p+NEAR*17, b+NEAR*(15-i), c],
             [.25, 4, 2.4, .11], 0x703e83, OPAL, n=9, steps=6, flame=True)
        inset(m, 'Vortex', b+NEAR*(15-i), -1, 8-i*.8, LAPIS, LILAC, sides=12)
    for j in range(3):
        q = V((12, -22, 173-j*33))
        r = q+V((47, -42, -15))
        tip = q+V((83, -29, 16))
        lock(m, 'Smoke'+str(j)+'Near', [q, r, tip],
             [(11, 15), (8, 12), .23], ABYSS, 0x945fab, n=13, steps=6)
        lock(m, 'Smoke'+str(j)+'Near', [q+NEAR*11, r+NEAR*8, tip],
             [.3, 2.6, .2], 0x814986, LILAC, n=8, steps=6, flame=True)
    for j in range(4):
        b = 'Whirl'+str(j)
        q = at(m, b)-FRONT*(63-8*j)
        m.oval(b, q, (6, 7, 7), glow(LILAC, .62), n=14)


# The last beast in the Black Mouth. Its old, short interior teeth are
# still visible when the jaw opens. The outer set follows the same hinge.
_MAW = (0xb73a66, 0x24162e, 0x641d42, 0x8f5052, 0xf1d5b8)


def hunger_face(m):
    edge, shade, shell, _, bone = _MAW
    origin = at(m, 'Head')
    scale = (origin.x-at(m, 'Impact').x)/68

    def p(x, y, z):
        return origin+V((x, y, z))*scale

    # Recess the inherited ivory rows inside the gums, retaining their roots.
    # The long temporal horns and the smaller chin tusks keep their contours.
    for part, gum in (('Head', 4), ('Hinge', -19)):
        for i in m.influences[part, 1.]:
            v = m.coords[i]
            if m.finish[i][2] > .3 or m.colors[4*i] < .33:
                continue
            tooth = -23*scale < v.z-origin.z < 10*scale
            if tooth:
                base = origin.z+gum*scale
                v.y *= .84
                v.z = base+.71*(v.z-base)
                wear = min(1., abs(v.z-base)/19)
            else:
                t = (v.z-origin.z)/scale-16 if part == 'Head' else (v.x-origin.x)/scale+19
                wear = max(0., min(1., t/47))
            m.colors[4*i:4*i+3] = pigment(0x753343)[0].lerp(
                V(m.colors[4*i:4*i+3]), wear**2)*(.39 if tooth else 1.)

    for s, _ in SIDES:
        # Outer fangs sit clear of the tongue through the strike.
        m.sweep('Head', [p(-66, s*19, 6), p(-51, s*33, 6), p(-31, s*42, 5), p(-17, s*39, 1)],
                [2, 4, 5, 1], shell, 13, 4)
        m.sweep('Hinge', [p(-66, s*17, -19), p(-60, s*26, -25), p(-40, s*37, -24),
                          p(-21, s*39, -20), p(-9, s*39, -13)], [1, 5, 5, 4, 1], shell, 13, 4)
        for x, y, length, width in ((-65, 19, 17, 4.1), (-56, 28, 37, 7),
                                     (-42, 36, 14, 4), (-29, 40, 27, 6)):
            ivory_tine(m, 'Head', p(x, y*s, 5), p(x-2, (y+5)*s, -length*.48),
                       p(x+5, (y+3)*s, -length), width, _MAW, 1. if s < 0 else .41)
        for x, y, top in ((-62, 21, -2), (-49, 32, -5), (-37, 37, -3), (-19, 39, 2)):
            ivory_tine(m, 'Hinge', p(x, y*s, -24), p(x-3, (y+3)*s, -16),
                       p(x-1, (y+2)*s, top), 4.8, _MAW, .82 if s < 0 else .31)
        scute(m, 'Hinge', p(-26, 35*s, -29), s,
              [(-40, 3), (-23, 10), (2, 10), (27, 23), (24, 5), (7, -10), (-25, -18)],
              11, shell, edge)
        scute(m, 'Head', p(-9, 42*s, 13), s,
              [(-24, 0), (-11, 18), (4, 20), (20, 36), (24, 5), (19, -11), (-6, -19)],
              10, shell, edge)
        # Eyelids follow the taper of the three existing luminous eyes.
        for j in range(3):
            size = (1.17-.2*j)*scale
            o = p(-46+j*14, (39+4*j)*s, 18+10*j)
            def eye(x, y, z):
                return o+V((x, y*s, z))*size
            m.sweep('Head', [eye(-13, 2, -3), eye(-6, 7, 3), eye(6, 7, 5), eye(14, 3, 10)],
                    [.35, 2.5*size, 3*size, .35], shade, 11, 4)
            m.sweep('Head', [eye(-14, 5, -4), eye(-4, 7, -5), eye(6, 6, -4), eye(11, 2, 1)],
                    [.3, 1.6*size, 2.6*size, .25], shell, 11, 4)
            m.oval('Head', eye(-4, 7.7, 0), V((1.5, 1.5, 4.7))*size, INK, -.07, 14)
            m.oval('Head', eye(-6, 7.7, -.1), V((1.2, 1.2, .85))*size, LILAC, n=10)
        m.sweep('Head', [p(-66, s*23, 8), p(-52, 46*s, 25), p(-21, s*53, 46), p(19, s*36, 62)],
                [.45, 4.2, 5.2, .3], shell, 13, 5)
        m.sweep('Head', [p(-64, 27*s, 12), p(-48, 49*s, 29), p(-20, 57*s, 47), p(13, 39*s, 60)],
                [.22, 1.4, 2.2, .2], edge, 9, 5)


def hunger_legs(m):
    edge, shade, shell = _MAW[:3]
    for s, side in SIDES:
        for j in range(2):
            leg = 'Talus'+str(j)+side
            shin = leg+'Shin'
            knee, ankle, _ = m.bones[shin]
            # The pointed knee guards move with the upper legs. Let them
            # ride over the separate spurs as the beast pushes off the road.
            scute(m, leg, knee+ACROSS*16*s, s,
                  [(-18, 1), (-11, 19), (4, 14), (19, 16), (15, -4), (-3, -20), (-8, -5)],
                  9, shell, edge)
            mid = knee.lerp(ankle, .48)+V((9, 17*s, 0))
            m.sweep(shin, [knee+ACROSS*7*s, mid, ankle+V((8, 9*s, 1)), ankle-FRONT*18],
                    [9, 6, 4, .3], shade, 15, 4)
            scute(m, shin, mid+ACROSS*s, s,
                  [(-12, 1), (-11, 10), (3, 20), (12, 7), (8, -10), (5, -24), (-2, -16)],
                  6, shell, edge)
            ivory_tine(m, leg+'Foot', ankle+V((-6, 7*s, -1)), ankle+V((-16, 11*s, -2)),
                       ankle+V((-24, 14*s, -10)), 5, _MAW, .78)


def hunger_throat(m, p):
    # A deep, pleated funnel cut into the flank. The upper lip follows
    # the gullet through a bite. Blend into the torso at both corners.
    edge, shade, shell = _MAW[:3]
    # Blend by physical distance from the tilted jawline. An angle-only
    # blend would pinch the smaller rings shut as the neck bends forward.
    def bind(height):
        w = max(0., min(1., .5+height/80))
        return {'Body': 1.-w, 'Gullet': w}

    n = 48
    rear = m.vertex(p+ACROSS*50, shade, bind(0))
    rings = ((.79, -35, shade, .4), (1.04, -21, shade, .65), (1.12, -7, shell, .82),
             (1.04, 3, edge, 1.), (.97, 11, shell, .95), (.87, 15, shell, .61),
             (.79, 13, shade, .62), (.71, 11, shell, .57), (.63, 9, shade, .54),
             (.51, 11, shell, .38), (.44, 9, shade, .53), (.29, 8, ABYSS, .4))
    for k, (r, depth, dye, light) in enumerate(rings):
        start = len(m.coords)
        for j in range(n):
            a = tau*j/n
            x, z = cos(a), sin(a)
            fold = cos(8*a-r*6)
            v = p+V((52*x*r, -depth-fold*1.5, (44*z+13*x)*r))
            m.vertex(v, dye, bind(44*z*r), light*(.94+.21*z+.24*fold))
        if k:
            m.band(start-n, n)
        else:
            for j in range(n):
                m.faces.append((rear, start+(j+1)%n, start+j))
    void = m.vertex(p+NEAR*6, ABYSS, bind(0), .11)
    for j in range(n):
        m.faces.append((void, start+j, start+(j+1)%n))

    for s, _ in SIDES:
        for j, (angle, length, size) in enumerate(((.35, 16, 5), (.89, 28, 7.7), (1.38, 12, 5),
                                                  (1.79, 19, 6.7), (2.39, 25, 8), (2.76, 12, 4.7))):
            x, z = cos(angle+.07*s), sin(angle+.07*s)*s
            root = p+V((49*x, -11, 41*z+12*x))
            tilt = V((-x, 0, -z))
            run = V((z, 0, -x))
            mid = root+NEAR*9+tilt*(.39*length)+run*6
            tip = root+NEAR*5+tilt*length+run*3
            # Each fang moves with its socket along the inner ridge.
            ivory_tine(m, bind(41*z), root, mid, tip, size, _MAW, .85 if j%2 else .72)


def hunger(m):
    carve(m, 'Body', (4, 0, 98), (1.14, 1.08, 1.18), ABYSS)
    hunger_face(m)
    hunger_legs(m)
    p = V((35, -61, 111))
    hunger_throat(m, p)
    # Three recurved lures. The old light tips anchor the silhouette,
    # with a pointed inner filament and a chitin hood curling toward the face.
    edge, shade, shell = _MAW[:3]
    for j in range(3):
        a = p+V((7+j*19, 44, 26))
        b = a+V((26, 6, 44-j*8))
        c = a+V((58, 16, 62-j*24))
        tip = a+V((83, 4, 102-j*34))
        elbow = tip+V((-7, 5, -15+j*3))
        m.sweep('Body', [a, b, c, elbow, tip], [15, 11, 7, 5, 2], shell, 16, 5)
        m.sweep('Body', [a+NEAR*11, b+NEAR*9, c+NEAR*6, elbow+NEAR*4, tip],
                [.25, 3.3, 1.9, 1.6, .3], edge, 10, 5)
        bow = tip+V((-17+j*2, 5, -4))
        barb = tip+V((-24+j*3, 2, -18+j*4))
        m.sweep('Body', [elbow, tip+V((-4, 6, -2)), bow, barb], [5, 5, 3, .25], shade, 12, 5)
        m.oval('Body', tip, (5+j*.5, 4.5, 7-j*1.4), LILAC, n=14)
        m.sweep('Body', [tip, tip+V((-8, -3, -1)), bow+NEAR*5, barb],
                [4.8, 4.3-j*.7, 2.5-j*.5, .2], (0xd473e9, .62, 0., .82), 12, 5)


# Sunken Kingdom. Ivory tablets and old bronze below the waterline.

def procession(m):
    # A section of the processional arcade travels with the bearer. The
    # largest lintel has collapsed on the far side, exposing the bells.
    from .elder_craft import collar, inset, lock, plate
    carve(m, ('Heart', 'Head', 'Crook'), (-12, 0, 122), (1.04, 1.06, 1.))
    stone = (0xb79471, .89, .06, .02)
    ash = (0x5c4150, .78, .07, .03)
    p = V((68, -11, 191))
    plate(m, 'Heart', p-UP*46, [(-58, 17), (58, 17), (44, -9), (-36, -17)],
          31, IRON, BRONZE, -1, nick=.046)
    for j in range(3):
        a = p+V((j*44-42, 0, -31))
        b = a+UP*(74-13*j)
        # The courses narrow under a rolled bronze impost.
        m.sweep('Heart', [a-UP*3, a+UP*6, a+UP*11, b-UP*13, b-UP*8, b],
                [18, 19, 13, 11, 15, 16], stone, 20, 3)
        for k in (-1, 0, 1):
            offset = V((k*7, -11.8+2*k*k, 0))
            lock(m, 'Heart', [a+UP*5+offset, a.lerp(b, .47)+offset, b-UP*11+offset],
                 [1.7, 2.9, .52], ash, stone, n=8, steps=3)
        collar(m, 'Heart', a+UP*4, a+UP*10, 19.3, BRONZE, ash, flare=-.13)
        collar(m, 'Heart', b-UP*20, b-UP*15, 13.4, BRONZE, ash)
        collar(m, 'Heart', b-UP*9, b+UP*3, 18, stone, ash)
        plate(m, 'Heart', b+UP*10, [(-26, -10), (-19, 12), (23, 7), (25, -12)],
              21, stone, BRONZE, -1, nick=.052)
        inset(m, 'Heart', b+UP*11+NEAR*17, -1, 7.2, BRONZE, AMBER, sides=14)
        if j == 2:
            continue
        q = b+V((22, -13, -9))
        seam(m, 'Heart', [q+UP*9, q-UP*11], 1.9, GOLD)
        m.sweep('Heart', [q-UP*7, q-UP*11, q-UP*19, q-UP*23],
                [3, 7, 8, 12], BRONZE, 18, 4)
        collar(m, 'Heart', q-UP*25, q-UP*21, 12.2, GOLD, ash, flare=-.17)
        m.oval('Heart', q-UP*27, (4, 5, 6), SUN, n=12)
    for j in range(3):
        p = V((49+26*j, -36, 135))
        bend = p+V((16, 2, -41))
        tip = p+V((48, 17, -45-15*j))
        lock(m, 'Heart', [p, p.lerp(bend, .49), bend, tip], [9, 13, 10, .28],
             0x471938, 0xb64238, n=14)
        lock(m, 'Heart', [p+NEAR*8, p.lerp(bend, .49)+NEAR*14, bend+NEAR*11, tip],
             [1.4, 2.1, 2.23, .18], BRONZE, GOLD, n=8)
    p = at(m, 'ArmNear')+NEAR*39
    for j in (-1, 1):
        a = p+UP*(15*j)
        lock(m, 'ArmNear', [a+FRONT*28, a+NEAR*5+UP*(4*j), a-FRONT*28],
             [.22, 2.6, .4], BRONZE, GOLD, n=11)
    inset(m, 'ArmNear', p+NEAR*7, -1, 17, BRONZE, AMBER)


def archive(m):
    # A heavy stone diptych. The same rune occurs on every remaining
    # line, and the two leaves meet at an old cracked wax seal.
    carve(m, ('Cape', 'Robe', 'Coat'), (0, 0, 108), (1., 1.11, .86), 0x314965)
    carve(m, 'Head', (-17, 0, 179), (.94, 1., 1.1), 0x59283d)
    p = V((94, -16, 188))
    for s in (-1, 1):
        a = p+V((26*s, 4, 9*s))
        relief(m, 'Chest', a, [(-27, -52+11*s), (-27, 49-8*s), (-14, 57),
               (27, 47+10*s), (28, -55-9*s), (13, -53)], 12, 0xead5ac, BRONZE)
        for j in range(4):
            q = a+V((-7, -13, 29-18*j))
            seam(m, 'Chest', [q+V((-11, 4, -7)), q, q+V((9, -1, -9)), q+V((16, 0, 2))],
                 2.2, 0x573243)
        q = a-UP*45
        fin(m, 'Chest', q, q+V((5, 2, -34)), q+V((39, 4, -63+18*s)), 11, BLOOD, BRONZE)
    m.sweep('Chest', [p-UP*54, p+UP*49], [6, 6], BRONZE, 12, 1)
    stud(m, 'Chest', p+NEAR*14-UP*26, 17, BLOOD, EMBER)
    p = at(m, 'Gem')
    for s in (-1, 1):
        a = p+FRONT*s*17
        crystal(m, 'Gem', a-UP*19, a+V((-18*s, 0, 27)), 8, BONE, GOLD)


def throne(m):
    # Negative space inside the broken throne is the point. Only the
    # discarded circlet hangs above its seat. The guard's second face
    # retains independent motion below the left armrest.
    carve(m, ('Cape', 'Robe'), (6, 0, 84), (1.27, .89, .78), 0x541e42)
    carve(m, 'Other', (34, 0, 169), (.89, 1., .64), IRON, (3, 0, -15))
    p = V((96, 6, 146))
    relief(m, 'Chest', p, [(-48, 12), (40, 11), (49, -7), (-47, -7)], 20, 0x831e40, GOLD)
    for s in (-1, 1):
        a = p+FRONT*42*s
        m.sweep('Chest', [a-UP*27, a, a+UP*79, a+UP*106],
                [3, 13, 8, .3], IRON, 10, 3)
        crystal(m, 'Chest', a+UP*62, a+UP*(124-5*s), 11, BRONZE, GOLD)
        b = a+UP*31
        m.sweep('Chest', [b, b+FRONT*s*12-UP*5, a+FRONT*s*14], [7, 6, 7], BRONZE, 10)
        m.oval('Chest', b, (10, 10, 11), GOLD, n=14)
        q = a+UP*66
        m.sweep('Chest', [q, q-FRONT*s*8+UP*28, p+UP*104], [7, 5, 2], BRONZE, 10, 4)
        fin(m, 'Chest', a, a+V((8, 2, -36)), a+V((25, 7, -63-11*s)), 15, BLOOD, GOLD)
    q = p+UP*53
    arc(m, 'Chest', q, FRONT*18, ACROSS*16, 0., tau, 4, 4, GOLD)
    for i in range(-1, 2):
        a = q+V((13*i, -17+8*abs(i), 0))
        crystal(m, 'Chest', a, a+V((6*i, 0, 27-8*abs(i))), 5, GOLD, LILAC)
    a = at(m, 'BicepNear') + NEAR*35
    relief(m, 'BicepNear', a, [(-21, 23), (12, 31), (33, 4), (10, -35), (-22, -16)],
           9, ABYSS, GOLD)
    stud(m, 'BicepNear', a+NEAR*9, 12, GOLD, LILAC)


def mother(m):
    # A nacreous shell gathered into a spiral, with a clutch of dark
    # embryos under its lip. Each distal fin follows one curling arm.
    carve(m, 'Hood', (3, 0, 114), (.76, .88, .84), TURQUOISE)
    carve(m, ('Body', 'Head', 'Arm'), (0, 0, 0), (1., 1., 1.), 0x1a405b)
    p = V((33, -33, 176))
    m.oval('Hood', p, (83, 48, 74), 0x754257, .41, 30)
    pts = []
    for j in range(30):
        a = .29*j+.31
        r = 8+j*2.73
        q = p+V((r*cos(a), -53+27*(j/29)**3, r*sin(a)))
        pts.append(q)
        if j > 12 and j < 26 and j % 2 == 0:
            fin(m, 'Hood', q, q+V((23*cos(a)+8, 12, 15*sin(a))),
                q+V((46*cos(a)+26, 26, 31*sin(a))), 11, TURQUOISE, PALE)
    for i in range(10, 29, 2):
        t = pts[i]
        a = p.lerp(t, .37)
        a.y = p.y-46
        b = a.lerp(t, .54)+V((7*sin(.29*i), -7, -7*cos(.29*i)))
        m.sweep('Hood', [a, b, t], [1.3, 2.2, 3.1], 0xc59b86, 9, 3)
    widths = [3+i*.32 for i in range(27)]+[9, 6, .7]
    m.sweep('Hood', pts, widths, BONE, 13, 2)
    for j in range(3):
        a = p+V((-1+j*29, -39, -58+9*j))
        m.oval('Hood', a, (18, 16, 24), PALE, .24, 18)
        m.oval('Hood', a+NEAR*11, (11, 8, 13), LAPIS, .2, 16)
        m.oval('Hood', a+NEAR*18, (4, 3, 5), AZURE, n=12)
    for j in range(1, 5):
        b = f'Arm3_{j}Near'
        a, t, _ = m.bones[b]
        q = a.lerp(t, .45)
        d = (t-a).cross(NEAR).normalized()
        fin(m, b, q, t+d*17, t+d*29, 12, 0x86446a, PEARL)

# The last fracture. Sound, its shadow and the wound at the source.

def choir(m):
    # A fan of pipes rises from a fractured wind chest. The masks orbit
    # the pipes on their original rings and sing through new bronze lips.
    carve(m, 'Dial', (0, 0, 97), (.94, .83, .94), BRONZE)
    carve(m, 'Lens', (0, 0, 97), (1.13, 1.07, 1.05), LAPIS)
    for i in range(6):
        b = f'Satellite{i}'
        p = at(m, b)
        arc(m, b, p+NEAR*13-UP*6, FRONT*8, UP*11, 0., tau, 2, 2, BRONZE, 12)
        for s in (-1, 1):
            m.horn(b, p+FRONT*s*11, p+V((-19*s, -8, 12)), p+V((-22*s, -6, 25)), 7, GOLD)
    p = V((59, 24, 107))
    for j, h in enumerate((143, 176, 164, 131, 106)):
        a = p+V((13*j-31, 6, -38))
        b = a+V((13*j-14, 0, h))
        m.sweep('Lens', [a, a.lerp(b,.62), b-UP*20, b], [11, 12, 12, 15], 0x694060, 14, 2)
        m.sweep('Lens', [b-UP*10, b, b+UP*6], [12, 16, 16], BRONZE, 14)
        m.oval('Lens', b+UP*6, (11, 11, 3), ABYSS, n=14)
        seam(m, 'Lens', [a, a.lerp(b,.42)+NEAR*11, b+NEAR*12-UP*17], 2.2, SILVER)
    relief(m, 'Lens', p-UP*41, [(-37, 25), (44, 19), (51, -11),
           (-6, -40), (-34, -16)], 22, 0x513057, GOLD)
    for ss in (-1, 1):
        p = V((3, -52, 97+29*ss))
        fin(m, 'LidFar' if ss > 0 else 'LidNear', p, p+V((37, 0, 16*ss)),
            p+V((65, 0, 3*ss)), 12, BRONZE, PALE)


def voice(m):
    # A horn turned inside out. The aperture follows the two opening
    # lids, while the broken rear of the bell unspools into the void.
    carve(m, 'Dial', (0, 0, 97), (.78, 1., .78), ABYSS)
    carve(m, 'Lens', (0, 0, 97), (1.44, 1.1, 1.14), 0x512449)
    for i in range(8):
        b = f'Satellite{i}'
        p = at(m, b)
        carve(m, b, p, (.67, .8, 1.07), LAPIS)
        m.sweep(b, [p-UP*7, p+V((4, 0, -24)), p+V((25, 5, -37))], [8, 6, .4], LAPIS, 10)
    for s, side in SIDES:
        b = 'Lid'+side
        p = V((21, -45, 97+31*s))
        a = p+V((-57, -4, 9*s))
        t = p+V((-85, 0, 55*s))
        m.sweep(b, [p, a, t], [21, 16, 4], 0x954575, 18, 6)
        m.sweep(b, [p+NEAR*18, a+NEAR*16, t], [4, 5, 1], LILAC, 9, 6)
        for j in range(4):
            q = p+V((-18*j, -17, s*11))
            m.horn(b, q, q+V((-8, -7, 25*s)), q+V((-24, -4, 34*s)), 9, PEARL)
    for j in range(5):
        a = V((18, -13, 124-14*j))
        b = a+V((56, 9, 62-j*31))
        c = b+V((54, -5, -16+j*9))
        t = c+V((33-j*4, 5, 35-22*j))
        m.sweep('Lens', [a, b, c, t], [17, 15, 8, .5], LAPIS if j%2 else 0x5c327b, 13, 6)
        m.sweep('Lens', [a, b+NEAR*13, c+NEAR*7, t], [4, 3, 1.5, .1], LILAC, 8, 6)


def root(m):
    # The scar has split the tree down to its roots. Heavy lateral
    # branches support a torn-open bole, with the same crack in each fist.
    from .elder_craft import lock
    from .gouache import fluted
    carve(m, ('Crown','Branch'), (7, 0, 178), (.72, 1., .69), 0x713934)
    carve(m, ('Heart','Arm'), (0, 0, 137), (1.15, 1.17, 1.08))
    a = V((14, -8, 107))
    for j in range(4):
        b = a+V((25+14*j, -9*j, 37))
        c = a+V((23+25*j, -12*j, 97-6*j))
        d = a+V((-15+50*j, -4*j, 159-6*j))
        lock(m, 'Bough', [a, b, c, d], [24, 21-j, 17-j, .35],
             0x35172e, 0xb14c48, n=17, steps=6, bark=True)
        p = c+V((13, -15, 14))
        fluted(m, 'Bough', [c, p, p+V((36, -6, 51-j*13))], [13, 9, .23],
               0x4d1c31, 0xf48843, n=15, steps=4)
        lock(m, 'Bough', [c, c+V((-8, -12, 21)), d], [8, 5, .2],
             0x33162f, 0xc8594a, n=10, bark=True)
        m.sweep('Bough', [b+NEAR*(20-j), c+NEAR*(17-j), d], [.6, 2.6, .1], SCAR, 9)
    for j in range(3):
        a = V((19, j*16, 119))
        b = a+V((39+18*j, -11, -24+8*j))
        c = b+V((6+7*j, -26, -62+2*j))
        d = c+V((42+j*4, -11, -17+8*j))
        lock(m, 'Body', [a, b, c, d], [17, 15, 9, .3],
             0x392032, 0xa65c49, n=16, steps=6, bark=True)
        fluted(m, 'Body', [c, c+V((17, 4, 19)), c+V((49, 7, 33))],
               [10, 6.2, .23], 0x47192a, 0xec8044, n=13)
        lock(m, 'Body', [b+NEAR*12, c+NEAR*8, d], [.5, 3, .21],
             0x923631, 0xfda350, n=9, flame=True)
    for b in ('ArmNear', 'CrookNear'):
        a = at(m, b)+NEAR*(31 if b == 'ArmNear' else 27)
        m.sweep(b, [a+V((13, 6, 26)), a, a+V((-13, -3, 7)), a+V((-32, -3, -24))],
                [.4, 2.4, 2, .4], FIRE, 8, 1)


def echoes(m):
    # The same face recedes into the abyss in three displaced instants.
    # Each is carried by a different beat of the trailing vapour.
    from .elder_craft import collar, glow, inset, lock, plate
    from .gouache import fluted
    carve(m, 'Smoke', (2, 0, 136), (1.18, .8, .76), 0x533664)
    carve(m, 'Head', (-25, 0, 160), (1., 1., .76))
    for j in range(3):
        b = f'Smoke{j}Near'
        p = V((31+46*j, -49+j*7, 207-j*12))
        dark = (0x512965, 0x3d2351, 0x281b3d)[j]
        lock(m, b, [at(m, b), p+V((-15, 0, -43)), p], [7, 11, 14],
             ABYSS, dark, n=13)
        m.oval(b, p, (24, 21, 31), dark, -.27, 19)
        q = p+V((-15, -13, 2))
        m.oval(b, q, (14, 9, 21), ABYSS, -.23, 17)
        eye = q+NEAR*8+UP*5
        m.oval(b, eye, (9.1, 4., 4.8), ABYSS, .28, 13)
        m.oval(b, eye+NEAR*3, (7.8, 3., 3.), glow(AMBER, .74), .28, 11)
        m.oval(b, eye+NEAR*5.6+FRONT*2, (1., .69, 2.8), glow(IVORY, 1.05), n=8)
        plate(m, b, p+NEAR*16+UP*15,
              [(-30, -6), (-14, 11), (3, 16), (23, 7), (12, 2), (-17, -5)],
              10, 0x613b6e, BRONZE, -1)
        plate(m, b, p+NEAR*14-UP*10, [(-24, 6), (-5, 15), (14, 9), (12, -11),
              (-3, -24), (-13, -10)], 9, dark, 0xae6b8d, -1)
        start = q+V((-6, 0, 13))
        heel = p+V((6, -16, 31))
        fluted(m, b, [start, heel, p+V((32, -3, 54-j*7))],
               [8, 9, .23], 0x684057, GOLD, n=13)
        collar(m, b, start, start.lerp(heel, .26), 9.8, BRONZE, IRON, n=11)
        q = p+V((16, 0, -9))
        lock(m, b, [q, q+V((18, 4, -35)), q+V((1, -7, -86))],
             [13, 11, .26], LAPIS, LILAC, n=14, steps=6)
    for i in range(3):
        b = 'Whirl'+str(i)
        p = at(m, b)
        r = 68-8*i
        points = [p+(FRONT*cos(t*.26-.6)+ACROSS*sin(t*.26-.6))*r for t in range(19)]
        lock(m, b, points, [.23+2.3*sin(i*pi/18) for i in range(19)],
             BRONZE, GOLD, n=8, steps=1)
    inset(m, 'GustNear', at(m, 'GustNear')+NEAR*34+UP*4, -1, 12, BRONZE, LILAC)


def silence(m):
    # The clapper is locked inside a mute bell. A riveted hood encases
    # the face and covers the warden's mouth clear down to the chest.
    from .elder_craft import collar, glow, inset, lock, plate
    carve(m, 'Smoke', (0, 0, 119), (.58, .74, .62), SHALE)
    carve(m, 'Head', (-25, 0, 161), (1., .94, .63), IRON)
    carve(m, 'Whirl', (0, 0, 92), (1.26, 1.09, .91))
    p = V((87, 0, 191))
    arc(m, 'Vortex', p+UP*48, FRONT*19, UP*19, 0., tau, 5.2, 5.2, STEEL, 20)
    # The yoke grows from the spine and crosses the eye of the bell.
    # It follows the torso as the smoke fans away during a strike.
    hinge = p+UP*54
    lock(m, 'Vortex', [(5, 8, 128), (15, 17, 189), (44, 19, 229), hinge],
         [11., 9., 7., 4.], IRON, STEEL, n=12)
    collar(m, 'Vortex', hinge+ACROSS*11, hinge+NEAR*11, 6.4, STEEL, IRON, n=12)
    # Sink the hinge in a collar and return the ribs below the lip.
    m.sweep('Vortex', [p+UP*45, p+UP*37, p+UP*24, p-UP*23, p-UP*44],
            [13, 31, 37, 40, 57], IRON, 28, 5)
    collar(m, 'Vortex', p+UP*35, p+UP*46, 26., STEEL, SHALE, flare=-.54, n=24)
    collar(m, 'Vortex', p+UP*22, p+UP*29, 38., STEEL, IRON, flare=-.04, n=28)
    collar(m, 'Vortex', p-UP*50, p-UP*37, 56., STEEL, IRON, flare=-.18, n=32)
    m.oval('Vortex', p-UP*48, (27, 25, 23), IRON, n=20)
    for j in range(-2, 3):
        q = p+V((j*17, -39+5*j*j, 0))
        link = q+V((6*j, -18+2*j*j, -44))
        lock(m, 'Vortex', [q+V((-6*j, 5, 27)), q, link],
             [2.8, 3.8, 3.4], IRON, SILVER, n=11)
        lock(m, 'Vortex', [link, p+V((j*16, -29, -79)), p-UP*91],
             [4, 3, 2], IRON, STEEL, n=11)
        inset(m, 'Vortex', link+NEAR*2, -1, 4., STEEL, ICE, sides=10)
    inset(m, 'Vortex', p+NEAR*42, -1, 19, STEEL, ICE, sides=20)
    p = V((-34, -28, 176))
    plate(m, 'Head', p, [(-34, 18), (12, 39), (36, 22), (24, -32),
          (-14, -45), (-32, -3)], 13, IRON, STEEL, -1, nick=.027)
    q = p+NEAR*11+UP*9
    plate(m, 'Head', q, [(-30, -4), (-5, 5), (26, 6), (16, -3), (-9, -5)],
          6.2, ABYSS, SHALE, -1)
    m.sweep('Head', [q+V((-27, -2, -3)), q+NEAR*6, q+V((19, -4, 2))],
            [.3, 2.1, .34], glow(ICE, .84), 9, 4)
    for j in range(4):
        a = p+V((-18+9*j, -10, -1))
        lock(m, 'Head', [a, a+V((1, -2, -14)), a+V((4, 3, -29+2*j))],
             [1.6, 2.7, 1.1], SHALE, STEEL, n=11, steps=4)
    for x, y in ((-16, 20), (16, 23), (19, -17), (-10, -31)):
        inset(m, 'Head', p+V((x, -8, y)), -1, 3.7, STEEL, IRON, sides=10)


def wound(m):
    # An upright fault breaks two slabs apart. The central tear opens
    # with the eyelids, its orbit of small splinters crossing behind it.
    p = V((29, -49, 97))
    carve(m, 'Dial', (0, 0, 97), (.77, .8, .77), BLOOD)
    carve(m, 'Lid', (0, 0, 97), (.93, 1., 1.05), SHALE)
    for j in range(6):
        b = f'Satellite{j}'
        carve(m, b, at(m, b), (.82, .93, .74), 0x6c2237)
    for s, side in SIDES:
        b = 'Lid'+side
        q = p+UP*44*s
        relief(m, b, q, [(-37, -29*s), (-40, 27*s), (-15, 87*s), (18, 44*s),
               (54, 27*s), (39, -8*s), (17, -51*s)], 17, SHALE, BLOOD)
        a = p+V((-33, -16, 32*s))
        c = p+V((-6, -16, 14*s))
        d = p+V((13, -16, 22*s))
        e = p+V((42, -16, 7*s))
        m.sweep(b, [a, c, d, e], [.5, 4.5, 3, .4], SCAR, 11, 1)
        m.sweep(b, [c, c+V((2, -1, 22*s)), d+UP*23*s, q+V((-8, -8, 69*s))],
                [3, 2.3, 2.6, .2], FIRE, 8, 1)
        for j in range(3):
            t = q+V((27+9*j, 8, 22-18*j))
            shard(m, b, t-FRONT*3, t+V((64, 0, (57-13*j)*s)), 23-j*2, BLOOD, EMBER)
    for j in range(4):
        angle = j*pi/2
        a = at(m, 'Dial2')+FRONT*87*cos(angle)+UP*87*sin(angle)
        d = FRONT*cos(angle)+UP*sin(angle)
        m.horn('Dial2', a, a+d*22, a+d*37+(FRONT*sin(angle)-UP*cos(angle))*49, 17, IRON, 13)

# Living thread and the six sources of the Loom.

def threadbare(m):
    # Only ribs and seams hold the great moth-eaten shroud open. The
    # neck can uncoil beneath it, leaving sky visible through the tears.
    carve(m, ('Braid', 'Loop'), (37, 0, 91), (.76, .84, .77), 0x22405a)
    carve(m, 'Strip', (-76, 0, 130), (.74, .9, .66), TURQUOISE)
    carve(m, 'Fray', (55, 0, 92), (.84, .84, .88), 0x1b3048)
    for j in range(3):
        b = f'Cord{j}'
        a = at(m, b)
        q = a+V((25, -15, 48-j*10))
        t = q+V((60-14*j, -7, 38-j*7))
        m.sweep(b, [a, q, t], [12, 9, 1], BONE, 15, 4)
        m.sweep(b, [q, q+V((23, 0, -14)), t], [4, 3, .6], TURQUOISE, 9, 5)
    p = V((52, -16, 98))
    q = p+V((79, -4, 70))
    t = p+V((54, -1, 144))
    m.sweep('Body', [p, q, t], [11, 8, .7], BONE, 13, 5)
    anchors = [p+V((14, -1, 39)), p+V((15, -2, 78)), p+V((8, -3, 106))]
    for i, a in enumerate(anchors):
        r = q.lerp(t, i*.29)
        m.sweep('Body', [a, a.lerp(r, .42)-UP*8, r], [6, 8, 3], Textile('WashedLinen',0x25647a), 12)
        for k in (1, 2, 3):
            b = a.lerp(r, k*.21)
            m.horn('Body', b, b+V((3, 0, -15)), b+V((13, 0, -24-6*(k%2))), 5, PALE, 9)
    seam(m, 'Body', [p, *anchors, t], 3, BONE)
    a = at(m, 'Head')+V((5, -29, 15))
    fin(m, 'Head', a, a+V((-4, -6, 30)), a+V((12, -12, 60)), 10, Coat('Crystal', 0x255074), PALE)


def spindle(m):
    # The hollow was cut by a great rotating spindle. Its bevels turn
    # on the driven axle, between the independent walking legs.
    carve(m, 'Tower', (0, 0, 178), (1., 1., .66), 0x7f4237)
    carve(m, ('Tail', 'Tassel'), (12, 0, 111), (.88, 1., .86), 0x663246)
    p = at(m, 'Spool')+NEAR*62
    m.sweep('Spool', [p+ACROSS*39, p, p+NEAR*6], [24, 26, 21], IRON, 21, 2, UP)
    arc(m, 'Spool', p, FRONT*62, UP*62, 0., tau, 9, 9, FITTING, 32)
    for i in range(9):
        angle = tau*i/9
        d = FRONT*cos(angle)+UP*sin(angle)
        t = FRONT*sin(angle)-UP*cos(angle)
        a = p+d*61
        m.sweep('Spool', [p+d*19, p+d*42+t*9, a], [8, 6, 9], Coat('Iron', 0x573245), 11, 3)
        shard(m, 'Spool', a-d*9, a+d*18+t*19, 9, IRON, GOLD)
    stud(m, 'Spool', p+NEAR*9, 18, GOLD, FIRE)
    for i in range(3):
        b = 'Tower'+str(i)
        q = at(m, b)
        # A forked bearing mounts the three reels above the wheel. Let
        # each rotating shaft slide inside its own stationary socket.
        heel = at(m, 'Body')+UP*31
        socket = V((q.x, 0, q.z-33))
        m.sweep('Body', [heel, socket-UP*13, socket+UP*6], [15, 11, 9], IRON, 14, 3)
        m.sweep('Body', [socket-UP*6, socket, socket+UP*4], [11, 14, 13], FITTING, 15, 2)
        m.sweep('Body', [socket, q-UP*15, q], [8, 7, 6], GOLD, 14, 3)
        for j in range(3):
            d = FRONT*cos(j*tau/3)+ACROSS*sin(j*tau/3)
            a = q+d*17
            m.horn(b, a-UP*16, a+d*8+UP*15, q+UP*(41+20*(i%2)), 7, FITTING, 11)


def wildheart(m):
    # Needle antlers above a mane of living thread. Each plume bends
    # with its own filament as the beast's weight passes to the forefeet.
    carve(m, ('Spine', 'Neck'), (-41, 0, 107), (1.02, 1.15, 1.33), 0x163a51)
    carve(m, ('Hind', 'Front'), (0, 0, 0), (1., 1., 1.), 0x234251)
    for s, side in SIDES:
        a = V((-88, s*28, 147))
        b = a+V((34, s*9, 62))
        c = b+V((63, s*22, 25))
        m.sweep('Head', [a, b, c, c+V((24, s*4, 24))], [14, 12, 6, .3], BRONZE, 14, 5)
        for i in range(3):
            q = a.lerp(b, .47+i*.24) if i < 2 else b.lerp(c, .43)
            m.horn('Head', q, q+V((-11, 9*s, 26)), q+V((-9-i*9, 11*s, 54)), 9, GOLD, 12)
        for j in range(6):
            key = f'Filament{j}'+side
            q = at(m, key)
            t = q+V((71+9*j, s*14, 81-j*9))
            fin(m, key, q, q+V((26+6*j, 11*s, 65-j*5)), t, 19-j,
                0x257c76 if j%2 else 0x265067, DYES[4][3], s)
    p = V((-40, -84, 111))
    for i in range(3):
        a = p+V((14*i-16, 3, 14))
        m.horn('Spine', a, a+V((11, -7, -27)), a+V((29, -4, -36)), 12, BRONZE)
    relief(m, 'Spine', p, [(-21, 18), (0, 35), (30, 13), (21, -19), (1, -32), (-22, -22)],
           9, LAPIS, GOLD)
    stud(m, 'Spine', p+NEAR*9, 14, GOLD, DYES[3][3])


def boundary(m):
    # A shard of the last woven surface has become the guardian's
    # mantle. The lower courses still show the unfinished edge.
    carve(m, ('Chest', 'Leg', 'Bicep'), (0, 0, 112), (1.08, 1.09, 1.), COBALT)
    carve(m, 'Cape', (12, 0, 125), (1.43, .92, 1.12), TURQUOISE)
    a = V((46, -6, 149))
    relief(m, 'Chest', a, [(-27, 41), (18, 111), (63, 71), (50, 39),
           (78, 34), (61, -19), (24, -48), (-19, -36)], 19, 0x1b4459, GOLD)
    for j in range(4):
        q = a+V((-3+16*j, -14, 28-6*j))
        m.sweep('Chest', [q+V((0, 5, 40-j*3)), q+NEAR*5, q+V((0, 7, -39))],
                [1.2, 2.5, .9], PALE, 8, 1)
        q = a+V((-4, -16, 42-j*13))
        m.sweep('Chest', [q, q+V((27, -5, -11)), q+V((54, 4, -19))], [1.1, 2.1, 1.2], GOLD, 8, 1)
    p = at(m, 'BicepNear')+NEAR*34
    relief(m, 'BicepNear', p, [(-26, 15), (-7, 39), (31, 21), (35, -1),
           (3, -35), (-21, -17)], 11, 0x183454, GOLD)
    stud(m, 'BicepNear', p+NEAR*10, 15, BRONZE, PALE)
    p = at(m, 'Pike')+UP*81+NEAR*6
    relief(m, 'HandNear', p, [(-17, 6), (0, 58), (20, 31), (13, -5), (0, -31)], 7, COBALT, GOLD)
    seam(m, 'HandNear', [p-UP*19+NEAR*7, p+NEAR*9, p+UP*44+NEAR*4], 2, AZURE)


def endless(m):
    # The course folds back through its starting point. An open pair
    # of fins holds the returning thread above the moving carriage.
    carve(m, 'Spool', (0, 0, 103), (.83, .83, .83), COBALT)
    carve(m, ('Tail', 'Tassel'), (12, 0, 112), (.86, 1., .82), 0x275079)
    carve(m, 'Sail', (28, 0, 91), (.92, 1., .82), 0x2a6b82)
    p = V((38, -18, 193))
    path = []
    for i in range(61):
        a = tau*i/60
        path.append(p+V((88*cos(a), 26*sin(a), 46*sin(2*a)+18*cos(a))))
    m.sweep('Body', path, [10]*len(path), COBALT, 13, 1)
    seam(m, 'Body', [q+NEAR*9 for q in path], 3, PALE)
    for s, side in SIDES:
        b = 'Sail1'+side
        a = at(m, b)
        q = a+V((31, s*21, 49))
        t = q+V((63, s*9, 45))
        fin(m, b, a, q, t, 22, Coat('Crystal', 0x234676), PALE, s)
        b = 'Sail3'+side
        a = at(m, b)
        fin(m, b, a, a+V((32, s*11, -25)), a+V((79, s*23, -21)), 16, COBALT, TURQUOISE, s)
        a = at(m, 'Body')+ACROSS*32*s
        m.sweep('Body', [a, a+V((13, 0, 48)), p+ACROSS*24*s], [17, 12, 6], STEEL, 15, 4)
    p = V((31, -71, 93))
    relief(m, 'Body', p, [(-56, -12), (-14, 19), (49, 23), (22, -11)], 8, COBALT, SILVER)
    stud(m, 'Body', p+NEAR*7, 15, STEEL, AZURE)


def frayed(m):
    # Where the weave loses tension, the mantle tears free strip by
    # strip. The jagged upper sail rides the old four-link tail.
    mantle = Fabric('MilledWool', scale=1.12, wear=.4, axis='x')
    carve(m, ('Loop', 'Braid'), (37, 0, 91), (1.08, .94, 1.06), 0x542344)
    carve(m, 'Cord', (-19, 0, 126), (1., 1.16, 1.05), 0x732840)
    for j in range(3):
        b = f'Cord{j}'
        p = at(m, b)+V((0, -9, 4))
        fin(m, b, p, p+V((21, -13, 43)), p+V((63-j*12, -9, 81-j*7)),
            13, Coat('Crystal', 0x82253e), FITTING)
    for i in range(3):
        chain = [f'Fray{i}Near{j}' for j in range(4)]
        path = [at(m, b) for b in chain]+[m.bones[chain[-1]][1]]
        for j in range(3 if i == 0 else 2):
            pattern = ((0, 29, 54, 69, 78), (0, 14, 24, 46, 55), (0, 4, -3, -5, -14))[i]
            points = [q+V((-j*k*4, -13-3*j, (h-j*6*k if i<2 else h+j*k*4)))
                      for k, (q, h) in enumerate(zip(path, pattern))]
            m.sweep(chain+[chain[-1]], points, [(5, 6), (7, 19-j*3), (6, 14),
                    (4, 10-j), (.25, .7)], Textile(mantle, (0x8b254c, LAPIS, BLOOD)[j]), 13, 4)
            m.sweep(chain+[chain[-1]], [p+NEAR*6 for p in points],
                    [1.8, 2.5, 2.1, 1.4, .2], (SUNSET, FITTING, BONE)[j], 7, 3)
            a = points[-2]
            p = points[-1]
            for d in (-1, 1):
                q = p+V((-5*j, 0, 11*d))
                m.horn(chain[-1], a, q+V((-8, 0, -3)), q+V((4, 0, 6*d)), 3.6, FITTING, 8)
    a = at(m, 'Needle')
    m.horn('Needle', a, a+V((-19, -17, -3)), a+V((-23, -15, 21)), 9, BONE, 13)


def loose(m):
    # Follow the centre lines of the articulated tails. Five are worn
    # down to wisps. A single broad ribbon leads to the free end.
    threads = ('Fray1', 'Fray2', 'Fray0Far')
    delta = {}
    for (bone, weight), ids in m.influences.items():
        if not bone.startswith(threads):
            continue
        a, b, _ = m.bones[bone]
        d = (b-a).normalized()
        for i in ids:
            v = m.coords[i]-a
            delta[i] = delta.get(i, V((0, 0, 0))) + (v-d*v.dot(d))*(weight*.8)
    for i, value in delta.items():
        m.coords[i] -= value
    carve(m, ('Loop','Braid'), (37, 0, 91), (.76, 1., .76), 0x3d244f)
    carve(m, 'Strip', (-76, 0, 130), (.76, .98, .85), 0x943259)
    chain = [f'Fray0Near{i}' for i in range(4)]
    path = [at(m, b) for b in chain]+[m.bones[chain[-1]][1]]
    ribbon = [p+V((0, -12, sin(j*pi/4)*58)) for j,p in enumerate(path)]
    m.sweep(chain+[chain[-1]], ribbon, [(9, 12), (11, 21), (9, 17), (6, 19), (2, 5)], Textile(Fabric('Satin', axis='x'), BLOOD), 18, 6)
    m.sweep(chain+[chain[-1]], [p+NEAR*9 for p in ribbon], [3, 4, 4, 3, .3], SUNSET, 10, 6)
    p = ribbon[-1]
    for j in (-1, 0, 1):
        q = p+V((6*j, 0, -34))
        m.sweep(chain[-1], [p, q, q+V((-13, 4, -19+4*j))], [3, 1.8, .2], GOLD, 8, 4)
    p = at(m, 'Head')
    for i in range(3):
        q = p+V((14*i, -13, 22-i*5))
        fin(m, 'Head', q, q+V((16+8*i, -8, 46-5*i)), q+V((58+15*i, -7, 77-17*i)), 12, BLOOD, GOLD)
    arc(m, 'Braid', at(m, 'Braid')+NEAR*46, FRONT*29, UP*34, .2, tau-.2, 5, 4, GOLD)


def fate(m):
    # Each loop tied to a different vane, a single gold crossing in the
    # foreground. The threads pass above and below each other in depth.
    carve(m, 'Silk', (50, 0, 181), (.72, .81, .84), LAPIS)
    carve(m, 'Robe', (0, 0, 81), (1.33, .92, .83), 0x572449)
    p = V((93, -42, 170))
    for i in range(4):
        b = f'Silk{i}Near'
        a = .38+i*pi*.25
        long = V((cos(a), 0, sin(a)))
        short = V((-sin(a), 0, cos(a)))
        path = []
        for j in range(41):
            t = tau*j/40
            q = long*66*cos(t)+short*36*sin(2*t)
            path.append(p+q+NEAR*(17*sin(t)+i*2))
        m.sweep(b, path, [8]*len(path), (0xa83c62, 0x573477, 0x88597f, GOLD)[i], 11, 1)
        seam(m, b, [q+NEAR*7 for q in path], 1.7, (SUNSET, BONE, PALE, BRONZE)[i])
    p = at(m, 'Gem')
    arc(m, 'HandNear', p, FRONT*36, UP*24, .22, tau-.22, 4, 3, GOLD)
    stud(m, 'BicepNear', at(m, 'BicepNear')+NEAR*34, 19, BRONZE, DYES[3][3])


def pole(m):
    # A north-pointing star stays fixed inside the turning orrery. Its
    # rays are longer toward the zenith. Silk streams from the lee side.
    carve(m, 'Orrery', (0, 0, 117), (.79, .87, .79), 0x463878)
    carve(m, 'Ribbon', (30, 0, 117), (.72, .86, .61), LAPIS)
    p = at(m, 'Pole')+NEAR*52+V((9, 0, 3))
    for j in range(8):
        a = j*tau/8
        d = FRONT*cos(a)+UP*sin(a)
        r = (42, 92, 146, 87, 123, 76, 108, 72)[j]
        q = p+d*r
        shard(m, 'Pole', p-d*19, q, 26 if j%2==0 else 18,
              SILVER if j%2 else BRONZE, 0xffdd94 if j%2 else PEARL)
        if j%2==0:
            seam(m, 'Pole', [p+d*21+NEAR*17, q.lerp(p,.42)+NEAR*12, q], 1.6, BONE)
    stud(m, 'Pole', p+NEAR*21, 25, LAPIS, SUNSET)
    for j in range(5):
        b = f'RibbonNear{j}'
        q = at(m, b)
        m.sweep(b, [q, q+V((44, -12, 14*j-21)), q+V((113, -19, 25*j-31))],
                [4, 6, .2], TURQUOISE if j%2 else 0x644570, 10, 4)


def design(m):
    # Dividers opened over a plan of the vault. Staggered
    # spaces between the ribs keep the angle of each leg legible.
    carve(m, ('Head','Cape','Robe','Coat'), (7, 0, 132), (1., .9, .83), 0x154d66)
    p = V((79, -11, 243))
    for s in (-1, 1):
        t = p+V((71*s, 0, -129))
        q = p.lerp(t, .73)
        m.sweep('Chest', [p, p.lerp(t, .17), q, t], [9, 13, 10, 2], BRONZE, 10, 2)
        seam(m, 'Chest', [p+NEAR*9, q+NEAR*10], 3.3, AZURE)
        crystal(m, 'Chest', q, t-UP*16, 11, IRON, PEARL)
    stud(m, 'Chest', p, 17, BRONZE, AZURE)
    for j in range(2):
        radius = 62-24*j
        q = p+V((5, 9, -72))
        corners = [q+FRONT*radius*cos(i*pi*.5+.16)+UP*radius*sin(i*pi*.5+.16) for i in range(4)]
        seam(m, 'Chest', corners+corners[:1], 4, SILVER if j else TURQUOISE)
        for a in corners:
            m.oval('Chest', a, (6, 6, 7), DYES[1][3], n=12)
    p = at(m, 'BicepNear')+NEAR*32
    for i in range(3):
        q = p+V((9*i, 0, -8*i))
        relief(m, 'BicepNear', q, [(-24, 2), (0, 24), (26, 0), (0, -19)],
               7, 0x1d485e, GOLD if i%2 else SILVER)
    stud(m, 'BicepNear', p+NEAR*7, 11, BRONZE, ICE)


def passage(m):
    # The final shuttle carries a dwindling reel. A last gold thread runs
    # across six guides along the hull into the eye of the top sail.
    carve(m, 'Spool', (0, 0, 103), (.72, .72, 1.39), 0x4b2d5a)
    carve(m, ('Tail', 'Tassel'), (12, 0, 112), (.82, .88, .72), 0x543777)
    carve(m, 'Body', (0, 0, 91), (1., 1., 1.03), 0x362542)
    p = V((31, -58, 103))
    relief(m, 'Body', p, [(-78, 3), (-53, 24), (18, 32), (74, 19),
           (45, -7), (-28, -26)], 11, LAPIS, FITTING)
    for i, (_, _, rim, light) in enumerate(DYES):
        q = p+V((-54+i*20, -10, 4+i*i*.25))
        stud(m, 'Body', q, 7, rim, light)
    for s, side in SIDES:
        b = 'Sail0'+side
        a = at(m, b)
        q = a+V((19, s*6, 82))
        t = q+V((49, s*5, 55))
        if s < 0:
            m.sweep(b, [a, q, t], [16, 11, 5], FITTING, 16, 6)
            arc(m, b, t+UP*7, FRONT*18, UP*23, 0., tau, 5, 5, GOLD, 20)
        else:
            fin(m, b, a, q, t+V((35, 0, -5)), 16, LAPIS, FITTING, s)
        for i in range(3):
            bone = f'Sail{i+1}'+side
            base = at(m, bone)
            q = base+V((33, 23*s, 88-19*i))
            t = q+V((70-i*12, 9*s, 39-17*i))
            fin(m, bone, base, q, t, 19-i, Coat('Crystal', 0x6c3969) if i%2 else LAPIS, GOLD, s)
        if s < 0:
            needle = at(m, 'Sail0Near')+V((67, -11, 144))
            guide = p+V((47, -11, 11))
            m.sweep(['Body', b, b, b], [guide, guide+V((40, -11, 45)),
                    needle+V((28, -13, -8)), needle], [3, 2.5, 2, 2], SUNSET, 9, 5)
    a = at(m, 'Reed')
    m.sweep('Reed', [a, a+V((-29, -13, -9)), a+V((-61, -6, -10)), a+V((-79, 0, -5))],
            [6, 8, 4, .3], GOLD, 12, 4)


def seamkeeper(m):
    # A sutured rift replaces the fan of banners. Two long needles
    # tension the opposing edges and six stitches bridge the opening.
    carve(m, 'Silk', (50, 0, 174), (.54, .91, .8), 0x171633)
    carve(m, 'Circlet', (17, 0, 184), (.78, .92, .77), BRONZE)
    p = V((107, -51, 162))
    for s in (-1, 1):
        q = p+FRONT*26*s
        a = q+V((-13*s, 0, 67))
        b = q+V((10*s, 0, -24))
        c = q+V((-9*s, 0, -82))
        m.sweep('Chest', [a, q, b, c], [8, 10, 8, .3], STEEL, 13, 5)
        m.sweep('Chest', [a+NEAR*7, q+NEAR*9, b+NEAR*8, c], [2.4, 2.2, 2, .3], PEARL, 8, 5)
        arc(m, 'Chest', a+UP*10, FRONT*11, UP*19, 0., tau, 5, 5, SILVER, 15)
    spans = (38, 33, 29, 26, 18, 18, 26)
    for j in range(6):
        s = -1 if j%2 else 1
        a = p+V((s*spans[j], 0, 61-j*20))
        b = p+V((-s*spans[j+1], 0, 41-j*20))
        mid = a.lerp(b,.53)+NEAR*10
        m.sweep('Chest', [a, mid, b], [5, 5, 5], DYES[j][0], 12, 3)
        m.sweep('Chest', [a+NEAR*4, mid+NEAR*5, b+NEAR*4], [1.8, 1.3, 1.8], DYES[j][3], 8, 3)
    p = at(m, 'Pike')+UP*109
    arc(m, 'HandNear', p, FRONT*18, UP*31, 0., tau, 4, 4, SILVER, 19)
    for i in range(3):
        a = at(m, 'BicepNear')+V((8+i*9, -23, 19-i*14))
        fin(m, 'BicepNear', a, a+V((24, -11, 17)), a+V((47, -13, 45)), 10, LAPIS, OPAL)


def world(m):
    # The six sources feed a physical loom through three moving shuttles.
    # Keep the loom fixed to the moving mantle and leave the outer ring
    # free to spin behind it. The heddles belong to the existing quills.
    carve(m, ('Halo', 'Star'), (40, 44, 156), (.64, .78, .64), BRONZE)
    carve(m, 'Nib', (58, 0, 165), (.39, .89, .76), 0x1b3b4e)
    carve(m, ('Head', 'Fold', 'Raise'), (0, 0, 123), (.96, 1., 1.), 0x1d3955)
    p = V((99, -5, 163))
    for s in (-1, 1):
        a = p+FRONT*55*s
        m.sweep('Mantle', [a-UP*93, a-UP*71, a+UP*68, a+UP*97], [3, 11, 9, 3], BRONZE, 12, 2)
        crystal(m, 'Mantle', a+UP*57, a+UP*105, 10, STEEL, GOLD)
        b = p+UP*68*s
        m.sweep('Mantle', [b+FRONT*64, b-FRONT*64], [13, 13], 0x402533, 18, 1)
        for t in (-1, 1):
            stud(m, 'Mantle', b+FRONT*55*t+NEAR*11, 12, GOLD, AZURE)
    for i, (thread, _, rim, light) in enumerate(DYES):
        a = p+V((-38+15*i, -9, 64))
        b = a-UP*128
        m.sweep('Mantle', [a+UP*9, a, b, b-UP*9], [6, 3, 3, 5], light, 10, 1)
        for q in (a+UP*5, b-UP*5):
            m.sweep('Mantle', [q+FRONT*6, q-FRONT*6], [8, 8], thread, 12, 1)
            seam(m, 'Mantle', [q+UP*7+FRONT*5, q+UP*7-FRONT*5], 2, rim)
    for i in range(3):
        b = f'NibNear{i}'
        t = at(m, b)
        a = t+V((18, -7, 12-i*10))
        c = a+V((63-10*i, 0, 2))
        m.sweep(b, [t, a, c, c+V((23, 0, -5))], [4, 10, 7, .3], GOLD, 11, 2)
        m.sweep(b, [a+NEAR*9, c+NEAR*7], [4, 3], DYES[i*2+1][3], 10, 1)
        # A short length of weft travels with the shuttle, meeting the
        # warp at fixed points on the frame.
        q = p+V((40, -20, 61-i*51))
        m.sweep([b, b, 'Mantle'], [c, c.lerp(q,.5)+UP*10, q], [2.8, 2.4, 2.4], DYES[i*2][3], 8, 5)


# Resolve the original maker before replacing the existing assets.
FIGURES = {
    'BroodmotherArachne': ('PrismWidow', broodmother),
    'SummitWyrm': ('FrostWyrm', summit),
    'LichKingsShade': ('PaleLich', shade),
    'CalderaTitan': ('InfernalTitan', titan),
    'FrozenOne': ('IceGiant', frozen),
    'CrystalColossus': ('CrystalColossus', geode),
    'EyeOfStorm': ('TempestLord', tempest),
    'FaultStalker': ('AmberStalker', stalker),
    'CinderFurnace': ('CinderMaw', furnace),
    'RedTyrant': ('FireWarlord', tyrant),
    'PrismWidow': ('PrismWidow', prism),
    'MirrorEngine': ('ReflectionEngine', mirror),
    'HollowGiant': ('UnlitColossus', hollow),
    'NightSovereign': ('MidnightJudge', night),
    'MouthUnending': ('UnendingMouth', hunger),
    'StoneProcession': ('Processional', procession),
    'EternalArchivist': ('ArchivistEternal', archive),
    'EmptyThrone': ('HollowSovereign', throne),
    'MotherStillWaters': ('StillMother', mother),
    'SilentChoir': ('UnheardChorus', choir),
    'VoiceAtEdge': ('EdgeVoice', voice),
    'RootAllScars': ('ScarWarden', root),
    'EternalEcho': ('TimeEcho', echoes),
    'SilentWarden': ('MutedOne', silence),
    'ScarOrigin': ('FirstAndFinal', wound),
    'Threadbare': ('Threadbare', threadbare),
    'EternalSpindle': ('EternalSpindle', spindle),
    'WildHeart': ('PrimalHeart', wildheart),
    'EdgeGuardian': ('PatternGuard', boundary),
    'EndlessShuttle': ('EndlessShuttle', endless),
    'FrayedOne': ('FrayedOne', frayed),
    'LooseEnd': ('LooseEnd', loose),
    'FateTangler': ('Tangler', fate),
    'PoleStar': ('PoleStar', pole),
    'GrandDesigner': ('SkyWeaver', design),
    'LastShuttle': ('LastShuttle', passage),
    'SeamKeeper': ('TruthKeeper', seamkeeper),
    'WorldLoom': ('WorldLoom', world),
}


def make(m, base, dress):
    base(m)
    # The remade faces keep their base animal or armour under the regalia.
    m.materials.update({SHALE:'Rock', SILVER:'Steel', COBALT:'WornSteel', IRON:'Iron', EMBER:'Rock',
                        SCAR:'Rune', BLOOD:'Skin', BONE:'Bone', LAPIS:'Crystal', TURQUOISE:'Crystal',
                        PALE:'Rune', SUNSET:'Rune'})
    dress(m)


def register(models):
    makers = {key: partial(make, base=models[original], dress=dress)
              for key, (original, dress) in FIGURES.items()}
    models.update(makers)
