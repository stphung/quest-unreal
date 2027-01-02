"""The vanguard's painted shapes, in centimetres. Negative X faces the hero.

The sculpt lives in local frames so all of the original joints can keep their
positions. Section changes and painted edge lights carry the forms in profile.
"""
from math import cos, copysign, exp, pi, sin, tau
from .gouache import fluted, stroke
from .skin import Coat, Textile, ACROSS, FRONT, UP, SIDES, V, blend, INK, IVORY

SHADOW = (0x181725, .89, 0., 0.)
STEEL_EDGE = (0xc7d7d9, .53, .43, .01)
BRONZE = (0xaf6b39, .68, .31, .01)
HIDE, SOLE, LACE = 0x63382d, 0x271923, 0xd7a05a
BONE = 0xead9ad


def mix(a, b, t):
    """Keep the first dye's finish and vary only its pigment."""
    c = a[0] if isinstance(a, tuple) else a
    d = b[0] if isinstance(b, tuple) else b
    rgb = sum(round(((c >> i) & 255) * (1-t) + ((d >> i) & 255) * t) << i
              for i in (0, 8, 16))
    if isinstance(a, Textile) and a.cut:
        return Textile(a.cut, (rgb, *a[1:]))
    if isinstance(a, Coat):
        return Coat(a.role, (rgb, *a[1:]))
    return (rgb, *a[1:]) if isinstance(a, tuple) else rgb


def paint_metal(paint):
    return paint if isinstance(paint, tuple) else (paint, .66, .31, .01)


def signed(x, power):
    return copysign(abs(x)**power, x)


def frame(origin, x=V((1, 0, 0)), y=ACROSS, z=UP):
    return lambda u, v, d=0: origin + x*u + y*v + z*d


def side_frame(origin, s, up=UP, scale=1):
    vertical = V((up.x, 0, up.z)).normalized()
    return frame(origin, V((vertical.z, 0, -vertical.x))*scale,
                 vertical*scale, ACROSS*(s*scale))


def panel(m, bone, p, outline, color, edge, depth=6, bevel=.13, ridge=2.3):
    """Flanged sheet, inset panel, and raised boss. Reverse for the far side."""
    n = len(outline)
    o = p(0, 0, 0)
    normal = (p(1, 0, 0)-o).cross(p(0, 1, 0)-o)
    winding = sum(x*v-y*u for (x,y),(u,v) in zip(outline, outline[1:]+outline[:1]))
    if normal.dot(p(0, 0, 1)-o) * winding < 0:
        outline = outline[::-1]
    first = len(m.coords)
    height = max(abs(z) for x,z in outline)
    for i,(radius,d,col,light) in enumerate((
            (.84, -depth, color, .45), (1., -.82, color, .65),
            (.987, .1, edge, 1.17), (1.-bevel, .65, edge, .87),
            (.955-bevel, .52, color, .7))):
        row = len(m.coords)
        for j,(x,z) in enumerate(outline):
            m.vertex(p(radius*x, radius*z, d), col, bone,
                     light * (1 + .28*z/height + .06*sin(j*2.8)))
        if i:
            m.band(row-n, n)
    m.faces.append(tuple(reversed(range(first, first+n))))
    peak = m.vertex(p(0, 0, .7+ridge), color, bone, 1.24)
    for j in range(n):
        m.faces.append((row+j, row+(j+1)%n, peak))


def loft(m, bone, p, rows, color, n=20, power=.85, sculpt=None):
    """Closed courses of (height, centre x, fore/aft, breadth, value [, dye])."""
    first = len(m.coords)
    for i,(z,cx,rx,ry,light,*dye) in enumerate(rows):
        row = len(m.coords)
        weight = bone[i] if isinstance(bone, list) else bone
        for j in range(n):
            a = tau*j/n
            x,y = -signed(cos(a), power), -signed(sin(a), power)
            v = light*(.99+.045*sin(a*4+.14*i)-.07*x)
            q = (cx+rx*x, ry*y, z, dye[0] if dye else color, v)
            if sculpt:
                q = sculpt(i, a, *q)
            m.vertex(p(*q[:3]), q[3], weight, q[4])
        if i:
            m.band(row-n, n)
    m.faces.append(tuple(reversed(range(first, first+n))))
    m.faces.append(tuple(range(row, row+n)))


def segment(m, bone, a, b, profile, color, n=16, power=.86, sculpt=None):
    """Profiles use fractional distance down a bone and a radius in centimetres."""
    d = b-a
    x = ACROSS.cross(d).normalized()
    y = d.cross(x).normalized()
    rows = [(t, 0, radius, radius, light, *dye) for t,radius,light,*dye in profile]
    loft(m, bone, frame(a, x, y, d), rows, color, n, power, sculpt)


def lock(m, bone, points, widths, dye, broad=ACROSS, depth=.64, n=10):
    """Swept tuft, plume or horn. A crest catches light against a darker root."""
    start = len(m.coords)
    axis = broad.copy()
    path = list(map(V, points))
    # Even midpoint spacing smooths the bend of each major lock without
    # tessellating the short lids and other small features.
    if max(widths)>3:
        def refine(keys):
            result = []
            for i,(a,b) in enumerate(zip(keys, keys[1:])):
                c,d = keys[max(0,i-1)],keys[min(i+2,len(keys)-1)]
                result.extend((a, ((a+b)*9-c-d)*(1/16)))
            return result+[keys[-1]]
        path, widths = refine(path), refine(widths)
    for i,(p,w) in enumerate(zip(path, widths)):
        d = (path[min(i+1, len(path)-1)] - path[max(0, i-1)]).normalized()
        if abs(axis.dot(d)) > .96:
            axis = UP if abs(d.z)<.94 else FRONT
        side = d.cross(axis).normalized()
        axis = side.cross(d).normalized()
        u = i/(len(path)-1)
        row = len(m.coords)
        for j in range(n):
            a = tau*j/n
            off = axis*cos(a) + side*(depth*sin(a))
            light = .64+.33*sin(pi*u)+.18*sin(a*3-.6*u)+.24*off.z+.12*u
            m.vertex(p+off*w, dye, bone, light)
        if i:
            m.band(row-n, n)
    m.faces.append(tuple(reversed(range(start, start+n))))
    m.faces.append(tuple(range(row, row+n)))


def gem(m, bone, p, width, height, dye, rim, depth=3):
    panel(m, bone, p, [(-width,0), (0,-height), (width,0), (0,height)],
          Coat('Crystal', dye), rim, depth=depth, bevel=.23, ridge=depth)


