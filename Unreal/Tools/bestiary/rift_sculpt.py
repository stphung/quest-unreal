"""Bone, horn and folded shell for the creatures below the road.

The bite, blade and whip have different strike points. Keep relief on the
local rigid part or interpolate exactly the two links of a moving segment.
"""
from math import sin, cos, pi, tau
from .skin import ACROSS, UP, FRONT, IVORY, INK, V, SIDES, blend
from .bloom import quilt, curve, tint, satin
from .gouache import hue, stroke, scale, fluted, glass_eye


def palette(colors):
    skin,under,veil,ivory,_,style = colors
    # A warm dentine stain suits bone. Crystal, cinder and void creatures
    # carry their own colour through the root of the enamel.
    cold = style in ('glass','iris','filament','tear','petals','wingjaw','abyss')
    base = tint(under,veil,.63) if cold else tint(under,0xc36535,.54)
    return tint(veil,ivory,.24),under,tint(skin,veil,.27),base,ivory


def tooth(m,bone,root,bow,tip,width,dye,shade=1.,n=12):
    """Tapered flutes run beneath short growth bands in each claw."""
    first = len(m.coords)
    steps = 8 if width>8 else 6 if width>5 else 4
    fluted(m,bone,[root,bow,tip],[width,.63*width,.22],dye[-2],dye[-1],
           n=n,steps=steps,rings=3,rough=.64)
    m.coat_since(first, 'Bone')
    if width>5.:
        # A short pale growth crescent at the base, then a darker groove.
        for i,(expand,c) in enumerate(((.86,.5),(.98,.64),(1.11,1.39),(.92,.58))):
            start = first+i*n
            center = sum(m.coords[start:start+n],V())/n
            for j in range(n):
                k = start+j
                m.coords[k] = center+(m.coords[k]-center)*expand
                off = 4*k
                m.colors[off:off+3] = [v*c for v in m.colors[off:off+3]]
        # Pull alternating facets into wide bone ridges. A pale strip runs
        # almost to the tip, with a warm weathered stripe on either side.
        for i in range(4,steps*2):
            start = first+i*n
            center = sum(m.coords[start:start+n],V())/n
            for j in range(n):
                k = start+j
                ridge = (.5+.5*cos(j*tau*4/n+.24*i))**3
                m.coords[k] = center+(m.coords[k]-center)*(.98+.083*ridge)
                off = 4*k
                m.colors[off:off+3] = [v*(.88+.74*ridge) for v in m.colors[off:off+3]]
    if shade!=1.:
        for i in range(first,len(m.coords)):
            off = 4*i
            m.colors[off:off+3] = [c*shade for c in m.colors[off:off+3]]


def jawline(m,top,jaw,p,r,colors):
    skin,under,veil,ivory,light,style = colors
    def shell(part,data,base,cap,lip):
        sections = list(map(V,data))
        count = 40
        first = len(m.coords)
        for i in range((len(data)-1)*4+1):
            x,width,lo,hi = curve(sections,i*.25)
            start = len(m.coords)
            for j in range(count):
                a = j*tau/count
                level = (.5-.5*sin(a))**1.12
                y = width*cos(a)*(1.03-.19*level**3)
                z = lo+(hi-lo)*level
                upper = part==top
                t = level if upper else 1.-level
                code = tint(base,cap,.3+.67*t+.14*cos(6*a+.13*x))
                if .13<t<.25:
                    code = tint(code,lip,.41)
                m.vertex(p(x,y,z),satin(code,.74),part,.81+.29*level+.09*cos(11*a-x*.091))
            if i:
                m.band(start-count,count)
        m.faces.append(tuple(reversed(range(first,first+count))))
        m.faces.append(tuple(range(start,start+count)))
    shell(top,[(36,18,-8,31),(19,38,-12,47),(-6,43,-8,51),(-29,43,-5,44),
               (-50,35,-3,31),(-62,25,-4,22),(-69,16,-4,12),(-71,5,1,6)],
          under,skin,veil)
    shell(jaw,[(13,29,-27,-6),(-5,36,-32,-9),(-24,38,-43,-14),
               (-43,34,-41,-17),(-58,25,-36,-16),(-65,13,-29,-12),(-67,3,-25,-17)],
          under,skin,veil)
    # A recessed palate and a fleshy lower gum stay visible in the full bite.
    m.oval(top,p(-34,0,-4),V((34,33,5))*r,0x401428,-.03,22)
    m.oval(jaw,p(-34,0,-17),V((31,34,7))*r,0x701f3c,-.1,22)
    m.oval(top,p(-9,0,-9),V((16,29,19))*r,INK,n=17)
    for s,_ in SIDES:
        n = ACROSS*s
        def q(x,y,z):
            return p(x,s*y,z)
        scale(m,top,q(-57,9,25),q(16,17,52),n*.38+UP,16.*r,under,veil,
              ridge=10.*r,rows=12)
        scale(m,jaw,q(-62,17,-28),q(-21,38,-36),n-UP*.5,8.4*r,under,veil,
              ridge=4.8*r,rows=8)
        stroke(m,top,q(-68,13,11),q(-57,22,34),q(-9,13,52),6.2*r,skin,veil,n+UP*.3,n=11)
        m.oval(top,q(-62,22,9),V((5.7,3.6,2.6))*r,satin(veil),.61,14)
        m.oval(top,q(-63,24.6,9),V((4.7,2.4,1.7))*r,under,.57,12)
    scale(m,top,p(-65,0,15),p(23,0,53),UP,17.4*r,skin,veil,ridge=12.*r,rows=13)


