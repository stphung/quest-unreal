"""Fins, sucker cups, reef plating and carved jaws of the coast.

Flexible relief samples the same adjacent moving sections as the skin.
Hard plates and teeth follow the local bone. Centimetres, facing -X.
"""
from math import cos, sin, pi, tau, exp
from .skin import ACROSS, FRONT, UP, IVORY, INK, V, SIDES, blend
from .bloom import curve, quilt, satin, tint
from .gouache import fluted, glass_eye, hue, scale, stroke


def binding(keys, t):
    if isinstance(keys, str):
        return keys
    t = max(0., min(t, len(keys)-1.))
    i = min(int(t), len(keys)-2)
    return keys[i] if keys[i] == keys[i+1] else blend(keys[i], keys[i+1], round(t-i,4))


class Spine:
    """A local elliptical section shared by skin, lateral line and plates."""

    def __init__(self, keys, path, spans):
        self.path = list(map(V, path))
        self.radii = [V(r if isinstance(r,tuple) else (r,r)) for r in spans]
        self.keys = keys

    def section(self, t):
        t = max(0., min(t, len(self.path)-1.))
        axis = (curve(self.path,t+.015)-curve(self.path,t-.015)).normalized()
        y = axis.cross(ACROSS).normalized()
        x = y.cross(axis)
        r = curve(self.radii,t)
        return curve(self.path,t), x*max(.24,r.x), y*max(.24,r.y), binding(self.keys,t)

    @staticmethod
    def surface(section, angle, lift=0.):
        origin,x,y,bind = section
        offset = x*cos(angle)+y*sin(angle)
        return origin + offset + offset.normalized()*lift, bind

    def skin(self, m, paint, n=36, steps=6):
        start = len(m.coords)
        for i in range((len(self.path)-1)*steps+1):
            t = i / steps
            sec = self.section(t)
            for j in range(n):
                a = tau * j / n
                dye, relief, light = paint(t, a)
                pt, weight = self.surface(sec, a, relief)
                m.vertex(pt, dye, weight, light)
            if i:
                m.band(len(m.coords)-n*2, n)
        m.faces.append(tuple(reversed(range(start, start+n))))
        m.faces.append(tuple(range(len(m.coords)-n, len(m.coords))))


def wing(m, colors, s, side, ray):
    """Rays have a wide pleated wing, sharks a short swept pectoral.
    A single closed profile folds back to form the lighter underside.
    """
    skin, dark, pale, lip, _ = colors
    fin, fan = 'Fin'+side, 'Fan'+side
    start, mid, _ = m.bones[fin]
    end = m.bones[fan][1]
    # Trailing edge swells behind the root. The leading hem and root
    # stay thick and the folds thin toward the turned tip of the fin.
    if ray:
        line = [start + V((25,-s*6,8)), start.lerp(mid,.5) + V((25,0,-13)),
                mid + V((11,0,-2)), mid.lerp(end,.57) + V((8,s*5,3)), end]
        chord = [72., 73., 55., 27., 1.2]
        depth = [16., 10., 6.7, 4., .61]
        n, steps = 88, 50
    else:
        line = [start, start.lerp(mid,.5) + V((-6,0,-4)), mid,
                mid.lerp(end,.55) + V((0,s*3,-9)), end]
        chord = [21., 28., 25., 12., 1.]
        depth = [12., 9., 6., 2.8, .4]
        n, steps = 48, 24
    first = len(m.coords)
    for i in range(steps+1):
        u = i / steps
        p = curve(line,4*u)
        width, thick = curve(chord,4*u), curve(depth,4*u)
        weight = binding([fin,fin,fan,fan], u*3.)
        for j in range(n):
            a = -s*tau*j/n
            v = .5+.5*cos(a)
            ribs = (v+.13*sin(pi*u)*v*(1.-v))*(10 if ray else 7)
            pleat = max(0., cos(tau*ribs))**4
            scallop = (.5+.5*cos(tau*5.*u)) * v**6
            camber = sin(u*pi) * sin(v*pi)
            shift = -.23 * scallop + .09 * sin(v*tau)
            delta = V(((v*2.-1.+shift)*width,0.,
                       thick*sin(a)*(1.26-.51*v+.071*pleat)
                       + camber*((13. if ray else 6.) + 1.66*cos(ribs*tau))))
            ridge = .17*pleat + .21*(1.-v)**4
            dye = tint(dark,skin,.16+.47*u+.29*camber)
            dye = tint(dye,lip,ridge+.38*sin(pi*v)**.71)
            if sin(a)<0:
                dye = tint(dye,pale,.12+.29*(1.-v)*camber)
            if ray:
                band = abs(u-.50-.16*cos(pi*v)-.034*sin(3*pi*v))
                dye = tint(dye,0x81bcd4,.59*exp(-((band-.08)/.046)**2))
                dye = tint(dye,0x382760,.82*exp(-((band-.016)/.031)**2))
                spot = (.5+.5*cos(10*pi*v))**6 * exp(-((band-.13)/.026)**2)
                dye = tint(dye,0xabffe7,spot)
            if ray:
                dye = tint(dye,dark,.48*exp(-((v-.057)/.017)**2))
                dye = tint(dye,pale,.42*exp(-((v-.089)/.012)**2)+.28*v**6)
            dye = tint(dye,pale,.97*(1.-v)**50+.43*v**26+.42*u**7)
            m.vertex(p+delta, satin(dye,.69), weight, .88+.14*pleat+.12*sin(a)+.21*u)
        if i:
            m.band(len(m.coords)-2*n, n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(len(m.coords)-n,len(m.coords))))