def cut_eye(m, bone, at, width, lid, color, s, irised, skull=False):
    """Carve a tapered, swept-back eye, with a dark upper lid and inset iris."""
    first = len(m.coords)
    # Each ray traces an ellipse onto the local cheek or the visor.
    n = 20
    for i,(rx,ry,d,dye,value) in enumerate((
            (1.15,1.27,-.35,SHADOW,.4), (1.11,1.15,.42,SHADOW,.55),
            (1.,1.,.7,SHADOW,.98), (.89,.76,1.,color,.84),
            (.6,.64,1.38,color,1.), (.17,.24,1.78,color,1.14))):
        row = len(m.coords)
        for j in range(n):
            a = tau*j/n
            u = -s*rx*cos(a)
            v = ry*sin(a)*(1 if skull else 1-.22*abs(cos(a)))
            if skull and i in (3,4):
                dye = SHADOW if i==3 else mix(color,INK,.55)
            m.vertex(at(width*u, lid*v, d), dye, bone, value*(1-.23*v))
        if i:
            m.band(row-n, n)
    m.faces.append(tuple(range(row, row+n)))
    if irised:
        # Iris and pupil beneath the frowning lid. One pale catchlight.
        iris = at(-.24*width, .13*lid, 1.62)
        m.oval(bone, iris, (1.62, 2.1, lid*.8), 0x332029, -.05, 12)
        m.oval(bone, iris+V((-1.29, .55*s, .8)), (.68,.54,.59), IVORY, n=8)
    m.coat_since(first+3*n, 'Crystal')