def mandibles(m,top,jaw,p,r,colors,wide,s):
    skin,under,veil,ivory,light,style = colors
    edge,_,plate,root,_ = dye = palette(colors)
    n = ACROSS*s
    def q(x,y,z):
        return p(x,y*s,z)
    def lip(part,path):
        m.sweep(part,[q(*pt) for pt in path],[v*r for v in (1.2,3.1,3.9,3.6,.2)],
                satin(tint(veil,skin,.41)),14,4)
    lip(top,[(-67,14,3),(-52,31,3),(-35,39,3),(-16,41,1),(2,35,-4)])
    lip(jaw,[(-64,14,-22),(-54,26,-25),(-38,35,-24),(-14,39,-19),(1,32,-11)])
    # Pair broad upper canines with narrower, staggered lower cutters.
    # The tooth row should still leave the dark throat visible.
    for i,(x,y) in enumerate([(-65,17),(-58,25),(-47,32),(-38,37),(-30,39),(-21,38)]):
        canine = i==1 or (wide and i==4)
        length = (30. if wide else 24.) if canine else 13.+3.*cos(2.37*i)
        tooth(m,top,q(x,y,4),q(x-1.8,y+3.,-5.-length*.19),
              q(x+3.8,y+3.3,-length),(6. if canine else 3.8)*r,dye,1. if s<0 else .53)
        tooth(m,jaw,q(x+4.,y-1.,-24),q(x+3.,y,-14),q(x+1.,y-1.,-6.+3.*cos(i*2.4)),
              3.33*r,dye,.92 if s<0 else .51,10)
    tooth(m,top,q(-68,7.,1.),q(-69,8.,-8.),q(-67.,9.,-16.),3.84*r,dye)
    tooth(m,jaw,q(-19,31,-28),q(6.,42.,-45),q(37.,33.,-26.),(8.5 if wide else 5.6)*r,dye)
    for j in range(3):
        stroke(m,jaw,q(-51+8*j,28+4*j,-28),q(-28+9*j,46,-33+4*j),
               q(1+8*j,33,-23+6*j),6.3*r,under,edge,n,bend=.73,n=10)
        stroke(m,top,q(-37+6*j,36.,7.+4*j),q(-11+4*j,54,9.+10*j),
               q(26+6*j,37,2.+12*j),8.*r,under,veil,n,bend=.76,n=11)
    if not wide or style in ('abyss','wingjaw'):
        cluster = style in ('brood','wing','abyss')
        glass_eye(m,top,q(-46,38,17),s,light,1.06*r,angle=.31)
        if cluster:
            for j in (0,1):
                center = q(-31+12*j,42-j,25+9*j)
                m.oval(top,center,V((8.-j,4.,6.-j))*r,satin(under),.34,16)
                m.oval(top,center+n*3.*r,V((5.8-j,2.9,3.6-j))*r,
                       (hue(light),.48,.01,.53),.38,14)
    # A continuous swept brow ties the soft socket into the temple shell.
    scale(m,top,q(-61,29,16),q(25.,35,57.),n+UP*.32,16.*r,plate,edge,
          ridge=12.*r,rows=14)
    stroke(m,top,q(-63.,29.,16.),q(-21,59,43),q(45,39,62),
           10.2*r,under,edge,n,bend=.61,leaf=True,n=14)
    stroke(m,top,q(-51.,28.,29.),q(-12,50,58),q(39,33,49),
           9.2*r,skin,veil,n,bend=.46,n=12)
    if style in ('iris','tear','petals','filament','whip'):
        # Four flared cheek lappets carry a lighter returning edge.
        for j in range(4):
            a = q(-10,33,37-j*8)
            b = a+V((27,24*s,49-21*j))
            c = a+V((79,14*s,59-j*33))
            stroke(m,top,a,b,c,16.-j*.8,under,veil,n,leaf=True,bend=.61,n=13)
            stroke(m,top,a,b+n*13.,c,4.5,veil,ivory,n,n=11)
    elif style not in ('glass','hooks'):
        fluted(m,top,[q(-8,29,28),q(13,51,43),q(27,49,67),q(13,41,84)],
               [13.*r,10.*r,5.6*r,.27],root,ivory,n=17,steps=6,rings=6)
        stroke(m,top,q(-11,32,24),q(10,56,34),q(25,52,58),10.*r,skin,edge,n,leaf=True)