def flank(m, colors, binds, path, spans, ray=False):
    skin,dark,pale,lip,glow = colors
    back = Spine(binds, path, spans)
    def wash(t,a):
        height = sin(a)
        stripe = .055*sin(6.7*t+3.1*height) + .07*sin(2.75*t)
        cuts = (.5+.5*cos(8.71*t+3.8*height))**3
        tinting = tint(dark,skin,.86-.63*height+.22*cuts)
        tinting = tint(tinting,lip,.31*cuts+.29*exp(-((height-stripe-.31)/.08)**2))
        if height < stripe-.23:
            tinting = tint(tinting,pale,.39+.43*(-height))
        return satin(tinting,.67), .48*cuts, .96+.17*height+.08*cos(a*13.+t)
    back.skin(m,wash,n=48,steps=8)
    for s,side in SIDES:
        wing(m,colors,s,side,ray)
        # A line of opalescent scutes follows the undulating tail.
        for i in range(11):
            t = .16 + .49*i
            base = .33 + .083*sin(.951*i)
            def vane(u,v):
                k = (v-.5)*2.
                shift = .66*u-.17 if ray else .84*u-.184-.21*abs(k)*u
                row = back.section(t+shift*(.94-.028*i))
                edge = .323 if ray else .193
                angle = base + k*edge*(.076+sin(pi*(.04+.96*u))**.83)*(1.14-.43*u)
                lift = (.39+2.5*sin(u*pi)**.71)*(1.-.77*abs(k))*(1.-.062*i)
                pos,w = back.surface(row,angle if s>0 else pi-angle,lift)
                dye = tint(skin,lip,.07+.32*u+.19*cos(4.*k))
                dye = tint(dye,pale, .48*abs(k)**6+.74*u**5)
                return pos,satin(dye,.59),w,.76+.23*u+.24*(1.-abs(k))
            quilt(m,6,6,vane,s<0)
            if ray:
                def shield(u,v):
                    k = 2.*v-1.
                    a = .837 + k*.37*(.22+sin(pi*u)**.66)
                    row = back.section(t+.05+.61*u-.14*abs(k))
                    pos,w = back.surface(row,a if s>0 else pi-a,(.54+1.9*sin(pi*u))*(1.-.47*abs(k)))
                    dye = tint(dark,skin,.42+.51*u+.23*cos(6.*k))
                    dye = tint(dye,lip,.66*u**6+.51*(1.-abs(k))**5)
                    return pos,satin(dye,.7),w,.8+.3*u
                quilt(m,6,6,shield,s<0)
            if i%2==0:
                sec = back.section(t+.24)
                a = base+(.19 if ray else .05)
                p,w = back.surface(sec,a if s>0 else pi-a,1.83-.106*i)
                code = hue(glow) if ray else tint(lip,pale,.64)
                m.oval(w,p,(3.34-.16*i,1.83,1.94-.07*i),(code,.61,0.,.26),.24,11)
    return back


def velvet(m, colors, binds, path):
    skin,dark,pale,lip,_ = colors
    spans = [(39,20),(51,25),(43,22),(29,16),(15,11),(8,6),(4,4)]
    flank(m,colors,binds,path,spans,True)
    body = Spine('Head',[(-45,0,98),(-74,0,102),(-102,0,103),(-125,0,99),(-144,0,95)],
                 [(36,19),(48,22),(43,17),(30,11),(7,3)])
    def head(t,a):
        up = -sin(a)
        mask = (.55+.45*cos(8*a+t*1.93))**3
        dye = tint(dark,skin,.64+.29*up+.37*mask)
        return satin(tint(dye,lip,.28*mask)), .86*mask, .83+.26*up
    body.skin(m,head,n=48)
    m.sweep('Chin',[(-55,0,90),(-78,0,82),(-105,0,80),(-128,0,87)],
            [(31,9),(39,9),(28,8),(12,3)],satin(pale),26,5)
    m.sweep('Head',[(-72,0,92),(-93,0,86),(-111,0,86),(-134,0,90)],
            [(12,2),(31,4),(27,4),(5,1)],dark,24,5)
    for s,_ in SIDES:
        n = ACROSS*s
        def p(x,y,z):
            return V((x,y*s,z))
        # Two inward-curled cephalic lobes frame a recessed mouth.
        fluted(m,'Head',[p(-103,29,100),p(-129,45,100),p(-153,47,118),p(-165,34,139)],
               [10.,10.9,6.8,.42],0x23476d,0xa2ffdd,n=22,steps=6,rings=6)
        for j in range(3):
            stroke(m,'Head',p(-110-j*9,38+j*5,99+j*2),p(-139-j*6,59-j*2,96+j*7),
                   p(-159-j*3,43-j*5,126+j*5),5.3-j*.72,dark,pale,n,bend=.63,leaf=True,n=12)
        stroke(m,'Head',p(-107,34,105),p(-145,55,106),p(-157,44,129),6.7,skin,lip,n,leaf=True)
        glass_eye(m,'Head',p(-94,42,105),s,0x7bffe3,1.09,angle=.3)
        scale(m,'Head',p(-114,36,106),p(-52,43,134),n+UP*.29,10.8,skin,pale,ridge=4.1,rows=12)
        stroke(m,'Head',p(-112,35,109),p(-82,56,124),p(-49,37,130),6.7,
               dark,lip,n,leaf=True,n=14)
        for j in range(3):
            x = -82+9*j
            stroke(m,'Head',p(x,41,118-j),p(x+1,52,101),p(x+11,37,87),4.8,
                   dark,lip,n,n=10)
        for j in range(4):
            scale(m,'Head',p(-131+9*j,7+5*j,107+j*3.2),p(-80+8*j,13+5*j,125-j*.44),
                  UP+n*.31,7.2,skin,lip,ridge=5.,rows=9)
            m.oval('Head',p(-111+10*j,18+j*2,115+j*2.2),(3.6,2.1,1.96),
                   (0x90dedc,.61,0.,.34),.21,12)
        stroke(m,'Chin',p(-130,13,87),p(-105,43,72),p(-69,36,84),3.6,skin,pale,n,n=12)
        stroke(m,binds[-1],p(146,2,103),p(170,14,121),p(202,12,141),6.,skin,pale,n,leaf=True)
    fluted(m,binds[-1],[path[-2],path[-1],(209,5,126),(236,0,123)],
           [6.8,4.9,3.3,.19],skin,pale,n=17,rings=5)
    scale(m,'Head',(-136,0,107),(-46,0,124),UP,16.1,dark,lip,ridge=9.3,rows=15)
    stroke(m,'Head',(-127,0,111),(-94,0,129),(-57,0,128),4.2,skin,pale,UP,leaf=True,n=14)