def face(m, origin, skin, glow, style):
    """Continuous cheek, orbital and nasal planes with a weighted lower jaw."""
    head, jaw = 'Head', 'Jaw'
    brute = style in ('raider', 'tusk', 'devil', 'fur')
    skull = style in ('skull', 'boneking', 'stag')
    gaunt = skull or style=='rot'
    long = style=='stag'
    delicate = style in ('veil', 'fin', 'crest')
    masked = style in ('wraps', 'kerchief')
    scale = 1.21 if brute else .94 if delicate else 1.
    p = frame(origin, V((1.09 if brute else 1,0,0)), ACROSS*scale, UP)
    # Height, nose-side surface, occipital surface, half breadth, painted value.
    if long:
        skin = mix(skin,BONE,.81)
    profile = [
        (-9,-22,-8,7,.51), (-7,-26,-2,11,.68), (-3,-28,6,15,.94),
        (2,-28,13,18,.89), (7,-28,17,18.4,.83), (10,-27,19,18,.9),
        (14,-26,20,19.3,1.06), (17,-25,21,19.95,1.18), (20,-24,21,20,.99),
        (24,-24,22,20.4,.95), (28,-25,22,20.6,1.13), (33,-24,21,20.4,1.12),
        (39,-21,18,18.6,1.06), (44,-15,13,14,.95), (47,-8,7,8,.82),
        (48,-3,2,3,.75)]
    if brute:
        profile[:6] = [
            (-12,-28,-8,9,.57), (-10,-32,1,14,.66), (-6,-34,7,18,.97),
            (0,-34,12,21,.95), (6,-32,17,20,.82), (10,-29,18,19.2,.96)]
    elif long:
        profile[:6] = [
            (-19,-46,-25,5,.38), (-17,-49,-5,8,.65), (-11,-48,3,10,.78),
            (-4,-46,9,11,.86), (4,-38,15,14,.87), (10,-31,18,17,.99)]
    elif gaunt:
        profile[:6] = [
            (-11,-22,-7,6,.47), (-9,-27,-2,9,.58), (-5,-29,7,12,.95),
            (1,-29,10,13,.54), (7,-28,16,13,.48), (10,-27,18,16,.67)]
    elif delicate:
        profile[:6] = [
            (-8,-21,-9,5,.55), (-6,-25,-3,9,.66), (-3,-26,7,12,.95),
            (2,-26,12,15,.87), (7,-26,17,16,.83), (10,-26,19,17,.92)]

    def surface(y, z, row=None):
        if row is None:
            for a,b in zip(courses,courses[1:]):
                if z<=b[0]:
                    t = (z-a[0])/(b[0]-a[0])
                    row = tuple(q+(r-q)*t for q,r in zip(a,b))
                    break
        _,front,back,w,light = row
        mid = (front+back)*.5
        u = abs(y)
        nx = min(1., u/w)
        x = mid - (mid-front) * (1.-nx**2.52)**.43
        def bulge(center, level, bw, high):
            return exp(-((u-center)/bw)**2-((z-level)/high)**2)
        # The ridge is part of the face. The nose flares at the tip and
        # narrows into a furrow between the brows.
        socket = bulge(10.9, 21.5+.23*(u-10), 6.6, 4.5)
        brow = bulge(10.8, 26.2+.28*(u-10), 7.4, 3.8)
        cheek = bulge(13.9, 15.6+.23*(u-12), 5.7, 4.3)
        nose = (4.4*bulge(0,20,3.3,8) +
                (8.6 if brute else 7.3)*bulge(0,14.2,6.3 if brute else 4.1,3.9) +
                (5 if brute else 3.1)*bulge(4.2,13,3,2.1))
        if masked:
            nose *= .54
        if skull:
            nose = -4.1*bulge(0,13,3.1,4.7)+1.7*bulge(0,20,3,6.)
        x += (6.6 if gaunt else 2.45)*socket - (4.8 if brute else 3.45)*brow
        x -= nose + (4.3 if gaunt else 3.3)*cheek
        x += (3.95 if gaunt else .97)*bulge(13,9,4,4.8)
        x -= 1.35*bulge(2,6.2,6,2.5)
        value = (.67+.33*light)*(.92 + .18*brow + .18*cheek - .52*socket -
                       .19*bulge(0,10.8,7.5,1.8) - .16*bulge(12,6,5,6))
        return x,value

    first = len(m.coords)
    n = 56
    courses = []
    for i,(a,b) in enumerate(zip(profile,profile[1:])):
        for j in range(3):
            t = j/3
            def curve(p,q,r,s):
                return q+.5*t*((r-p)+t*(2*p-5*q+4*r-s+t*(3*(q-r)+s-p)))
            courses.append(tuple(curve(*args) for args in zip(
                profile[max(0,i-1)],a,b,profile[min(i+2,len(profile)-1)])))
    courses.append(profile[-1])
    for i,row in enumerate(courses):
        z,front,back,w,light = row
        start = len(m.coords)
        for j in range(n):
            a = tau*j/n
            y = -w*sin(a)
            dye = skin
            if cos(a) > 0:
                x,value = surface(y,z,row)
                warm = exp(-((abs(y)-11)/7)**2-((z-15)/3.6)**2)
                if not gaunt:
                    dye = mix(skin, 0xb05c3d if not brute else 0xd4ad61, round(warm*.22, 2))
                elif abs(y)<3 and 10<z<16 and skull:
                    dye = 0x4c3630
            else:
                x = .5*(front+back)-(back-front)*.5*cos(a)
                value = (.67+.33*light)*(.84-.15*cos(a))
            if not gaunt:
                stubble = exp(-((z+3)/10)**2)
                shade = exp(-((z-21)/5)**2-((abs(y)-13)/8)**2)
                dye = mix(dye,0x27182e,round(.16*stubble+.21*shade,2))
            jaw_weight = max(0, min(1, (8-z)/4)) * max(0, min(1,(5-x)*.1))
            m.vertex(p(x,y,z), dye, blend(head,jaw,jaw_weight), value)
        if i:
            m.band(start-n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(start,start+n)))

    def on(y,z,d=0):
        return p(surface(y,z)[0]-d,y,z)

    def relief(s,bone,a,b,c,w,rise,color):
        # Follow the cheek, including the curvature of the eye socket. The
        # turned-down edges of the ridge are buried in the face on both sides.
        a,b,c = map(V,(a,b,c))
        for i in range(10):
            t = i/9
            y,z = a*(1-t)**2+b*2*t*(1-t)+c*t*t
            dy,dz = (b-a).lerp(c-b,t).normalized()
            f = .035+.965*sin(pi*t)**.81
            row = len(m.coords)
            for j,(u,d,v) in enumerate([(-1,-.42,.67),(-.62,.19,.74),(-.14,.81,1.09),
                                        (.27,1,1.24),(.77,.22,.92),(1,-.42,.87)]):
                offset = u*w*f
                q = on((y+s*dz*offset)*s,z-s*dy*offset,d*rise*f+.08)
                m.vertex(q,color,bone,v)
            if i:
                for j in range(5):
                    k = row+j
                    m.faces.append((k-6,k,k+1,k-5))

    for s,_ in SIDES:
        def at(u,v,d):
            y = 10.6+u
            z = 21.75+.26*u+v
            return on(s*y,z,d)+V((0,s*d*.49,0))
        eye = glow if gaunt or brute or style not in ('kerchief','pirate') else 0xf1ce94
        length, lid = (6.5,4.92) if gaunt else (5.6,2.84)
        cut_eye(m, head, at, length, lid, eye, s, not gaunt and not delicate, gaunt)
        if not skull:
            for top in (True, False):
                arc = []
                for j in range(9):
                    a = pi*j/8
                    u,v = cos(a),sin(a)*(1 if top else -1)
                    arc.append(at(length*1.13*u, lid*(.91 if top else 1.1)*v,
                                  .3+sin(a)*.75))
                m.sweep(head, arc,[.17,.67,1.02,1.08,1.14,1,.82,.5,.1],
                        mix(skin, INK, .39 if top else .08),n=8,steps=1,axis=UP)
        else:
            lock(m,head,[on(k*s,z,d) for k,z,d in (
                (3,25,1.3),(6,26.1,1.7),(11,28.3,1.9),(16,30.3,.6),(19,29.6,0))],
                [.9,1.65,2.4,2.3,.4],skin,UP)
        if not masked:
            # High cheek and angled lower orbital rim. Taper both edges into
            # the zygomatic plane, then tuck a cooler fold underneath.
            relief(s,head,(6,16.1),(14,15.7),(18.1,20),1.34,.8,skin)
            if brute or gaunt:
                relief(s,head,(4,24.5),(11,28.),(18,30.5),2.35,1.9,skin)
                relief(s,head,(9,28.5),(14,31.4),(17.8,32),1.,.64,skin)
                relief(s,head,(1.3,24.9),(2,30.5),(5.5,35.5),1.1,.78,skin)
            if brute:
                relief(s,head,(5,12.8),(10,13.2),(14,7.4),1.5,.78,skin)
                relief(s,jaw,(9,3.),(13,-3.),(7,-8.),2.1,1.22,skin)
                relief(s,jaw,(13,3.),(17,-4.),(11,-7.),1.4,.87,skin)
            elif skull:
                # Stress fractures across the bone temple and brow.
                for j in range(2):
                    arc = [on(y*s,z,.5) for y,z in (
                        (4+j*7,43-j*3),(6+j*6,39-j*4),(4+j*6,37-j*4),(8+j*6,31-j*3))]
                    m.sweep(head,arc,[.13,.65,.45,.12],mix(skin,INK,.67),n=6,steps=1)
        if not skull:
            dye = mix(skin, 0x2a1422,.72 if not brute else .32)
            lock(m, head, [on(k*s,z,d) for k,z,d in (
                (2.3,23.6,.7), (5,24.2,1.23), (10,26.5,1.6),
                (15,28.2,1.6), (18,28.3,1.4), (19.3,27.9,0))],
                [.26,2.35,2.85,2.25,1.4,.19], dye, UP, .73, 10)
        if gaunt:
            # Deep temple and a broken arch follow the jaw hinge, clear of
            # the lower teeth and the independent jaw pivot.
            lock(m, head, [p(*q) for q in [
                (-16,14*s,18),(-11,18*s,16),(-3,20*s,17),(5,19*s,20),(9,17*s,22)]],
                [1.5,3.8,3.7,2.6,.3], skin, UP, 1.03)
            lock(m, jaw, [p(*q) for q in [
                (-4,16*s,14),(-5,17*s,8),(-7,16*s,0),(-17,12*s,-5),(-24,7*s,-8)]],
                [1.4,3.25,3.4,3.7,1.5], skin, ACROSS, 1.41)
            m.sweep(head, [p(-16,17*s,15),p(-12,17*s,11),p(-10,16*s,7),p(-7,14*s,3)],
                    [.25,1.7,2.2,.55],mix(skin,INK,.66),n=8,steps=1)
        if not masked:
            if skull:
                lock(m, head, [on(k*s,z,1.) for k,z in (
                    (1,18),(2.3,14),(2.5,11),(1.6,9.8))],
                    [.1,1.7,2.2,.24], SHADOW, ACROSS, .74)
            elif not long:
                m.oval(head, on(4.2*s,12.1,.4), (1.15,2.15,1.13), mix(skin,INK,.73), .44, 10)
    if not masked:
        mouth = -8.9 if long else 3.3 if gaunt else 5.3
        width = 8.8 if long else 11.5 if gaunt else 14 if brute else 9.3
        pts = [on(t*width,mouth-1.7*t*t,.26) for t in (-1.,-.85,-.5,-.25,0.,.25,.5,.85,1.)]
        m.sweep(jaw, pts, [.21,.86,.85,.96,.91,.96,.85,.86,.21],
                0x361929, n=8, steps=1, axis=UP)
        if brute:
            relief(1,jaw,(-12,2.9),(0,4.1),(12,2.9),1.26,1.31,mix(skin,0x712e33,.25))
            relief(1,jaw,(-8,1.2),(0,.9),(8,1.2),.48,.42,mix(skin,INK,.38))
            relief(1,jaw,(-8,-3.2),(0,-4.2),(8,-3),2.2,.95,skin)
        if gaunt:
            for i in range(-3,4):
                y = i*2.7
                z = mouth+2-.95*abs(i/3)
                q = on(y,z,.6)
                segment(m, head, q+UP*1.2, q-UP*(2.8+.55*sin(3*i)),
                        [(0,1.49,.65),(.41,1.37,1.1),(1.,.95,.87)], BONE, 8, .58)
                q = on(y,z-3.9,.88)
                segment(m, jaw, q-UP*1.8, q+UP*.87,
                        [(0,1.5,.76),(.66,1.28,.95),(1.,1.,1.1)], BONE, 8, .57)
        elif not brute:
            m.sweep(jaw,[v-UP*.94 for v in pts[1:-1]],[.25,1.1,1.34,1.26,1.34,1.1,.25],
                    mix(skin,0x7e2e37,.32),n=8,steps=1,axis=UP)
    return p