def seer(m,top,p,r,colors):
    """An upper, forward-looking eye enclosed by a scalloped lid."""
    skin,under,veil,ivory,light,_ = colors
    # The eye turns towards the traveller, catching a sliver of sky along
    # its lower edge. Radial streaks produce a readable iris at a distance.
    center = p(-60,-11,42)
    out = V((-.78,-.63,.015)).normalized()
    across = UP.cross(out).normalized()
    up = out.cross(across)
    m.oval(top,center-out*9.*r,V((26,27,27))*r,satin(under),.14,29)
    first = len(m.coords)
    m.oval(top,center,V((22,22,22))*r,(hue(light),.42,0.,.28),.06,29)
    def point(x,y,z=0.):
        h = max(.5,22.8**2-x*x-y*y)**.5
        return center+r*(across*x+up*y+out*(h+z))
    # Each colour ring is welded across the angular seam. The central
    # aperture is concealed by the pupil.
    n = 40
    for i in range(13):
        t = i/12
        start = len(m.coords)
        rad = .75+18.5*t
        for j in range(n):
            a = j*tau/n
            fleck = .27*cos(9*a)+.32*sin(14*a+t)+.28*cos(6*a+t*4)
            pigment = tint(hue(light),ivory,.06+.1*fleck+.46*max(0.,-sin(a))**2)
            pigment = tint(pigment,INK,.89*t**14+.61*(1.-t)**5)
            m.vertex(point(rad*cos(a),rad*sin(a)),(pigment,.34,0.,.43),
                     top,1.+.29*fleck-.26*sin(a))
        if i:
            m.band(start-n,n)
    # Rings go from the centre out. Reverse their default cylinder winding.
    for k in range(len(m.faces)-n*12,len(m.faces)):
        m.faces[k] = m.faces[k][::-1]
    def pupil(t,v):
        x = (2*v-1)*5.1*(.06+sin(pi*t)**.63)
        y = (2*t-1)*16.3
        return point(x,y,.66),satin(INK,.31),top,.77
    quilt(m,14,6,pupil)
    for x,y,radius in ((-4.,9.,3.),(-8.,6.,1.25),(5.,-9.,1.27)):
        m.oval(top,point(x,y,1.),V((radius,)*3)*r,(0xffefcd,.33,.01,.67),n=13)
    m.coat_since(first, 'Crystal')
    for a in (-1,1):
        curve = [center+r*(across*(22.*cos(t*pi/12))+up*a*22.*sin(t*pi/12)
                           +out*5.) for t in range(13)]
        m.sweep(top,curve,[r*(1.+5.*sin(t*pi/12)) for t in range(13)],satin(skin),12,3)
        m.sweep(top,[q+r*out*4.5 for q in curve],
                [r*(.4+1.7*sin(t*pi/12)) for t in range(13)],satin(veil),9,3)
    stroke(m,top,p(-74,12,49),p(-54,1,86),p(-13,21,53),11.*r,skin,veil,UP,n=13)
    stroke(m,top,p(-75,-9,49),p(-49,-34,82),p(-9,-30,52),10.*r,skin,veil,
           -ACROSS+UP*.31,n=12,leaf=True)