def cup(m, center, normal, tangent, weight, radius, dark, rim):
    """Fleshy annulus with a rolled lip and a recessed open throat."""
    y = normal.cross(tangent).normalized()
    x = y.cross(normal)
    rings = [(1.,-.46,dark), (1.,.09,tint(dark,rim,.54)), (.82,.39,rim),
             (.56,.31,tint(rim,IVORY,.46)), (.41,.17,dark), (.28,-.27,INK)]
    sides = 11
    for i, (r, z, dye) in enumerate(rings):
        a = len(m.coords)
        for j in range(sides):
            t = tau*j/sides
            ring = (x*cos(t)*1.09+y*sin(t)) * r
            m.vertex(center+(ring+normal*z)*radius, satin(dye,.62), weight, .89+.19*cos(t))
        if i:
            m.band(a-sides,sides)
    m.faces.append(tuple(range(a,a+sides)))


def tentacle(m, colors, keys, path, s, arm):
    skin,dark,pale,accent,_ = colors
    spans = [21.7,19.1,15.6,12.9,10.5,6.5,.73]
    if arm in (1,2):
        spans[3:5] = [11.3,9.4]
    limb = Spine(keys,path,spans)
    # The lateral stripe rolls inward, following the curl of the tip.
    def curl(t):
        return .48*sin(.84*t+arm*.83)-.26
    def flesh(t,a):
        front = s*cos(a-s*curl(t))
        pleat = .56*cos(9.*a-1.7*t)+.32*cos(13.*a+t)
        ripple = .16*cos(16.*t+.74*sin(3.*a)) + .12*cos(12.*t+.47*pleat)
        dye = tint(dark, skin if arm%2==0 else accent,.68+.26*cos(2.*a+1.71*t))
        dye = tint(dye,accent,.36+.25*cos(5.*a-t)+.09*t)
        dye = tint(dye,dark,.78*exp(-((front-.57)/.094)**2))
        dye = tint(dye,pale,.63*max(0.,front)**5+.24*exp(-((front-.71)/.081)**2))
        roll = (.69*pleat+.62*ripple)*(1.-t/6.)
        return satin(dye,.69), roll, .86+.12*pleat+.16*ripple+.18*sin(a)
    limb.skin(m,flesh,n=32,steps=7)
    for j in range(13):
        t = 1.08+j*.36+.052*sin(j*1.7)
        sec = limb.section(t)
        a = (pi if s<0 else 0.)+s*(curl(t)+.273*(-1)**j)
        center,w = limb.surface(sec,a,.27)
        normal = (center-sec[0]).normalized()
        tangent = (curve(limb.path,t+.03)-curve(limb.path,t-.03)).normalized()
        cup(m,center,normal,tangent,w,sec[1].length*.311,dark,tint(pale,IVORY,.31))
    # Knuckles run up the outside, out of the sucker bed. Form each
    # from its own rings so the ridges flex with the six arm joints.
    for j in range(6):
        def rib(u,v):
            t = .62+j*.71+u*.89
            across = v*2.-1.
            a = (pi if s<0 else 0.)+s*(curl(t)+1.24+across*.26*(.12+sin(pi*u)))
            height = (1.-t/6.)*(.28+3.2*sin(pi*u)*cos(across*1.46))
            point,w = limb.surface(limb.section(t),a,height)
            return point,satin(tint(dark,accent,.38+.51*u)),w,.74+.34*u+.23*(1.-abs(across))
        quilt(m,5,4,rib,s<0)