def ear(m, p, s, skin, rim, pointed=False, hoop=False):
    # Rim, concha and lobe share one ear profile rather than a separate cone.
    ring = ([(-2,11),(7,12),(23,21),(31,32),(45,45),(23,39),(8,33),(-4,29)]
            if pointed else [(-3,11),(2,9),(5,11),(9,19),(9,24),(4,27),(-2,25),(-6,20)])
    center = V((8,22)) if pointed else V((2,18))
    if s>0:
        ring = ring[::-1]
    n = len(ring)
    start = len(m.coords)
    for i,(r,d,value) in enumerate(((.73,-6,.61),(1.,-1,.87),(.92,1.5,1.12),
                                   (.78,2,1.15),(.58,.1,.65),(.3,-1,.59))):
        row = len(m.coords)
        for j,point in enumerate(ring):
            q = V(point)
            x,z = center.lerp(q,r)
            y = 21+.45*x if pointed else 20+.22*x
            color = skin if i<4 else mix(skin,0x793434,.32)
            m.vertex(p(x,(y+d)*s,z),color,'Head',value)
        if i:
            m.band(row-n,n)
    m.faces.append(tuple(reversed(range(start,start+n))))
    m.faces.append(tuple(range(row,row+n)))
    if hoop:
        arc = [p(1.7+3.3*cos(a),s*(24.1+.8*cos(a)),8.6+5*sin(a))
               for a in (tau*i/14 for i in range(15))]
        m.sweep('Head',arc,[1.18]*len(arc),rim,8,1,ACROSS)


def headwrap(m, p, skin, cloth, rim, style):
    """Angled head knot, folded facial veil and a pair of wind-blown tails."""
    mummy = style=='wraps'
    head, jaw = 'Head','Jaw'
    light = mix(cloth,IVORY,.2)
    dark = mix(cloth,INK,.33)
    def wrap(i,a,x,y,z,c,v):
        z += 2.4*sin(a)*(.6+.4*cos(a)) + 1.4*cos(2*a) - .75*sin(a*4)
        z += (.4*x if i<3 else .1*x)*.21
        return x,y,z,c,v
    loft(m,head,p,[
        (30,-4,23,22,.45,dark),(30.3,-4,25,24,.74),
        (32,-4,25.3,24.5,1.15,light),(33,-4,24,24,.65),
        (35,-3,25,24.8,.92),(39,-2,24.8,24,1.2),
        (40,0,24,22,.88),(43,2,23.5,22,1.08),
        (48,4,21,18,1.17),(51,7,17,13,1.03),(52,9,10,6,.89),
        (52.8,9,4,3,.75)],cloth,32,.87,wrap)
    def fold(i,a,x,y,z,c,v):
        t = i/10
        k = .9*sin(5*a+.55*i)
        x -= k*1.4
        y += k
        z += (1.-t)*(-5*cos(a)+2.2*sin(2*a))
        z += t*(3.1*cos(2*a)+1.1*sin(3*a)-1.5)
        if i>=8:
            z += max(0,-x-18)*.1
        if i in (3,6,10):
            c = mix(c,IVORY,.051)
        return x,y,z,c,v*(1+.12*k)
    loft(m,jaw,p,[
        (-19,-15,9,9,.58),( -13,-11,20,17,.71),(-7,-8,26,21,.96),
        (-4,-7,28,22,1.06),(-2,-7,25,22,.68),
        (1,-5,29,23,.89),(5,-4,30,23.5,1.12),
        (7,-4,29,22.9,.85),(9,-4,30,23.6,.94),
        (13,-5,30.5,23.2,1.03),(15,-5,30.2,22.7,1.19,light),
        (15.5,-4,29,22,.82)],cloth,32,.85,fold)
    if mummy:
        for j in range(3):
            def strip(i,a,x,y,z,c,v):
                return x,y,z+(4.8-2.4*j)*sin(a)-1.9*cos(2*a),c,v
            z = 32+5*j
            loft(m,head,p,[(z,-1+j*2,27-j*1.5,25-j,.73),
                          (z+3.6,-1+j*2,27.4-j*1.5,25.4-j,1.08),
                          (z+4,-1+j*2,27.5-j*1.5,25.6-j,.93,light)],
                 mix(cloth,HIDE,.07*j),24,.84,strip)
    else:
        q = p(19,-13,33)
        for i in range(2):
            lock(m,head,[q,p(34,-10+4*i,38+i*2),p(48,-4+i*9,37-5*i),
                         p(64,3+i*8,31-9*i),p(78-i*9,8+i*5,23-17*i)],
                 [4,6.3,5.5,4.7,.4], cloth if i else dark,UP,.28)
        segment(m,head,q-V((3,0,6)),q+V((4,0,6)),
                [(0,5,.6),(.22,7,.89),(.68,7.6,1.),(1,5,1.1)],cloth)
    for s,_ in SIDES:
        if not mummy:
            ear(m,p,s,skin,rim,hoop=s<0)
            stroke(m,head,p(-20,17*s,35),p(-6,29*s,37),p(16,18*s,40),2.4,
                   dark,light,ACROSS*s,bend=.67)
            stroke(m,jaw,p(-29,18*s,5),p(-19,32*s,1),p(5,21*s,3),
                   2.4,dark,light,ACROSS*s,bend=.58)
        plane = side_frame(p(4,24.9*s,34),s)
        if s<0:
            panel(m,head,plane,[(-6,4),(-5,-3),(1,-4),(5,-3),(6,3),(0,5)],
                  dark if not mummy else rim,rim,4)
            m.oval(head,plane(0,0,3),(1.9,1.4,1.8),rim,n=8)