def tongue(m,p,part,lash,colors,r):
    _,under,veil,ivory,light,_ = colors
    anchors = [part,part,lash,lash]
    points = [p(-17,0,-21),p(-52,0,-23),p(-79,-4,-21),p(-95,-7,-27)]
    m.sweep(anchors,points,[(10,9),(10,8),(7.6,6),2.],satin(veil,.54),19,7)
    for s,_ in SIDES:
        n = ACROSS*s
        side = [pt+n*w-UP*1. for pt,w in zip(points,[7.,9.,7.,1.])]
        m.sweep(anchors,side,[1.5,2.1,1.7,.34],satin(tint(veil,ivory,.26),.51),9,6)
        fork = [p(-88,-5,-24),p(-97,4*s-6,-26),p(-107,11*s-4,-17)]
        fluted(m,lash,fork,[3.6*r,2.6*r,.21],veil,hue(light),n=11,steps=5,rings=2,rough=.42)


def spine(m,part,a,colors,i,dye):
    skin,under,veil,ivory,_,style = colors
    edge,_,plate,root,_ = palette(colors)
    # Narrow the leading edge of the tallest spine and keep the second
    # row of spurs in shadow behind it.
    prow = a+V((14,0,28-i*2))
    tip = a+V((37,0,65-i*6))
    if dye:
        tooth(m,part,a,prow,tip,17-i,dye,1. if i%2 else .68,18)
    else:
        base,lip = (root,ivory) if i%2 else (under,tint(veil,ivory,.16))
        fluted(m,part,[a,prow,tip],[(16,18),(10,12),.25],base,lip,n=18,steps=7,rings=4)
    for s,_ in SIDES:
        n = ACROSS*s
        corner = a.lerp(tip,.45 if dye else .67)
        stroke(m,part,a+n*7.-UP*7.,prow+n*19.-UP*8.,corner+n*9.,8.2,
               plate,edge,n,bend=.68,n=12,leaf=True)
        stroke(m,part,a+n*15.,a.lerp(prow,.79)+n*17.-UP*5.,corner+n*9.,3.1,
               edge,ivory,n,bend=.46,n=9)


def haunch(m,body,s,colors):
    """The abdomen ends in three cupped, swept plates on each flank."""
    skin,under,veil,ivory,_,style = colors
    n = ACROSS*s
    for j in range(3):
        step = 18.*j
        a = body+V((-6+step,s*(42-j),3-j*6))
        b = body+V((29+step,s*(70-j*7),-17+j*5))
        c = body+V((69+step*.41,s*(27-6*j),12+j*6))
        stroke(m,'Body',a,b,c,24.-j*2,under,skin,n,bend=.64,n=14,leaf=True)
        stroke(m,'Body',a+n*9.,b+n*12.+UP*16.,c,4.8,skin,veil,n,n=13)
    for j in range(2):
        a = body+V((1+27*j,s*21,28))
        b = body+V((32+23*j,s*34,68-j*5))
        c = body+V((86+12*j,s*17,26-j*9))
        stroke(m,'Body',a,b,c,21.-j*3,skin,veil,n+UP,bend=.8,n=13,leaf=True)
        stroke(m,'Body',a+n*7.,b+UP*5.+n*20.,c,5.,under,tint(veil,ivory,.3),n+UP,n=13)
    # Shell returns under the abdomen, tapering to a dark valley.
    for j in range(4):
        a = body+V((-37+21*j,s*17,-49+j))
        b = body+V((-19+21*j,s*60,-42))
        c = body+V((6+21*j,s*53,-3))
        stroke(m,'Body',a,b,c,13.,under,veil,n-UP*.4,n=9,leaf=True)