def mantle(m, colors, kind):
    skin,dark,pale,accent,light = colors
    crown = kind=='mother'
    lake = kind=='lake'
    path = [(1,0,59),(-12,0,96),(11,0,137),(49,0,165),(89,0,188),(105,0,202)]
    hood = Spine(['Body','Head','Hood','Hood','Hood','Hood'],path,
                 [(38,37),(60,66),(73,68),(54,51),(23,23),(2.,3.)])
    def velvet_skin(t,a):
        ribs = .65*cos(11.*a+.52*t)+.27*cos(7.*a-.37*t)
        crease = (.5+.5*cos(5.1*t+2.33*sin(4.*a)))**4
        wash = .64+.22*sin(3.*a-.74*t)+.17*cos(7.*a+.17*t)
        dye = tint(dark,skin,wash)
        dye = tint(dye,accent,.051*t+.17*ribs)
        dye = tint(dye,dark,.4*crease)
        return satin(dye,.7), (1.37*ribs-1.21*crease)*(1.-.12*t), .97+.17*ribs+.14*sin(a)
    hood.skin(m,velvet_skin,n=66,steps=10)
    # Sculpted fluting converges into the hood. The foremost ridge is
    # interrupted below each eye to leave a clean band of dark sclera.
    for i in range(-5,6):
        angle = pi*.5+i*.339
        def fluting(u,v):
            # Sweep each raised rib back along the curved mantle.
            k = v*2.-1.
            start = 1.14+.145*abs(i)
            t = start+u*(4.83-start)-.103*k*k
            a = angle+.19*k*(.14+sin(pi*u)**.57)-.013*i*sin(pi*u)
            ridge = (3.94+1.12*cos(i*2.2))*(1.-.76*abs(k))*(.35+sin(pi*u)**.63)
            pt,w = hood.surface(hood.section(t),a,ridge)
            mark = .66*max(0.,cos(2.*pi*k))**6+.44*abs(k)**7
            dye = tint(skin,accent,.38+.46*u+.19*cos(k*pi*3.))
            dye = tint(dye,pale,mark*(.46+.17*cos(i*4.1)))
            return pt,satin(dye,.65),w,.68+.48*u+.17*(1.-abs(k))
        quilt(m,18,10,fluting)
    m.oval('Head',(-42,0,80),(34,47,31),satin(dark,.77),.15,26)
    # Two interlocking mandibles give the front a single hooked beak.
    fluted(m,'Head',[(-58,0,99),(-81,0,90),(-92,0,79),(-91,0,57)],
           [(24,15),(17,13),(8,8),.52],0x985434,IVORY,n=24,steps=5,rings=3)
    fluted(m,'Head',[(-50,0,64),(-68,0,59),(-80,0,69)],
           [(19,13),(13,8),.45],0x5c3c44,0xc58957,n=19,steps=5)
    for s,_ in SIDES:
        n = ACROSS*s
        def p(x,y,z):
            return V((x,y*s,z))
        # Cheek plates wrap toward the mouth under a broad orbital ridge.
        stroke(m,'Head',p(-63,22,104),p(-84,18,98),p(-95,8,70),5.8,
               0x9e4838,IVORY,n,leaf=True,n=11)
        glass_eye(m,'Head',p(-50,51,113),s,light,1.39,angle=.31)
        for j in range(3):
            stroke(m,'Head',p(-66+3*j,32,98-3*j),p(-43+5*j,62,88-3*j),
                   p(-5+8*j,62,108-6*j),6.3,dark,pale if j==0 else accent,n,n=10)
        scale(m,'Head',p(-66,31,112),p(-3,67,158),n+UP*.28,14.,dark,accent,ridge=6.1,rows=12)
        stroke(m,'Head',p(-66,42,115),p(-36,73,139),p(-5,67,154),
               8.4,skin,pale,n,leaf=True,n=14)
        for j in range(4):
            point = p(-55+j*6,53+j*3,134+5*j)
            m.oval('Head',point,(2.4,1.7,1.36),satin(pale),.51,12)
        stroke(m,'Head',p(-57,45,127),p(-35,63,152),p(3,60,181),
               13.,skin,accent,n,bend=.67,n=14)
        # The crown grows from the mantle. Carved rays share a broad
        # base but diverge into thin, separately silhouetted fins.
        for j in range(4 if lake else 3):
            end = p(101+8*j,61+4*j,(208 if lake else 240)-j*(16 if lake else 21))
            root = p(-11+9*j,37+7*j,167-7*j)
            bend = p(26+j*8,78,(231 if lake else 223)-23*j)
            stroke(m,'Hood',root,bend,end,16.-1.4*j,skin,pale if j==0 else accent,
                   n,leaf=True,bend=.49,n=17)
            stroke(m,'Hood',root+n,bend+n*13.,end,3.5,dark,pale,n,leaf=True,n=14)
        if lake:
            for j in range(3):
                stroke(m,'Hood',p(0,37,169-j*9),p(16,64,153-j*14),p(54+j*8,96,134-j*17),
                       11.,dark,pale,n,leaf=True,n=11)
        # Clusters of pinprick photophores, recessed into the side.
        for j in range(6):
            t = 1.89+j*.39
            angle = .04+.11*sin(j*.73)
            sec = hood.section(t)
            point,w = hood.surface(sec,angle if s>0 else pi-angle,2.64)
            r = 4.9-.36*j
            m.oval(w,point,(r*1.44,3.8,r),dark,.43,14)
            m.oval(w,point+n*2.1,(r,2.5,.71*r),(hue(light),.53,0.,.44),.43,14)
            if crown and j%2==0:
                fluted(m,w,[point,point+p(7,14,26),point+p(29,18,55-j*3)],
                       [9.,6.,.42],0x794738,0xffdb82,n=16,steps=5)
        for i in range(4):
            stroke(m,'Hood',p(1+9*i,60,133),p(11+12*i,78,123),p(33+14*i,56,97+10*i),
                   7.7,skin,accent,n,n=11)