def captain(m, p, skin, cloth, plate, rim, sea):
    """A captain's creased bicorne, brass cockade, ragged beard and dyed quill."""
    head,jaw = 'Head','Jaw'
    hair = 0x173739 if sea else 0x38212a
    light = 0x527377 if sea else 0x6b3c37
    loft(m, head, p, [
        (29,-2,25,22,.57), (31,-2,26,23,1.21), (36,-2,26,23,.96),
        (39,0,26,22,1.11),(40,0,25,22,.82,plate),
        (48,1,25,22,1.1,plate), (53,1,23,20,1.1,plate),
        (55,1,19,15,.78,plate), (55.5,0,9,7,.69,plate)], Textile('MilledWool', cloth),32)
    for s,_ in SIDES:
        ear(m,p,s,skin,rim,hoop=True)
        # Backward rake on the brim lets the scowl remain visible in profile.
        plane = side_frame(p(-1,s*23,45),s)
        def brim(u,v,d):
            rolled = max(0., (-u-9)/29)
            y = -16*rolled**1.6 + .22*u + 6 + .14*v
            return plane(u,v,d+y)
        panel(m, head, brim,[(-39,-9),(-25,-13),(-9,-11),(8,-8),(24,-8),
            (45,-13),(53,-3),(45,4),(26,11),(9,20),(-4,22),(-20,15),(-33,3)],
            plate,rim,7,.096,3.1)
        # Sideburns turn in under the jaw. The ends split into locks.
        for j in range(4):
            y = s*(17.6-j*4.65)
            x = -7-6.7*j
            z = 19-j*5.4
            stroke(m,jaw,p(x-3,y+s*2,z),p(x-9,y+s*14,-4),
                   p(x-3,y-s*2,-20-j*4.2),4.8,hair,mix(light,IVORY,.19),
                   V((-.61,s*.79,.02)),bend=.96)
            stroke(m,jaw,p(x-4,y+s*2,z-2),p(x-10,y+s*11,-4),
                   p(x-4,y-s*1.5,-18-j*4.1),2.4,light,mix(hair,IVORY,.22),
                   V((-.61,s*.79,.02)),bend=.91)
            lock(m, jaw, [p(x,y,z),p(x-1,y+s*2,z-9),p(x-3,y+s*3,-7),
                          p(x-5,y,-14-j*2.4),p(x-2,y-s*2,-19-j*3.7)],
                 [2.4,6.2,7.3,5.4,.26],hair if j!=2 else mix(hair,light,.44),ACROSS,.96)
        stroke(m,jaw,p(-30,0,7.8),p(-34,13*s,11),p(-24,19*s,-4),
               3.25,hair,light,V((-.75,.65*s,.1)),bend=.81)
        lock(m, jaw,[p(-29,s*2,8),p(-31,s*6,8.8),p(-30,s*12,7.2),
                     p(-27,s*17,3),p(-23,s*19,-4)],
             [1.5,3,3.1,2.6,.27],light,UP,.94)
        lock(m, head,[p(6,18*s,33),p(15,20*s,25),p(19,17*s,14),p(19,17*s,2),
                      p(24,14*s,-7)], [3,6.5,8,6,.24],hair,ACROSS,1.26)
        stroke(m,head,p(10,18*s,30),p(17,28*s,7),p(21,17*s,-9),
               4.8,hair,light,ACROSS*s,bend=.9)
        lock(m, head,[p(8,10*s,32),p(23,13*s,19),p(25,10*s,0),p(30,11*s,-12)],
             [5,9,9,.18], hair, ACROSS, 1.25)
    lock(m,jaw,[p(-24,0,1),p(-28,0,-4),p(-31,0,-14),p(-34,0,-25),p(-38,0,-33)],
         [7,11,10,5,.25],hair, ACROSS,.92)
    for j in range(2):
        q = p(6,-34,51)
        lock(m, head, [q,p(20,-33,68),p(37,-31,76-j*6),
                        p(56,-28,78-j*9),p(73,-21,70-j*10)],
             [2,6.75,7,5.7,.23], cloth if j==0 else mix(cloth,INK,.38),UP,.35)
    plane = side_frame(p(5,-35,48),-1)
    panel(m,head,plane,[(-10,0),(-4,-10),(3,-9),(10,1),(6,9),(-5,8)],cloth,rim,7)
    gem(m,head,lambda x,z,d:plane(x,z,d+3),4.4,5.9,rim,plate)