def rib(m,part,a,s,colors,i):
    """A recessed socket beneath each interlocking shoulder plate."""
    skin,under,veil,ivory,_,style = colors
    edge,_,plate,root,_ = dye = palette(colors)
    n = ACROSS*s
    a = a+n*(9.-abs(2-i)*2.)
    # The rear tooth sits outside the raised abdominal seam.
    flare = 10. if i==4 else 0.
    p = a+V((-10,(2+flare)*s,-5))
    q = a+V((-11,(21+flare*.84)*s,-31))
    r = a+V((-28,(4+flare*.55)*s,-48+i*2))
    tooth(m,part,p+UP*8.,q,r,8.5,dye,.98-.056*i,14)
    stroke(m,part,p-UP*12.,a+n*21.+UP*6.,a+V((18,s*7,17)),
           14.3,under,plate,n,bend=.72,n=10,leaf=True)
    # A pale rolled rim catches the sun. The dark bevel runs underneath.
    a = a+n*7.-UP*2.
    root = a+V((-16,0,-5))
    bend = a+V((1,12*s,26))
    tip = a+V((29,-7*s,35-i*2))
    stroke(m,part,root,bend,tip,20.,under,veil,n,bend=.77,n=15,leaf=True)
    stroke(m,part,root+UP*1.,bend+n*27.-UP*7.,tip,5.3,skin,edge,n,bend=.62,n=12)
    stroke(m,part,root+n*3.-UP*2.,bend+n*32.-UP*9.,tip-UP*2.,2.1,edge,
           tint(veil,ivory,.64),n,n=11)
    scale(m,part,root+n*2.,tip+UP*3.,n,12.3,plate,edge,ridge=10.,rows=9)
    if style in ('iris','tear','petals','filament','whip','wing','wingjaw','abyss'):
        stroke(m,part,root+V((15.,-17*s,9)),tip+V((-9,-9*s,13)),tip+V((13,-15*s,23)),
               10.3,skin,veil,n+UP*.2,bend=.63,n=12,leaf=True)


def nest(m,part,a,s,colors,i):
    """Fleshy translucent centres grow inside dark, hooded sacs."""
    skin,under,veil,ivory,light,_ = colors
    n = ACROSS*s
    p = a+V((8,s*12,35+5*sin(i*1.16)))
    k = .84+.14*cos(1.74*i)
    m.oval(part,p,V((15.4,14.8,19.4))*k,satin(under),-.27,18)
    p += n*9.
    m.oval(part,p,V((12.1,11.,14.7))*k,satin(tint(veil,hue(light),.33),.5),-.25,18)
    m.oval(part,p+n*4.+UP*3.,V((9.7,8.8,10.3))*k,(hue(light),.44,0.,.44),-.25,17)
    m.oval(part,p+n*10.+UP*7.+FRONT*2.,V((4.4,2.8,5.8))*k,
           (tint(hue(light),0xffe3c3,.49),.35,0.,.36),-.23,14)
    for j in (-1,1):
        stroke(m,part,p-UP*15.,p+V((16*j,12*s,-3)),p+V((10*j,4*s,16)),
               5.2,under,veil,n,bend=.51,n=9,leaf=True)


def mask(m,part,p,s,colors,i):
    """A row of individual howling visages, each riding its original pivot."""
    skin,under,veil,ivory,light,_ = colors
    n = ACROSS*s
    p = p+V((0,s*15,6*cos(i*1.1)+8))
    root = tint(under,ivory,.64)
    z = 1.-.11*cos(i*2.41)
    def q(x,y,h):
        return p+V((x,s*y,z*h))
    m.oval(part,p,(13.,13.,22.*z),satin(root),.05,17)
    m.oval(part,q(0,9,-5),(7.3,6.,12.*z),satin(under),.04,13)
    m.oval(part,q(0,14,-7),(4.2,2.,8.*z),satin(INK),.04,12)
    for j in (-1,1):
        m.oval(part,q(6.*j,10.,8),(5.8,4.,4.),satin(under),-.23*j,13)
        m.oval(part,q(6.*j,13.,9),(3.7,2.,2.),light,-.27*j,11)
        stroke(m,part,q(2*j,12,1),q(11*j,15,5),q(5*j,7,-19),
               3.6,root,ivory,n,bend=.84,n=9)
        stroke(m,part,q(j,10,14),q(11*j,15,9),q(10*j,3,26),
               4.,root,ivory,n,bend=.82,n=10)
    scale(m,part,q(0.,8.,18),q(0.,15.,.6),n,3.7,root,ivory,ridge=4.,rows=6)