def haunch(m, colors):
    skin,dark,pale,accent,_ = colors
    m.oval('Body',(31,0,47),(85,56,44),satin(skin),.05,38)
    for s,_ in SIDES:
        path = [(74,s*16,55),(101,47*s,34),(67,68*s,22),(1,70*s,20),(-34,53*s,41)]
        curl = Spine('Body',path,[22.,26.,20.,14.,1.])
        def hide(t,a):
            dye = tint(dark,skin,.42+.31*cos(a*4.+t))
            dye = tint(dye,accent,.39*max(0.,cos(8.*a+t))**6)
            return satin(dye), .83*cos(a*6.), .83+.26*cos(3.*a-t)
        curl.skin(m,hide,n=32,steps=7)
        # Wrap the visible arch of the coil. The outside arm sweeps back
        # towards the camera, so each scale follows the current tangent.
        for i in range(10):
            for j in (-1,0,1):
                def heel(u,v):
                    k = v*2.-1.
                    t = 1.19+.241*i+.32*u-.067*(j%2)-.094*k*k*u
                    a = -.367+j*.61+k*.38*(.26+sin(pi*u)**.66)
                    pos,w = curl.surface(curl.section(t),a if s>0 else pi-a,
                                         (.52+1.71*sin(pi*u))*(1.-.47*k*k))
                    dye = tint(dark,skin,.36+.22*u+.17*cos(4.*k)+.15*cos(.87*i))
                    dye = tint(dye,accent,.38*u**4+.16*abs(k)**5)
                    return pos,satin(dye,.66),w,.78+.31*u
                quilt(m,3,4,heel,s<0)
        for i in range(5):
            start = V((96-23*i,s*53,43))
            fluted(m,'Body',[start,start+V((17,s*16,24)),start+V((31,s*14,34))],
                   [10.,5.,.27],0x7b5437,pale,n=14,rings=3)
    for j in range(6):
        start = V((18.+11.*j,0.,76.-j*1.6))
        scale(m,'Body',start,start+V((42.,0.,17.)),UP,24.-j,skin,accent,ridge=7.,rows=7)


def neck(m, colors, keys, points, tag):
    skin,dark,pale,accent,_ = colors
    breast = tint(pale,0xfbd791,.31)
    base = {'':skin, 'Reef':0x256172, 'Foam':0x318875}[tag]
    back = Spine(keys,points,[32.,29.,25.,21.,19.])
    def hide(t,a):
        dye = tint(dark,base,.58+.18*sin(3.*a)+.15*cos(4.*a+t*1.7))
        if sin(a)>.79:
            dye = tint(0x533244,breast,.45)
        return satin(dye,.79), .29*sin(13.*a), .84
    back.skin(m,hide,n=34,steps=6)
    for i in range(13):
        t = (i+.43)/13.*4.
        def bib(u,v):
            k = 2.*v-1.
            row = back.section(t+.316*(u-.51+.19*k*k))
            pt,w = back.surface(row,pi*.5+.739*k,.6+1.55*sin(pi*u)**.72)
            dye = tint(0x93603e,breast,.46+.31*cos(k*2.)+.091*sin(i*1.43))
            return pt,satin(dye,.62),w,.66+.28*u+.19*sin(u*pi)
        quilt(m,4,8,bib)
        # Taper each point into the next row, with the inner rows shorter
        # where the curve compresses. Keep both bone weights at every seam.
        for j in range(-4,5):
            a = -pi*.5+j*.539
            inner = abs(j)
            speck = (i+inner*3)%7
            hue0 = tint(base,accent,.23+.18*cos(1.6*i+2.7*j))
            if inner==4 and speck in (1,2):
                hue0 = tint(hue0,pale,.46)
            def shield(u,v):
                k = v*2.-1.
                row = back.section(t+.327*(u-.64+.29*(j%2)+.46*k*k*(1.-u)**2))
                angle = a+k*.318*(.48+.57*sin(pi*u)**.57)
                rise = (.55+1.71*(1.-u)+1.19*sin(u*pi))*(1.-.74*k*k)
                pt,w = back.surface(row,angle,rise)
                dye = tint(hue0,accent,.51*(1.-abs(k))**4)
                dye = tint(dye,breast if inner==4 else 0x79ddbf,.33*(1.-u)**5)
                return pt,satin(dye,.65),w,.52+.59*(1.-u)+.22*(1.-abs(k))
            quilt(m,3,4,shield)
    for i in range(4):
        row = back.section(.42+.88*i)
        origin,anchor = back.surface(row,-pi*.5,-5.)
        reach = V((37.,0.,25.))*(.64 if tag=='Reef' else .94)
        fluted(m,anchor,[origin,origin+reach*.57+UP*3.,origin+reach],[9.5,6.1,.3],
               0x755038,pale,n=15,rings=4)
        for s,_ in SIDES:
            root = origin+ACROSS*s*7.
            stroke(m,anchor,root,root+reach*.32+ACROSS*s*13.,root+reach*.76+ACROSS*s*7.,
                   7.3,base,accent,ACROSS*s,leaf=True,n=8)


def muzzle(m, bone, h, sections, top, bottom, edge):
    """Draw the jaw from the hinge to the nose with a shallow lip plane."""
    rings = list(map(V,sections))
    n = 32
    first = len(m.coords)
    for i in range((len(rings)-1)*4+1):
        x, width, lo, hi = curve(rings,i*.25)
        start = len(m.coords)
        for j in range(n):
            a = j*tau/n
            level = (.5-.5*sin(a))**1.18
            y = width*cos(a)*(1.-.22*level**3)
            z = lo+(hi-lo)*level
            if bone.endswith('Chin'):
                dye = tint(bottom,top,max(0.,(level-.61)*2.77))
                if .12<level<.24:
                    dye = tint(dye,edge,.29)
            else:
                dye = tint(bottom,top,level*1.73)
                if .08<level<.24:
                    dye = tint(dye,edge,.66)
            m.vertex(h+V((x,y,z)),satin(dye,.66),bone,.71+.44*level+.064*cos(5.*a+.17*x))
        if i:
            m.band(start-n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(start,start+n)))