def wild(m, p, skin, cloth, rim, style):
    head,jaw = 'Head','Jaw'
    yeti = style=='fur'
    orc = style=='raider'
    troll = style=='tusk'
    dark = 0x271e2b if orc else mix(cloth,INK,.49)
    hair = 0x432a38 if orc else cloth
    for s,_ in SIDES:
        if not yeti:
            ear(m,p,s,skin,rim,pointed=True,hoop=troll or orc)
        # The jaw owns both the tooth root and the upward hook of the tusk.
        length = 1.25 if troll else .68 if yeti else 1.
        root = p(-27,14*s,.5)
        points = [root,p(-30,16.3*s,4),p(-34,18*s,9),p(-38,19.5*s,14),
                  p(-39.3,19.1*s,20),p(-39,18.6*s,27)]
        points = [root+(v-root)*length for v in points]
        tip = 2 if orc and s>0 else .2
        fluted(m,jaw,points,[6.2,5.3,4.6,3.5,2.3,tip],Coat('Bone', 0x98714d),IVORY,n=14,steps=2,rings=5)
        lock(m,jaw,[p(-24,14*s,-2),p(-28,15*s,.2),p(-29,16*s,3),p(-31,16*s,4)],
             [6.5,6.4,6.,5.4],mix(skin,INK,.16),ACROSS,.85)
        if troll or orc:
            segment(m,jaw,points[1],points[2],
                    [(0,5.3,.58),(.19,5.6,1.06),(.8,5.15,1.),(1,5,.61)],rim,12)
            lock(m,jaw,[p(-20,17*s,-2),p(-25,19*s,3),p(-28,20*s,9),
                        p(-28.7,20*s,14)], [3.75,3.1,2.05,.2],Coat('Bone', 0xe7ba80),ACROSS,.96)
            # A broken war-paint stripe straddles the cheek and temple.
            for j in range(2):
                path = [p(-17+4*j,17.5*s,17),p(-14+4*j,19*s,14),
                        p(-11+4*j,18*s,10),p(-10+4*j,18.4*s,7)]
                lock(m,head,path,[.76,1.58,1.3,.13],0xbe5337 if orc else 0xd3945c,
                     V((1,0,0)),.61,8)
        if yeti:
            for j in range(5):
                q = p(-4+j*6,(16-j)*s,31-j*2)
                lock(m,head,[q,q+V((3,7*s,-10)),q+V((6,9*s,-21)),
                             q+V((11,7*s,-33)),q+V((13,6*s,-44+2*j))],
                     [4,9,9,5,.3],hair if j%2==0 else mix(hair,0x579bbc,.29),ACROSS,1.2)
        if troll or yeti:
            for j in range(3):
                a = p(5+4*j,12*s,36-10*j)
                lock(m,head,[a,a+V((14,s*3,5)),a+V((26,s*4,4)),
                             a+V((41,4*s,1-4*j)),a+V((55,8*s,-6-6*j))],
                     [4,9,10,6,.21],hair if j!=1 else mix(hair,dark,.54),UP,.57)
    if troll or orc:
        # Reinforced head tie, with a hammered centre and overlapping creases.
        def tie(i,a,x,y,z,c,v):
            return x,y,z+.19*x-1.1*sin(a),c,v
        loft(m,head,p,[(34,-2,24.7,21.1,.47),(35,-2,26.6,22,.89),
                        (38,-2,26.5,21.8,1.12),(39,-2,25.9,21.5,.66),
                        (42,-2,25.3,20.6,1.12),(43,-2,24.8,20.,.82)],
             Textile('WashedLinen', cloth if orc else 0x5e3031),24,.91,tie)
        for s,_ in SIDES:
            q = side_frame(p(1,s*22,38),s)
            gem(m,head,q,6,6.6,rim,dark)
            for i in range(3):
                base = p(-9+i*6,s*(19-i),40)
                stroke(m,head,base,base+V((15,s*6,13)),base+V((32,s*4,16-i*7)),
                       6,hair,mix(hair,IVORY,.23),ACROSS*s,bend=.78)
    if orc:
        lock(m,head,[p(-19,0,34),p(-14,0,43),p(-3,0,48),p(13,0,45),p(23,0,32)],
             [4,10,14,13,4],dark)
        segment(m,head,p(2,0,46),p(9,0,60),
                [(0,11,.65),(.23,12,1.,rim),(.28,10.9,1.),(.64,10,.82),(.91,11,1.,rim),
                 (1.,10,.71,rim)],Textile('Braid', cloth),16)
    for i in range(5 if orc else 6):
        pos = p(6+i*1.3,-7+3.6*i,53) if orc else p(-18+7.3*i,(-1)**i*2.8,36-.2*i)
        end = 24-6.5*i if orc else 39-i*6
        lock(m,head,[pos,pos+V((2,1,11)),pos+V((10,0,19-i*1.9)),
                     pos+V((24,-1,end*.93)),pos+V((41+1.5*i,-1,end))],
             [4,7 if orc else 10,8,5,.27],hair if i%2==0 else mix(hair,dark,.38),ACROSS,.82)
        if i<4:
            for s,_ in SIDES:
                start = pos+V((0,4*s,2))
                stroke(m,head,start,start+V((2,5*s,24-i*1.5)),
                       pos+V((41+1.5*i,s*3,end+2)),4.1,
                       hair,mix(hair,IVORY,.31),ACROSS*s,bend=.78)
    if yeti:
        for i in range(-3,4):
            a = p(-28+2.3*abs(i), i*5.7, 1+.5*abs(i))
            stroke(m,jaw,a+V((-3,0,1)),a+V((-15,i,-19)),a+V((2,2*i,-39+6*abs(i))),
                   5,Coat('Fur', 0x7e98b3),0xf9fff3,V((-1,.23*i,0)),bend=.7)
            lock(m,jaw,[a,a+V((-5,0,-8)),a+V((-6,i,-14)),
                        a+V((-5,i,-25+3*abs(i))),a+V((0,2*i,-36+6*abs(i)))],
                 [3.4,7.5,8,4.6,.27],hair if i%2 else mix(hair,0x579bbc,.14),ACROSS,.92)


def horns(m, p, style, rim, ice=False):
    for s,_ in SIDES:
        if style=='stag':
            path = [p(-1,s*12,36),p(6,s*27,52),p(23,s*43,76),
                    p(39,s*51,90),p(56,s*52,103)]
            fluted(m,'Head',path,[10,8,6.1,3.6,.19],Coat('Horn', 0x4a3432),IVORY,n=14,steps=3)
            for i in (1,2,3):
                v = path[i]
                fluted(m,'Head',[v,v+V((-12,9*s,7)),v+V((-21,11*s,17)),
                                  v+V((-25+i*3,9*s,33))],[5.3,4.7,2.9,.19],
                       Coat('Horn', 0x754532),IVORY,n=11,steps=2)
            continue
        if style=='devil':
            path = [p(-6,s*13,35),p(-1,s*23,46),p(17,s*26,57),p(26,s*28,74),p(22,s*25,86)]
            base,tip = 0x372331,0xe69759
        elif style=='boneking':
            path = [p(7,s*16,36),p(15,s*28,50),p(21,s*31,65),p(16,s*32,80),p(8,s*30,94)]
            base,tip = 0x705045,IVORY
        else:
            path = [p(-2,s*21,31),p(-1,s*35,42),p(-5,s*42,57),p(-19,s*45,73),p(-36,s*41,82)]
            base,tip = (0x294c6c,0xd7ffff) if ice else (0x4a332d,0xf5d58b)
        fluted(m,'Head',path,[11,10,8,5,.21],Coat('Ice' if ice else 'Horn', base),tip,n=16,steps=3,rings=6)
        segment(m,'Head',path[0],path[1],[
            (.02,12,.53),(.24,13,1.13),(.29,12.4,.76),
            (.6,11.9,.91),(.68,12.4,1.21),(.77,11.9,.75)],
            rim,14)


def coronet(m, origin, plate, rim, glow, style):
    high = style=='boneking'
    head = 'Head'
    p = frame(origin)
    def slope(i,a,x,y,z,c,v):
        return x,y,z+2.5*sin(3*a)**2+.05*x,c,v
    loft(m,head,p,[(34,-3,27,26,.46),(35,-3,28,27,1.1),(38,-3,29,28,.87),
                   (40,-2,29,28,.65,plate),(43,-2,29,28,1.13),
                   (45,-1,29,27,1.),(46,-1,28,26,.72)],rim,56,.92,slope)
    for j in range(8):
        a = tau*j/8
        radial = V((-cos(a),-sin(a),0))
        foot = p(-2,0,41)+radial*26
        length = (40 if high else 34) - 13*(j%2) - 7*(j==4)
        q = frame(foot, UP.cross(radial), UP + radial*.27, radial)
        panel(m,head,q,[(-11,0),(-8,-5),(0,-10),(8,-5),(11,0),
                        (6,length*.48),(0,length),(-6,length*.48)],plate,rim,6,.23,2.9)
        if j%2==0:
            gem(m,head,lambda x,z,d:q(x,z+3.7,d+3.2),5,10,glow,rim)