def joints(m,leg,shin,toe,a,b,c,s,colors):
    """Knee boss, ridged greave, heel cover and separate toe sheaths."""
    edge,dark,plate,root,ivory = palette(colors)
    n = ACROSS*s
    shock = a.lerp(b,.46)+n*7.
    stroke(m,leg,a+UP*3.,shock+UP*31.,b+n*5.,17.,dark,edge,n+UP,bend=.67,leaf=True,n=12)
    stroke(m,leg,a+UP*8.,shock+UP*39.,b+n*2.+UP*6.,4.,plate,edge,n+UP,n=9)
    stroke(m,leg,b+n*14.+UP*13.+FRONT*7.,b+n*26.+UP*4.,b+n*14.-UP*12.-FRONT*7.,
           10.3,plate,edge,n,bend=.72,n=11,leaf=True)
    stroke(m,leg,b+n*15.+UP*8.+FRONT*9.,b+n*29.+UP*2.,b+n*14.-UP*9.-FRONT*8.,
           3.1,edge,root,n,bend=.41,n=9)
    for d in (-1,1):
        stroke(m,shin,b+n*11.+FRONT*d*4.,b.lerp(c,.32)+V((9+d*14,20*s,1)),
               b.lerp(c,.81)+n*8.,7.8,dark,edge,n,bend=.49,n=12,leaf=True)
    stroke(m,shin,b+n*14.-UP*4.,b.lerp(c,.49)+V((12,33*s,2)),c+n*6.,
           7.4,plate,edge,n,bend=.67,n=11)
    stroke(m,shin,b.lerp(c,.32)+V((10,19*s,1)),b.lerp(c,.65)+V((7,28*s,0)),c+n*9.,
           2.6,edge,ivory,n,n=9)
    m.oval(toe,c+UP*4.,(9.8,9.8,9.),satin(dark),-.4,13)
    for i in (0,1):
        p = c-FRONT*(4.-3*i)+n*6.*i
        stroke(m,toe,p+UP*11.,p+V((-13,9*s,8)),p+V((-21,6*s,-6)),
               6.4,dark,edge,n+UP,n=9,leaf=True)


def weapon(m,arm,guard,knife,a,b,c,s,dye,kind):
    """Nested plates travel with their own half of the elbow joint."""
    edge,dark,plate,root,ivory = dye
    n = ACROSS*s
    for j in range(2):
        xy = n*(7.+j*9.)
        stroke(m,arm,a+xy-8.*FRONT,a.lerp(b,.5)+xy+11.*n-FRONT*(32.-j*12.),
               b+xy+UP*(25-j*5),15.-2*j,dark,edge,n,bend=.81,n=12,leaf=True)
        stroke(m,guard,c+n*(j*9.+2.)+UP*6.,b.lerp(c,.5)+n*(28-j*4.)+UP*(34-j*7),
               b+n*10.+UP*8.,13.2-j*2.,dark,edge,n+UP*.4,bend=.76,n=14,leaf=True)
    glow = tint(edge,ivory,.57 if kind=='crystal' else .32)
    stroke(m,guard,c+n*17.,b.lerp(c,.61)+n*27.+UP*14.,b+n*21.,
           5.1,dark,glow,n,bend=.97,n=10)
    for part,q in ((guard,b),(knife,c)):
        m.oval(part,q+n*19.,(10.,5.1,11.2),satin(dark),.5,16)
        scale(m,part,q+n*21.-UP*9.,q+n*25.+UP*9.,n,7.2,plate,glow,ridge=5.8,rows=8)