def maw(m, colors, h, tag):
    skin,dark,pale,accent,light = colors
    head,chin = tag+'Head',tag+'Chin'
    crest = {'':0x6cd7ad,'Reef':0x5fa29e,'Foam':0x92e5ce}[tag]
    skin = {'':skin,'Reef':0x255370,'Foam':0x30796c}[tag]
    brow = {'':pale,'Reef':0x77bbad,'Foam':0xb5e2bc}[tag]
    def p(x,y,z):
        return h+V((x,y,z))
    muzzle(m,head,h,[(17,15,-9,12),(5,24,-11,22),(-11,31,-8,26),(-26,30,-6,21),
                     (-39,25,-5,17),(-50,20,-5,10),(-58,16,-5,12),(-63,5,-3,7)],
           skin,dark,accent)
    muzzle(m,chin,h,[(1,13,-14,-4),(-12,23,-20,-7),(-34,22,-24,-12),(-51,16,-20,-11),(-59,6,-16,-11)],
           0x462632,0xb9844b,0x85452f)
    m.oval(head,p(-32,0,-5),(26,23,3.2),0x341324,.03,23)
    m.oval(chin,p(-34,0,-12),(22,21,3.4),0x902f43,-.025,21)
    for s,_ in SIDES:
        n = ACROSS*s
        def q(x,y,z):
            return p(x,y*s,z)
        m.sweep(head,[q(-59,11,-4),q(-49,16,-4),q(-29,24,-5),q(-7,27,-6),q(8,17,-4)],
                [1.2,2.,2.54,3.,.34],satin(0x487b65),12,4)
        m.sweep(chin,[q(-57,9,-14),q(-45,18,-15),q(-26,21,-14),q(-12,21,-9)],
                [1.3,2.4,2.1,.43],satin(pale),11,4)
        for j in range(3):
            scale(m,chin,q(-56+j*11,12+j*4,-18),q(-33+j*13,21+j*2,-18),
                  n-UP*.3,4.9,0x9b6239,pale,ridge=2.6,rows=5)
        for i in range(4):
            x,y = -44+6.4*i,18.+i*1.5
            m.horn(head,q(x,y,-4.),q(x-.9,y,-8.),q(x+1.25,y,-14.+.5*i),2.45,satin(IVORY,.54),8)
            m.horn(chin,q(x+3,y*.87,-15.),q(x+3,y*.87,-12.),q(x+2,y*.86,-6.),1.94,satin(IVORY,.54),8)
        fluted(m,head,[q(-51,15,-3),q(-55,18,-11),q(-54,18,-19),q(-50,17,-25)],
               [4.7,3.8,2.2,.24],0xbd8c5e,IVORY,n=16,rings=2)
        m.oval(head,q(-54,13,8),(5.,2.8,2.8),satin(crest),-.4,15)
        m.oval(head,q(-55,14.6,8.8),(3.7,1.8,1.5),dark,-.43,13)
        for i in range(3):
            m.oval(head,q(-51+4*i,19+1.9*i,1),(1.1,.98,1.29),dark,.17,9)
        glass_eye(m,head,q(-29,27.9,8.4),s,light,.93,angle=.29)
        # Temple sweeps and two interleaved cheek fins at the jaw hinge.
        for j in range(3):
            stroke(m,head,q(-30+4*j,27.,.4+2*j),q(-8,40.,-2.+5*j),q(15+6*j,21.,1.+10*j),
                   5.74+j*.31,dark,crest,n,leaf=True,n=10)
        scale(m,head,q(-49,21,10),q(4.,24,34),n+UP*.24,8.3,skin,crest,ridge=5.7,rows=11)
        stroke(m,head,q(-49,20,10),q(-25,42,22),q(8,24,32),6.42,skin,brow,n,leaf=True,n=12)
        bend = q(12,39,43 if tag=='Foam' else 35)
        tip = q(27 if tag=='Foam' else 42,30,60 if tag=='Foam' else 32 if tag=='Reef' else 48)
        fluted(m,head,[q(-12,21,19),q(-1,31,29),bend,tip],[9.,7.8,4.9,.35],
               0x70423d,IVORY,n=16,steps=4,rings=6)
        if tag=='Foam':
            stroke(m,head,q(-8,23,24),q(12,37,34),q(35,41,30),7.8,skin,brow,n,leaf=True)
        elif tag=='Reef':
            fluted(m,head,[q(-6,24,14),q(9,32,14),q(31,31,8)],
                   [4.,3.1,.3],0x7a5743,brow,n=12,rings=4)
        for j in range(3):
            base = q(-47+10*j,9.+3*j,13.+4*j)
            scale(m,head,base,q(-22.+14*j,10.+4*j,24.+3*j),UP+.32*n,8.,skin,crest,
                  ridge=5.6,rows=7)
    scale(m,head,p(-53,0,11),p(1,0,29),UP,11.4,dark,crest,ridge=6.3,rows=10)
    if tag!='Reef':
        fluted(m,head,[p(-24,0,23),p(-8,0,33),p(12,0,40)],
               [6.,4.1,.3],0x723d39,pale,n=14,rings=4)