def helm(m, h, plate, rim, glow, style, kind):
    """Nasal helm above a hinged, vented bevor. Both own an independent lip."""
    head,jaw = 'Head','Jaw'
    p = frame(h)
    ridge = mix(plate,STEEL_EDGE,.29)
    under = mix(plate,INK,.37)
    def brow(i,a,x,y,z,c,v):
        # Pinched frontal ridge and a low rear skirt in profile.
        rise = (1.-i/11)*(-4.8*abs(cos(a))+3.2*sin(a)**2 - max(0,x)*.13)
        x -= max(0,cos(a))**12 * (3.4 if i<6 else 2.3)
        return x,y,z+rise,c,v
    loft(m,head,p,[(-2,-3,20,17,.38),(13,-7,28.5,22,.51),
                   (22,-8,27.5,23.5,.68),(30,-7,26.5,23.5,.58),(39,-3,20,19,.57)],
         SHADOW,24,.91)
    loft(m,head,p,[
        (28,-5,28,25,.41,SHADOW),(28.8,-5,31.5,26.6,.68,under),
        (30,-5,32,27.1,1.12,rim),(32,-5,32,27.6,1.,rim),
        (33,-5,31.2,27.1,.68,under),(34,-4,30.2,27,.82),
        (41,-1,28.2,26,1.06),(48,1,25,23,1.16),
        (54,4,20,18,1.17),(58,7,15,13,1.01),
        (60,9,8,7,.88),(61,9,4,4,.76)],plate,48,.83,brow)
    def visor(i,a,x,y,z,c,v):
        z += (i/8)*(-3.2*cos(a)+3.4*sin(a)**2)-1.2*abs(cos(a))
        x -= max(0,cos(a))**9 * (4.7 if i>4 else 2)
        return x,y,z,c,v
    loft(m,jaw,p,[(-10,-13,15,13,.48),(-8,-13,19,16,.98,rim),
                   (-6,-13,20,18,.61,under),(-3,-12,22,20,.8),
                   (7,-12,24,22,.94),(14,-11,25,23,1.07),
                   (15,-11,25.7,23.7,1.21,ridge),(16,-11,25.9,23.9,.98,rim),
                   (17,-11,24,22,.72,under)],plate,32,.87,visor)
    for s,_ in SIDES:
        def at(u,v,d):
            y = 13.3+u
            z = 21.4+.28*u+v
            x = -8-27.9*(1.-(y/24.9)**2.2)**.47
            return p(x-.9*d-.55,(y+.6*d)*s,z)
        cut_eye(m,head,at,7.25,2.61,glow,s,False)
        # The temple sweeps into the ear guard. The bright edge breaks before
        # the eye, so the iris is the brightest point beneath the brow.
        q = side_frame(p(1,s*24.4,15),s)
        panel(m,head,q,[(-15,14),(-11,1),(-15,-15),(-8,-24),(11,-19),(24,-15),
                        (22,2),(16,12),(7,18)],plate,rim,11,.104,3.4)
        gem(m,head,lambda x,z,d:q(x+3,z+3,d+3.4),7.7,9.4,under,rim,3.2)
        m.oval(head,q(3,3,7.2),(2.8,1.7,2.8),ridge,n=9)
        for j in range(3):
            # Press the slot into the curvature of the bevor. Each cut is
            # angled so it stays visible from the gameplay camera.
            y = 9+4.55*j
            x = -12-24*(1.-(y/23)**2.3)**.44 - 4.6*(1-(y/23)**2.3)**4.6
            top = p(x-1.22,s*y,9.5+1.31*j)
            low = top+V((2.52,-1.3*s,-11.84+1.3*j))
            segment(m,jaw,top,low,[(0,1.13,.48),(.12,1.36,.5),(.87,1.3,.55),(1,.74,.79)],
                    SHADOW,8,.62)
        # The cheek guard returns under the ear. Taper the engraved quillon
        # into its lower edge and pick out the exposed ridge with bright steel.
        m.sweep(head,[q(-9,-13,1.7),q(-3,-10,3.7),q(8,-8,3.65),q(18,0,2.1)],
                [.21,1.2,1.11,.21],ridge,n=7,steps=2)
        m.sweep(head,[q(-7,-15,1.7),q(-3,-13,3.1),q(6,-12,3.34)],
                [.11,.71,.16],under,n=6,steps=2)
    lock(m,jaw,[p(-41,0,12),p(-41,0,7),p(-37.5,0,-2),p(-33,0,-9)],
         [1.5,2.8,2.2,.41],ridge,ACROSS,.72)
    lock(m,head,[p(-40,0,12),p(-39,0,23),p(-39.5,0,29),p(-33,0,40),
                 p(-23,0,51),p(-9,0,58),p(9,0,62),p(25,0,53)],
         [1.3,3.7,5.2,4.9,3.6,3.5,3.1,.22],rim,ACROSS,.68)
    if style=='horns':
        horns(m,p,style,rim,kind in ('ice','keeper'))
        for s,_ in SIDES:
            stroke(m,head,p(-26,16*s,35),p(-9,28*s,52),p(20,17*s,50),
                   4.8,plate,ridge,ACROSS*s,bend=.74,leaf=True)
    elif style=='crown':
        coronet(m,h,plate,rim,glow,style)
    else:
        for s,_ in SIDES:
            base = p(4,s*23,36)
            for i in range(3):
                a = base+V((3*i,0,-i*5))
                stroke(m,head,a,a+V((18,s*8,11-i*3)),a+V((34+i*3,s*10,25-i*7)),
                       7-i,plate,ridge,ACROSS*s,leaf=True,bend=.7)
        top = p(5,0,55)
        for i in range(3):
            stroke(m,head,top+UP*i*4,p(13,0,71),p(33+i*5,0,75-6*i),
                   7,plate,rim,ACROSS,leaf=True,bend=.79)