def whiplash(m,links,path,s,j,colors):
    """One continuous skin across the bends. Rings are embossed into it,
    keeping the highlights attached even when the lash changes direction.
    """
    skin,under,veil,ivory,light,style = colors
    edge,_,plate,root,_ = dye = palette(colors)
    n,steps = 24,12
    radii = (17.,14.,12.,13.,12.,10.,7.)
    def section(t):
        ind = min(int(t),len(links)-2)
        a,b = links[ind:ind+2]
        part = a if a==b else blend(a,b,round(t-ind,4))
        p = curve(path,t)
        axis = (curve(path,t+.01)-curve(path,t-.01)).normalized()
        y = axis.cross(ACROSS).normalized()
        x = y.cross(axis).normalized()
        return p,x,y,part,curve(radii,t)
    first = len(m.coords)
    for i in range((len(path)-1)*steps+1):
        t = i/steps
        p,x,y,part,radius = section(t)
        for k in range(n):
            v = k*tau/n
            cross = cos(v)*s
            out = x*cos(v)+y*sin(v)
            phase = tau*(t+.125*sin(v)*s+.2*cos(v))
            collar = max(0.,cos(phase))**2
            groove = max(0.,cos(phase+1.64))**3
            wave = .51*sin(v*4.+t)+.45*cos(v*6.+.57*t)
            vein = abs(cross)**21
            width = radius*(1.+.16*collar-.046*groove+.09*wave+.1*vein)
            base = tint(under,skin,.47+.19*wave+.33*sin(v))
            rim = tint(veil,ivory,.21) if j else veil
            pigment = tint(base,rim,.72*collar+.12*wave+.18)
            pigment = tint(pigment,ivory if not j else hue(light),
                           (.61+.32*collar)*vein+.36*collar)
            value = .9+.22*out.z-.41*groove+.18*wave+.21*vein
            m.vertex(p+out*width,satin(pigment,.69),part,value)
        if i:
            m.band(len(m.coords)-2*n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(len(m.coords)-n,len(m.coords))))
    # Each hinge has two scooped guards. Wrap them around the same
    # cross-sections as the underlying fleshy skin, using matching weights.
    # Keep the ridges visible through the fan in its raised posture.
    # Shorter inner plates follow the same contact when the tip rolls over.
    for l in range(10):
        def hood(u,v):
            lateral = 2.*v-1.
            t = .22+.55*l+.69*u-.12*lateral*lateral
            p,x,y,part,radius = section(t)
            width = 1.39*(.043+sin((.18+.82*u)*pi)**.73)
            a = width*lateral+.24*sin(t*1.2)+(pi if s<0 else 0.)
            out = x*cos(a)+y*sin(a)
            groove = abs(lateral)**.64
            crown = (.41-.23*groove)*sin(pi*u)**.7+.24*u**3
            pigment = tint(plate,veil,.18+.33*u+.41*(abs(lateral)>.8))
            accent = hue(light) if j else ivory
            pigment = tint(pigment,accent,.07+.32*u**6+.36*(v==.5)+.41*(v in (0.,1.)))
            value = (.72+.39*u+.25*out.z-.23*(v in (0.,1.)))*(1. if s<0 else .68)
            return p+out*radius*(.96+crown),satin(pigment,.63),part,value
        quilt(m,8,8,hood)
        def inner(u,v):
            t = .17+.55*l+.79*u-.21*abs(v-.5)
            p,x,y,part,radius = section(t)
            a = 1.04*(v*2.-1.)*(.08+sin(u*pi)**.83)+(pi if s>0 else 0.)
            out = x*cos(a)+y*sin(a)
            h = .94+.39*sin(pi*u*.86)**.61-.13*abs(v*2.-1.)
            pigment = tint(plate,veil,.19+.45*u)
            pigment = tint(pigment,ivory,.34*u**3+.12*(v in (0.,1.)))
            return p+out*radius*h,satin(pigment,.72),part,.58+.28*u+.19*out.z
        quilt(m,5,5,inner)
    # Three hooked tips remain on the terminal link and bracket Impact.
    end,tip = path[-1],links[-1]
    nrm = ACROSS*s
    m.oval(tip,end,(12.,10.,15.),satin(under),.14,18)
    m.oval(tip,end+nrm*5.,(8.,7.,11.),(hue(light),.42,0.,.5),.14,15)
    for h in (-1,1):
        stroke(m,tip,end+UP*16.,end+V((17*h,10*s,-3)),end+V((8*h,5*s,-15)),
               7.6,skin,edge,nrm,bend=.62,n=10,leaf=True)
    for h in (-1,0,1):
        tooth(m,tip,end+V((5*h,0.,-6.)),end+V((14*h,4*h,-19.)),
              end+V((17*h,0.,-32.+4*h)),5.7,dye)