def sail(m, bone, root, leading, point, trailing, foot, base, edge, rays):
    """Thick leading spar, radiating folds and a thin scalloped return."""
    root,leading,point,trailing,foot = map(V,(root,leading,point,trailing,foot))
    steps,n = 22,44
    orient = 1. if (foot-root).cross(point-root).y < 0. else -1.
    start = len(m.coords)
    for i in range(steps+1):
        u = i/steps
        p = root*(1-u)**2+2.*leading*u*(1.-u)+point*u*u
        q = foot*(1-u)**2+2.*trailing*u*(1.-u)+point*u*u
        # The ring never collapses into a line of identical vertices.
        q += (foot-root)*.012
        for j in range(n):
            a = orient*tau*j/n
            v = .5+.5*cos(a)
            ridges = (.5+.5*cos(rays*tau*v+u))**4
            fold = .86+.27*ridges
            wave = .09*sin(3.*tau*u)**2*v**4
            height = (8.1+.36*rays)*(1.-u)**.68+.24
            pos = p.lerp(q,v-wave)+ACROSS*(height*(1.-.52*v)*fold*sin(a))
            dye = tint(base,edge,.26*u+.21*ridges+.64*(1.-v)**25+.52*v**16)
            m.vertex(pos,satin(dye,.72),bone,.68+.33*u+.14*ridges)
        if i:
            m.band(len(m.coords)-2*n,n)
    m.faces.append(tuple(reversed(range(start,start+n))))
    m.faces.append(tuple(range(len(m.coords)-n,len(m.coords))))