def cowl(m, h, cloth, rim, glow):
    """Folded hood around a recessed veil, with a high brocaded peak."""
    p = frame(h)
    head = 'Head'
    dark, lit = mix(cloth,INK,.37), mix(cloth,IVORY,.23)
    loft(m,head,p,[(-10,-7,15,12,.38),(-2,-8,20,16,.4),
                   (13,-8,25,20,.43),(22,-8,25,21,.45),(34,-5,23,21,.36),
                   (43,0,18,18,.41)],SHADOW,28,.87)
    # Fold the front opening back along the temple, revealing the eyes
    # under a deep peak. The rolled facing continues past the cheek.
    sections = [
        (-14,1,34,26,.68,.53),(-7,1,35,30,.81,.76),
        (2,0,34,31,.89,.95),(12,-2,35,31,1.07,.84),
        (21,-3,35,31,1.23,.99),(30,-4,36,29,1.03,1.06),
        (35,-5,37,29,.5,.99),(38,-5,37,29,.04,.97),
        (40,-4,36,28,.01,1.2),(45,-1,32,26,.01,1.15),
        (51,5,28,22,.01,1.),(55,12,23,17,.01,.97),
        (58,19,16,12,.01,.84),(59,24,11,7,.01,.81)]
    count = 32
    edge = []
    start = len(m.coords)
    for i,(z,cx,length,width,gap,value) in enumerate(sections):
        row = len(m.coords)
        for j in range(count+1):
            a = gap+(tau-2*gap)*j/count
            d = 1.8*sin(6*a-z*.062)+1.2*cos(4*a+z*.071)
            x = cx-(length+d)*cos(a)
            y = -(width+d)*sin(a)
            height = z+2*cos(a*3+.06*z) - (3*cos(a) if i<=6 else 0)
            m.vertex(p(x,y,height),cloth,head,value*(1+.1*d))
        if i<8:
            edge.append(m.coords[row])
        if i:
            m.band(row-count-1,count+1)
    m.faces.append(tuple(reversed(range(start,start+count+1))))
    m.faces.append(tuple(range(row,row+count+1)))
    for s,_ in SIDES:
        path = [V((q.x,s*abs(q.y),q.z)) for q in edge]
        lock(m,head,path,[2.1,4.4,5.6,4.75,4.25,5.,5.75,4.2],lit,ACROSS,.96)
        m.sweep(head,[q+V((-2.2,3*s,1.7)) for q in path],
                [.36,1.,1.4,1.2,1.2,1.4,1.5,1.],rim,n=8,steps=2)
        def at(u,v,d):
            y = 11.3+u
            return p(-8-26*(1-(y/21)**2.1)**.47-d-.89,(y+.4*d)*s,19.7+.23*u+v)
        cut_eye(m,head,at,5.9,3.18,glow,s,False)
        stroke(m,head,p(-18,21*s,43),p(6,30*s,51),p(36,8*s,52),
               8.7,cloth,lit,ACROSS*s,bend=.52)
        stroke(m,head,p(-10,26*s,20),p(12,36*s,2),p(30,21*s,-11),
               12,dark,lit,ACROSS*s,bend=.69)
        q = side_frame(p(-10,33*s,27),s)
        gem(m,head,q,4.8,9.2,cloth,rim,5)
    lock(m,head,[p(8,0,48),p(22,0,52),p(34,0,53),p(48,0,50),p(59,0,42)],
         [13,14,10,5,.28],cloth)
    loft(m,'Jaw',p,[(-14,-8,18,15,.46),(-7,-11,20,19,.67),(-2,-11,21,19,.86),
                      (6,-10,24,21,.91),(10,-10,25,20,.98),(13,-10,23,18,1.1)],
         dark,24,.85,lambda i,a,x,y,z,c,v:(x,y,z-3*sin(a)**2+2*cos(a),c,v))


def plumage(m, p, skin, cloth, rim, glow, style):
    """Sea crests, funerary veils and pinions share a center parting."""
    sea = style=='fin'
    veil = style=='veil'
    wing = style=='crest'
    hair = mix(cloth, INK,.38)
    edge = mix(cloth,IVORY,.47)
    if sea or wing:
        edge = rim
    head = 'Head'
    loft(m,head,p,[(26,9,16,18,.6),(32,4,23,22,.85),(37,0,25,22,1.),
                   (43,1,23,21,1.14),(49,5,18,16,.91),(51,10,12,8,.64)],
         hair,24,.9)
    for s,_ in SIDES:
        if not veil:
            ear(m,p,s,skin,rim,pointed=sea,hoop=wing)
        # A shaped fringe at the temple, tapering in front of the ear.
        stroke(m,head,p(-19,s,36),p(-18,26*s,47),p(1,23*s,17),10,
               cloth,edge,ACROSS*s,bend=.88)
        for j in range(5):
            a = p(-10+5*j,s*(15-j*1.35),35-4*j)
            length = 24+j*8 if veil else 43+4*j
            end = a+V((length,4*s,(-47-3*j if veil else 29-8*j)))
            mid = a+V((20,19*s,15-j*2))
            lock(m,head,[a,a.lerp(mid,.66),mid.lerp(end,.18),
                         mid.lerp(end,.68),end],[5,8,8,5,.21],cloth if j%2==0 else hair,UP,.89)
            stroke(m,head,a+V((0,3*s,1)),mid+V((0,s*5,6)),
                   end+V((2,0,2)),6.7,cloth,edge,ACROSS*s,bend=.63,leaf=not veil)
        if veil:
            for j in range(2):
                a = p(-9+j*8,19*s,32)
                stroke(m,head,a,p(-16+j*11,s*32,2),p(6+j*9,s*26,-27-j*11),
                       9,Textile('CutVelvet', cloth),Textile('Braid', edge),ACROSS*s,bend=1.)
        if sea:
            for j in range(3):
                a = p(-10+1.5*j,17*s,16-4*j)
                stroke(m,head,a,a+V((7,6*s,3)),a+V((15,4*s,0)),2.5,
                       skin,edge,ACROSS*s,bend=.62,leaf=True)
        q = side_frame(p(-8,22.6*s,35),s)
        gem(m,head,q,5,6.6,glow,rim,4)
    for j in range(3 if veil else 5):
        a = p(-20+7*j,0,36-j*.8)
        length = 8 if veil else 28-j*3
        stroke(m,head,a,a+V((1,0,length+9)),a+V((35,0,length+6)),
               10,cloth,edge,ACROSS,leaf=not veil,bend=.83)
    if sea or wing:
        q = frame(p(-26,0,32),-ACROSS,UP,FRONT)
        gem(m,head,q,6.3,9.5,glow,rim,5)


def shroud(m, p, skin, cloth, rim, style):
    """Ragged hair, frost locks and remnants of the dead guard's hood."""
    head = 'Head'
    if style in ('rot','stag'):
        for s,_ in SIDES:
            for j in range(6):
                a = p(-11+j*5,s*(14-j),29-j*.8)
                b = a+V((10,13*s,15))
                c = a+V((30+1.7*j,13*s,-21-j*5.8))
                stroke(m,head,a,b,c,11,cloth,mix(cloth,IVORY,.34),ACROSS*s,bend=.88)
                lock(m,head,[a,a.lerp(b,.78),b.lerp(c,.38),b.lerp(c,.77),c],
                     [4,7,6,4,.21],mix(cloth,INK,.31),UP,.86)
        for j in range(3):
            a = p(-15+10*j,0,30)
            lock(m,head,[a,a+UP*14,a+V((13,0,21)),a+V((30,0,17-j*8)),a+V((44,0,-7-j*11))],
                 [6,12,11,6,.23],cloth)
    if style=='stag':
        # The long skull has a sunken nose and little light beneath the orbit.
        for s,_ in SIDES:
            lock(m,head,[p(-38,s,4),p(-43,3*s,1),p(-46,3*s,-3),p(-46,2*s,-5)],
                 [.3,2.4,2.1,.64],SHADOW,ACROSS,.92)
    if style in ('boneking','skull'):
        for s,_ in SIDES:
            m.sweep(head,[p(1,20.3*s,29),p(6,19.9*s,30),p(7,19.7*s,25),p(13,17.1*s,22)],
                    [.09,.64,.52,.12],mix(skin,INK,.63),n=6,steps=1)
            if style=='boneking':
                for j in range(3):
                    a = p(2+7*j,s*(16-2*j),32)
                    stroke(m,head,a,a+V((7,s*12,-22)),a+V((14,11*s,-48-j*4)),
                           9,cloth,rim,ACROSS*s,bend=.84)