def crystal(m,part,root,tip,width,base,edge,light):
    """Long, crisp planes alternate with the luminescent vein of a shard."""
    axis = (tip-root).normalized()
    across = axis.cross(ACROSS).normalized()
    out = across.cross(axis)
    n = 16
    first = len(m.coords)
    # The core glows under a pale seam near the end of the shard.
    sections = ((0.,.72,.02),(.17,1.,.14),(.36,.92,.34),(.53,.83,.29),
                (.63,.79,.55),(.66,.81,.88),(.68,.76,.36),(.83,.48,.69),(1.,.012,.96))
    for i,(t,w,mix) in enumerate(sections):
        start = len(m.coords)
        pivot = root.lerp(tip,t)+UP*(7.*sin(t*pi))
        for k in range(n):
            angle = k*tau/n
            split = (.5+.5*cos(3*angle))**7
            radius = width*w*(1. if k%2==0 else .88)
            v = (out*cos(angle)+across*sin(angle))*radius
            carve = .027*cos(3.*angle+.4*i) if i in (4,5,6) else 0.
            color = tint(base,edge,mix+.31*split)
            glow = .11+.24*split+.23*(i==5)+.15*t if i else 0.
            pigment = (tint(color,hue(light),.2*split),.58,.04,glow)
            level = (.74+.19*v.normalized().z+.16*t)*(.62+.48*(k%2))
            m.vertex(pivot+v+axis*carve*(tip-root).length,pigment,part,level)
        if i:
            m.band(start-n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(start,start+n)))
    for s,_ in SIDES:
        nrm = ACROSS*s
        stroke(m,part,root-nrm*2.,root.lerp(tip,.21)+nrm*width*2.2+UP*6.,
               root.lerp(tip,.56)+nrm*width*.74+UP*5.,
               width*.72,base,tint(base,edge,.52),nrm,bend=.57,n=11,leaf=True)

def crest(m,top,jaw,p,r,colors,kind):
    """Corollas, spurs and scorch marks identify relatives at a distance."""
    skin,under,veil,ivory,light,_ = colors
    dye = palette(colors)
    for s,_ in SIDES:
        n = ACROSS*s
        def q(x,y,z):
            return p(x,y*s,z)
        if kind=='bloom':
            for i in range(5):
                a = q(-44+8*i,8+5*i,53)
                b = q(-49+16*i,24+5*i,67)
                c = q(-64+26*i,18+4*i,85+11*sin(i*1.21))
                stroke(m,top,a,b,c,16.,skin,veil,n+UP*.36,n=13,leaf=True)
                stroke(m,top,a,b+n*12.,c,3.8,veil,ivory,n,n=10)
        elif kind in ('father','memory'):
            fluted(m,jaw,[q(-53,19,-29),q(-65,26,-32),q(-78,34,-28),
                          q(-85,39,-16),q(-84,42,2)],
                   [8.*r,7.2*r,5.3*r,3.6*r,.2],dye[-2],ivory,n=15,steps=5,rings=4)
            stroke(m,jaw,q(-61,11,-26),q(-58,34,-42),q(-38,40,-36),
                   8.*r,skin,veil,n,n=12,leaf=True)
        elif kind in ('dread','amalgam','soot'):
            for i in range(3):
                a = q(-37+16*i,9,34)
                b = q(-24+16*i,14,54)
                c = q(-17+20*i,6,66+12*i)
                stroke(m,top,a,b,c,15.*r,under,veil,n+UP*.4,n=12,leaf=True)
                stroke(m,top,a,b+n*15.*r,c,3.7*r,veil,ivory,n,n=11)
        elif kind in ('grave','unending'):
            for i in range(3):
                a = q(-28+12*i,34,-32+3*i)
                tooth(m,jaw,a,q(-19+12*i,41,-51+3*i),q(-11+19*i,33,-57+6*i),
                      (5.8-i)*r,dye)
        elif kind in ('vein','fringe'):
            for i in range(3):
                stem = q(-36+7*i,42,28-i*6)
                bend = q(-11+4*i,57,48-i*11)
                tip = q(18+5*i,53,60-i*15)
                m.sweep(top,[stem,bend,tip],[.2,2.3,.2],
                        (hue(light),.58,0.,.56),9,6)