def predator(m, colors, binds, path, kind):
    skin,dark,pale,lip,glow = colors
    levi = kind in ('leviathan','calcified')
    deep = kind in ('pressure','lurker')
    fossil = kind=='calcified'
    h = V((-67,0,98))
    height = 1.25 if deep else 1.06 if levi else 1.
    spans = [(v*1.03,height*v) for v in (35,49,46,36,23,13,8)]
    body = flank(m,colors,binds,path,spans)
    # Paired flukes have independent outlines, both moving with the
    # original tip of the spine. A dark crescent breaks the lit hem.
    edge = pale if fossil else lip
    sail(m,'Body',(-18,0,138),(1,0,201),(47,0,212),(18,0,164),(53,0,120),dark,edge,7)
    sail(m,'Fluke1',(79,0,106),(103,0,143),(123,0,151),(110,0,122),(131,0,100),dark,edge,5)
    sail(m,binds[-1],(144,3,99),(175,3,185),(213,7,216),(186,7,160),(180,7,110),skin,edge,8)
    sail(m,binds[-1],(151,3,99),(178,3,53),(213,7,51),(192,7,78),(176,7,119),skin,edge,6)

    # A broad jaw for the fossil and a deeper hinge on the two anglerfish.
    # The strike mark stays on the original nose plane in all five forms.
    nose = 23. if fossil else 11. if deep else 7.
    muzzle(m,'Head',h,[(28,33,-14,27*height),(7,44,-13,40*height),(-14,44,-10,41*height),
                        (-37,37,-6,31*height),(-52,29,-5,19*height),(-67,20,-6,nose+5),
                        (-73,14,-6,nose),(-78,4,-4,nose*.54)],skin,dark,edge)
    muzzle(m,'Chin',h,[(19,26,-33*height,-9),(-5,38,-41*height,-12),(-25,35,-42*height,-23*height),
                        (-44,29,-39*height,-25*height),(-58,18,-33*height,-23*height),(-66,5,-27*height,-21*height)],
           0x592239,tint(dark,pale,.91),tint(dark,pale,.65))
    def p(x,y,z):
        return h+V((x,y,z))
    m.oval('Head',p(-38,0,-7),(33.,29.,5.),0x3a162a,.037,22)
    m.oval('Chin',p(-34,0,-20*height),(29.,25.,8.),0x502034,-.13,24)
    for j in (-1,0,1):
        m.horn('Head',p(-68,j*7,-5),p(-68,j*7,-12),p(-66,j*7,-19),3.1,IVORY,10)
        m.horn('Chin',p(-62,j*7,-25*height),p(-62,j*7,-21*height),
               p(-61,j*7,-15*height),2.55,IVORY,10)
    for s,_ in SIDES:
        n = ACROSS*s
        def q(x,y,z):
            return p(x,y*s,z)
        m.sweep('Head',[q(-72,11,-4),q(-55,25,-4),q(-37,31,-5),q(-14,36,-9),q(3,35,-14)],
                [.43,2.3,2.7,3.1,.31],satin(tint(skin,edge,.72)),13,4)
        m.sweep('Chin',[q(-66,7,-24*height),q(-49,24,-28*height),q(-24,33,-27*height),q(-5,36,-14)],
                [.52,3.1,3.7,.32],satin(pale),12,4)
        # Stagger each pair of hooked teeth. Their roots sit just inside
        # the gum and each tooth follows only its own jaw in a bite.
        for j in range(7):
            x = -62.+j*7.3
            y = 18.1+3.9*j-.237*j*j
            length = (20.6 if j in (1,5) else 14.+sin(j*2.4))*(1.26 if deep else 1.)
            tooth = 4.34 if j in (1,5) else 3.61
            fluted(m,'Head',[q(x,y,-4),q(x-1.,y,-5-length*.46),q(x+3.2,y,-4-length)],
                   [tooth,tooth*.61,.22],0xbe8766,IVORY,n=10,steps=3,rings=2)
            root = (-24.-1.7*sin(pi*j/6.))*height
            fluted(m,'Chin',[q(x+3.3,y*.96,root-1.),q(x+3.4,y*.96,root+5.4),
                             q(x+5.5,y*.94,root+length*.78)],
                   [3.21,2.4,.2],0xb27857,IVORY,n=10,steps=3,rings=2)
        # Suborbital shelf and cut nostril. The dark socket remains
        # clear even when the creature rolls away from the key light.
        glass_eye(m,'Head',q(-26.,40.,14.*height),s,glow,1.07,angle=.32)
        m.oval('Head',q(-61,22,nose*.6),(5.3,2.3,2.6),satin(edge),.19,16)
        m.oval('Head',q(-62,23.6,nose*.56),(4.3,1.6,1.7),dark,.18,14)
        m.oval('Head',q(-19,35,13.*height),(18.,9.,13.),satin(skin),.27,22)
        stroke(m,'Head',q(-47,21,22*height),q(-22,31,38*height),q(31,19,48*height),
               8.2,skin,edge,n+UP*.71,leaf=True,n=14)
        stroke(m,'Head',q(-47,31,14),q(-14,51,31*height),q(14,35,42*height),
               8.7,skin,edge,n,leaf=True,n=13)
        for j in range(3):
            stroke(m,'Head',q(-34+2*j,36,5.-j*3),q(-11,49,5.+j*4),q(18.+4*j,37,8.+9*j),
                   5.7,dark,edge,n,n=10)
        for j in range(4):
            x = -53.+j*9.
            pos = V((x,s*(41.6+2.2*j),99.))
            for cut in (0,1):
                offset = n*(1.86*cut)
                a = pos+V((-7+cut*3,0,22.-j*.89))+offset
                b = pos+n*10+V((7+cut*3,0,1.))+offset
                c = pos+V((5+cut*3,0,-21.+j*2.))+offset
                stroke(m,'Keel',a,b,c,4.66 if not cut else 2.55,
                       dark if not cut else skin,skin if not cut else edge,n,n=9)
        for j in range(3):
            scale(m,'Chin',q(-61+11*j,12+8*j,-28*height),q(-31+14*j,32+2*j,-31*height),
                  n-UP*.4,7.3,tint(skin,pale,.72),pale,ridge=3.2,rows=8)
        if levi:
            fluted(m,'Head',[q(-36,27,18),q(-11,43,47),q(26,46,64),q(62,37,86)],
                   [13.,9.,6.,.33],0x79523d,IVORY,n=19,steps=6,rings=8)
            fluted(m,'Head',[q(-52,26,-3),q(-76,45,-27),q(-35,58,-64),q(14,57,-55)],
                   [4.,3.9,2.77,.4],lip,pale,n=15,steps=8,rings=10)
            for j in range(3):
                scale(m,'Head',q(-52+j*8,7+6*j,20+j*2),q(12.+14*j,13.+5*j,47.-j*2),
                      UP+n*.39,12.3,skin,pale,ridge=8.,rows=10)
        if deep or levi:
            for j in range(6):
                t = j*.929+.17
                row = body.section(t)
                origin,w = body.surface(row,.78 if s>0 else pi-.78,-5.)
                length = 1.-j*.089
                tip = origin+V((49.,s*9.,34.+8.*cos(j*2.1)))*length
                bend = origin+V((16.,s*17.,27.+4.*cos(j*2.1)))*length
                fluted(m,w,[origin,bend,tip],[11.4*length,6.7*length,.32],
                       0x815243 if levi else dark,pale if levi else lip,n=16,steps=5,rings=4)
        if not fossil:
            for j in range(10):
                t = j*.49+.14
                for level in (0,1):
                    def plate(u,v):
                        k = 2.*v-1.
                        tick = t+.71*u-.24*(abs(k)*u)+.19*level
                        a = .71-.74*level+k*.211*(.15+sin(pi*u)**.62)
                        sec = body.section(tick)
                        pos,w = body.surface(sec,a if s>0 else pi-a, .33+1.42*sin(pi*u)*(1.-.64*abs(k)))
                        dye = tint(dark,skin,.42+.28*cos(2.*k)+.28*u+.08*cos(.81*j))
                        dye = tint(dye,lip,.39*u**4+.17*abs(k)**4)
                        return pos,satin(dye,.69),w,.87+.21*u
                    quilt(m,5,4,plate,s<0)
        if fossil:
            # Overlapping whale ribs, split and darkened at the roots.
            for j in range(8):
                t = j*.49+.26
                def plate(u,v):
                    k = 2.*v-1.
                    a = 1.42-u*2.06
                    sec = body.section(t+.36*u+.22*k*(.06+sin(pi*u)**.54))
                    pos,w = body.surface(sec,a if s>0 else pi-a,1.17+3.89*cos(k*1.51))
                    dye = tint(0x855b4b,pale,.24+.54*(1.-abs(k))+.14*cos(u*14.))
                    return pos,satin(dye,.71),w,.91+.21*cos(k*4.1)
                quilt(m,14,6,plate,s<0)
            scale(m,'Head',q(-70,9,15),q(7,17,46),UP+n*.38,15.,0x795240,pale,ridge=11.,rows=14)
            scale(m,'Head',q(-74,3,19),q(-8,5,40),UP,12.,0x977153,pale,ridge=8.,rows=12)
    if deep:
        tip = p(-88,0,57)
        m.sweep('Lure',[p(0,0,31),p(-13,0,78),p(-60,0,87),p(-88,0,59)],
                [7.,5.,3.,2.],satin(dark),16,7)
        m.sweep('Lure',[p(-2,-4,37),p(-13,-4,79),p(-60,-2,88),p(-88,-1,59)],
                [1.6,1.4,.98,.41],satin(lip),10,6)
        m.oval('Lure',tip,(9.,9.,13.),glow,n=22)
        for j in range(5):
            radial = ACROSS*cos(tau*j/5.)+FRONT*sin(tau*j/5.)
            stroke(m,'Lure',tip+UP*12.,tip+radial*18.,tip+radial*6.-UP*11.,
                   4.,dark,lip,radial,n=8)
        if kind=='lurker':
            for s,_ in SIDES:
                m.sweep('Lure',[tip,tip+V((6,s*8,-16)),tip+V((19,s*11,-22))],
                        [2.7,1.9,.36],satin(lip),10,5)
