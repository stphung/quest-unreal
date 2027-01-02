"""Crews, tombs, vanguards and the high court. A shared biped skeleton,
distinct body plans, and grippable weapons with separate contact markers."""
from .skin import *
from . import vanguard_sculpt as art
from .vanguard_sculpt import (
    BRONZE, HIDE, LACE, SHADOW, SOLE, STEEL_EDGE,
    frame, gem, lock, loft, mix, paint_metal, panel, segment, side_frame,
)
from .gouache import fluted, stroke

# Skin, cloth, plate, edging, iris, headdress, weapon and build.
BONE=0xe3ce98
BRASS=(0xd18b31,.59,.4,.02)
IRON=(0x5e7183,.69,.42,.01)
SLATE=(0x313b55,.68,.37,.01)
JADE=(0x296465,.73,.21,.02)
CRIMSON=0x9d2334
FLAX=0xffd46b
RANKS={
    'bandit':(0xa26742,0x812738,0x493345,0xe79d51,SUN,'kerchief','sabre','lean'),
    'king':(0xab5837,0x86203c,SLATE,BRASS,SUN,'pirate','axe','broad'),
    'orc':(0x839449,0x692b36,(0x415365,.72,.34,.01),(0x945432,.77,.25,.01),SUN,'raider','axe','broad'),
    'troll':(0x378276,0x972839,0x393851,0xf8983f,SUN,'tusk','club','giant'),
    'yeti':(0x6988a5,0xe2e3e3,0x899fac,0x4380ae,ICE,'fur','fist','giant'),
    'ice':(0x5779a8,0x30456d,IRON,0x92e4f6,ICE,'horns','club','giant'),
    'wendigo':(0x495267,0x312c43,0x404154,BONE,ICE,'stag','fist','giant'),
    'imp':(0xa53b2b,0x602135,0x381b30,0xf08723,FIRE,'devil','fork','imp'),
    'ash':(0x56313c,0x9b2e25,0x3e2333,0xe58e36,FIRE,'horns','axe','broad'),
    'infernal':(0x602238,0x902a29,0x3c2232,0xe95c25,FIRE,'devil','maul','giant'),
    'cinder':(0x8a3925,0x451935,0x45243c,0xed7225,FIRE,'crown','cleaver','giant'),
    'skeleton':(BONE,0x55416d,SLATE,0xaf8353,ICE,'skull','sabre','bones'),
    'lord':(BONE,0x632b5a,SLATE,BRASS,ICE,'boneking','cleaver','bones'),
    'mummy':(0x967455,0xc1a475,0x2b5658,BRASS,ICE,'wraps','fist','lean'),
    'revenant':(0x7f927e,0x562457,SLATE,0xc5924d,ICE,'skull','axe','guard'),
    'walker':(0x688373,0x48394e,0x5a4847,0xa7955f,SUN,'rot','fist','lean'),
    'drowned':(0x327878,0x164864,SLATE,0xc3a555,ICE,'rot','sabre','lean'),
    'admiral':(0x50918e,0x123f69,JADE,BRASS,ICE,'pirate','sabre','broad'),
    'merfolk':(0x279482,0x213b55,JADE,BRASS,ICE,'fin','fork','guard'),
    'naga':(0x328679,0x145c68,JADE,BRASS,SUN,'fin','fork','coil'),
    'siren':(0x537e98,0x4f3c84,SLATE,0x9ef4ce,ICE,'fin','focus','coil'),
    'harpy':(0xc88251,0x613342,0x45253b,0xfdb641,SUN,'crest','fist','wing'),
    'matron':(0xdba474,0x6e2140,SLATE,GOLD,SUN,'crest','fork','wing'),
    'cult':(0x513949,0x703957,SLATE,0xbe855e,FIRE,'hood','focus','mage'),
    'lich':(BONE,0x35235e,SLATE,0xceac58,ICE,'boneking','focus','mage'),
    'ferryman':(0x2b4a58,0x163448,JADE,0xbec583,ICE,'crown','fork','mage'),
    'shade':(0x201c37,0x49316d,0x28213e,0x9354bc,ICE,'hood','sabre','ghost'),
    'wraith':(0x27344c,0x4d557d,0x292b49,0x66bdc1,ICE,'hood','fist','ghost'),
    'banshee':(0x96c9c4,0x244269,0x382759,0x6ab3c6,ICE,'veil','fist','ghost'),
    'specter':(0x2d6073,0x437991,0x233a68,0x69d7e2,ICE,'helm','cleaver','ghost'),
    'knight':(0x895133,0x2b4774,SLATE,BRASS,SUN,'helm','cleaver','guard'),
    'storm':(0x5b6e87,0x203f69,IRON,BRASS,ICE,'horns','maul','broad'),
    'regent':(0x85503b,0x3e2e69,SLATE,GOLD,ICE,'crown','cleaver','guard'),
    'crucible':(0x502632,0x951e32,0x412533,BRASS,FIRE,'helm','cleaver','guard'),
    'tempest':(0x5d84a1,0x335c86,SLATE,GOLD,ICE,'crown','focus','mage'),
    'weaver':(0xab724a,0x533467,SLATE,0xe3a657,SUN,'veil','focus','mage'),
    'pattern':(0x805637,0x35626b,0x242f4b,0xd9ae60,ICE,'helm','fork','guard'),
}


def skull(m,h,skin,cloth,metal,rim,glow,style,kind):
    v=lambda x,y,z:h+V((x,y,z))
    closed=style in ('helm','horns','crown')
    head=m.bone('Head',h,v(-19,0,31),'Chest')
    m.bone('Jaw',v(-5,0,11),v(-31,0,2),head)
    if closed:
        art.helm(m,h,metal,rim,glow,style,kind)
        return
    if style=='hood':
        art.cowl(m,h,Textile('MilledWool',cloth),rim,glow)
        return
    p=art.face(m,h,skin,glow,style)
    if style in ('veil','crest','fin'):
        # Swept pinions and fins share the tunic dye.
        if style != 'veil':
            cloth = Coat('Feather' if style == 'crest' else 'Scales', cloth)
        art.plumage(m,p,skin,cloth,rim,glow,style)
    if style in ('rot','stag','boneking','skull'):
        hood = Textile('MilledWool',cloth) if style in ('boneking','skull') else cloth
        if style == 'stag':
            hood = Coat('Fur', cloth)
        art.shroud(m,p,skin,hood,rim,style)
    if style in ('boneking','devil','stag'):
        art.horns(m,p,style,rim)
    if style=='boneking':
        art.coronet(m,h,metal,rim,glow,style)
    if style in ('kerchief','wraps'):
        art.headwrap(m,p,skin,Textile('WashedLinen',cloth),rim,style)
    elif style=='pirate':
        art.captain(m,p,skin,cloth,metal,rim,kind=='admiral')
    elif style in ('raider','tusk','devil','fur'):
        art.wild(m,p,skin,cloth,rim,style)


def whet(rows, spacing=6):
    """Monotone cubics through the fitted edges. No overrun past a tip or heel."""
    slopes = [[(v-u)/(b[0]-a[0]) for u,v in zip(a[1:],b[1:])]
              for a,b in zip(rows,rows[1:])]
    bends = [slopes[0]]
    for left,right in zip(slopes,slopes[1:]):
        bends.append([2.*u*v/(u+v) if u*v>0 else 0 for u,v in zip(left,right)])
    bends.append(slopes[-1])
    for i,(a,b) in enumerate(zip(rows,rows[1:])):
        step = b[0]-a[0]
        n = max(2,round(step/spacing))
        for j in range(n):
            t = j/n
            ease = t*t*(3-2*t)
            yield (a[0]+step*t, *(u+(v-u)*ease+step*t*(1-t)*((1-t)*p-t*q)
                                  for u,v,p,q in zip(a[1:],b[1:],bends[i],bends[i+1])))
    yield rows[-1]


def blade(m, bone, p, cuts, steel, fuller, edge=STEEL_EDGE, wire=None):
    """A hollow fuller with two bright lips and a crisp double grind."""
    steel = Coat('Steel', paint_metal(steel))
    fuller = Coat('WornSteel', paint_metal(fuller))
    edge = Coat('Steel', paint_metal(edge))
    # Interpolate the two edges independently so even the recurved sabre
    # passes exactly through its authored stations and keeps its silhouette.
    rows = list(whet([(z,x-w,x+w,d) for z,x,w,d in cuts]))
    inlay = wire if wire is not None else mix(steel,edge,.51)
    wash = mix(steel,edge,.16)
    trough = mix(fuller,INK,.58)
    half = [(0,.53,trough,.7),(.092,.56,trough,.8),(.155,.67,fuller,.98),
            (.19,.88,inlay,1.12),(.224,.98,inlay,1.23),(.265,1,steel,1.1),
            (.49,.92,wash,1.11),(.64,.813,steel,.96),(.683,.79,trough,.61),
            (.716,.763,steel,.79),(.745,.746,edge,.89),(.88,.41,edge,1.12),
            (.965,.133,edge,1.23),(1,0,edge,1.17)]
    profile = [(-u,d,c,v) for u,d,c,v in half[:0:-1]]+half
    profile += [(u,-d,c,v) for u,d,c,v in profile[-2:0:-1]]
    first = len(m.coords)
    n = len(profile)
    for i,(z,left,right,depth) in enumerate(rows):
        row = len(m.coords)
        t = (z-rows[0][0])/(rows[-1][0]-rows[0][0])
        for u,v,dye,value in profile:
            x = left+(right-left)*(.5+.5*u)
            flash = .82+.31*t-.11*u+.084*sin(10*t+u)+.046*cos(18*t-4*u)
            m.vertex(p(x,-v*depth,z),dye,bone,value*flash)
        if i:
            m.band(row-n,n)
    # Close each end across the two faces. Short strips avoid asking
    # the importer to triangulate a tiny concave polygon at the point.
    for offset in (first,row):
        for j in range(n//2):
            cap = (j,j+1,(-j-1)%n,(-j)%n)
            indices = tuple(dict.fromkeys(offset+k for k in cap))
            m.faces.append(indices[::-1] if offset==first else indices)
    if wire is None or len(rows)<12:
        return
    # Two little rising barbs recall the split threads on the hero's hilt.
    for side,_ in SIDES:
        for sign in (-1,1):
            path,radii = [],[]
            branch = rows[3:len(rows)*2//3]
            for i,(z,left,right,depth) in enumerate(branch):
                t = i/(len(branch)-1)
                u = .253+.12*t+.19*sin(pi*t)
                x = (left+right+sign*(right-left)*u)*.5
                path.append(p(x,side*(depth*(1.-.43*(u-.265))+.1),z))
                radii.append((.27,.23+.48*sin(pi*t)))
            m.sweep(bone,path,radii,wire,n=6,steps=1)


def binding(m, bone, p, z, r, width, rim):
    """A dark return and a narrow upper bevel around a satin ferrule."""
    shade = mix(rim,INK,.31)
    courses = [(0,.89,.56,shade),(.096,.948,.74,shade),(.18,.99,1.16,rim),
               (.29,1.,1.02,rim),(.69,.987,.88,rim),(.79,1.,1.15,rim),
               (.89,.993,1.19,rim),(1.,.94,.76,shade)]
    loft(m,bone,p,[(z+t*width,0,r*u,r*u,v,col) for t,u,v,col in courses],
         rim,24 if r>10 else 16,.96)


def shaft(m, bone, p, low, high, r, trim, socket=None):
    long = socket is not None
    heel = r if long else .87*r
    def grain(i,a,x,y,z,dye,v):
        light = .17*cos(4*a-.009*z)+.12*sin(9*a+.02*z)+.054*cos(12*a+.01*z)
        return x,y,z,dye,v*(1+light)
    loft(m,bone,p,[(low,0,r*.78,r*.78,.58),(low+4,0,heel,heel,.87),
                   (-9,0,r*.83,r*.83,.71),(13,0,r*.86,r*.86,.85),
                   (high-5,0,r,r,.99),(high,0,r*.87,r*.87,.67)],Coat('Wood',0x613431),20,.94,grain)
    binding(m,bone,p,low+1,r*1.29,6,trim)
    # A continuous grip. Turn each leather strip on the bias and leave the
    # hand centre unobstructed. The diameter stays inside the old bands.
    start,end,count = (18.,41.,4) if long else (-20.,15.,6)
    pitch = (end-start)/count
    def leather(i,a,x,y,z,dye,v):
        z += pitch*.35*cos(a)
        return x,y,z,dye,v*(1+.13*cos(3*a+.05*z))
    radius = r*(1.04 if long else .958)
    # Name both wraps locally. The darker dye also colors the regent's skin.
    for j in range(count):
        z = start+j*pitch
        rows = [(z+t*pitch,0,radius*u,radius*u,v) for t,u,v in (
                (0,.85,.5),(.1,.98,.86),(.26,1.,1.13),(.8,.99,.98),(.98,.91,.66))]
        wrap = Coat('Rawhide', 0x85503b if j%2 else 0x94563e)
        loft(m,bone,p,rows,wrap,14,.92,leather)
    if long:
        binding(m,bone,p,14,r*1.26,4,trim)
        binding(m,bone,p,41,r*1.29,4,trim)
        # A short socket emerging below the guard, never across the grip.
        steel = Coat('Steel', mix(STEEL,trim,.17))
        sleeve = Coat('WornSteel', SLATE)
        rows = [(socket+z,0,r*u,r*u,v,col) for z,u,v,col in (
            (-10,.91,.61,HIDE),(-8.25,1.095,.92,steel),(-7.4,1.13,1.23,trim),
            (-6.59,1.14,.75,trim),(-5.93,1.09,.68,sleeve),(-1.1,1.21,1.,sleeve),
            (1.,1.25,.87,steel))]
        loft(m,bone,p,rows,steel,16,.87)
        if low<-50:
            # Protect the long exposed butt of a stave with a split ferrule.
            loft(m,bone,p,[(low+6,0,r*1.17,r*1.17,1.),(low+8,0,r*1.13,r*1.13,.83),
                           (low+18,0,r*1.03,r*1.03,1.),(low+20,0,r*.93,r*.93,.57)],
                 sleeve,16,.87)
            binding(m,bone,p,low+15,r*1.11,2.53,trim)


def setting(m, bone, q, w, h, depth, stone, rim):
    """Cut stone with a clipped table and a double rolled bezel."""
    seat = mix(rim,INK,.67)
    table = mix(stone,IVORY,.23)
    rings = [(1.,-.88,.63,seat),(.988,.09,.84,rim),(.92,.19,1.25,rim),
             (.803,.235,.96,rim),(.75,.19,.68,seat),(.698,.23,.86,seat),
             (.656,.32,.42,mix(stone,INK,.31)),(.582,.53,.81,stone),(.405,.9,1.09,stone),
             (.329,1.,1.21,table)]
    origin = q(0,0,0)
    sign = 1 if (q(1,0,0)-origin).cross(q(0,1,0)-origin).dot(q(0,0,1)-origin)>0 else -1
    shape = [(1,0),(.953,.125),(.65,.5),(.125,.953),(0,1)]
    loop = shape+[(-x,z) for x,z in shape[-2::-1]]
    loop += [(-x,-z) for x,z in loop[1:-1]]
    n,first = len(loop),len(m.coords)
    for i,(scale,d,value,dye) in enumerate(rings):
        row = len(m.coords)
        for x,z in loop:
            facet = 1+.36*z-.19*x+(.26 if i>5 and x*z<0 else -.09)
            m.vertex(q(sign*x*w*scale,z*h*scale,d*depth),dye,bone,value*facet)
        if i:
            m.band(row-n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(row,row+n)))


def sword(m, bone, base, style, plate, trim, glow):
    p = frame(base)
    steel = mix(STEEL,plate,.28)
    shaft(m,bone,p,-29,29,5.2,trim)
    binding(m,bone,p,15,7.7,5,plate)
    if style=='sabre':
        cuts = [(23,0,8,3.3),(31,-2,10.5,3.9),(46,-4.5,10,3.6),
                (64,-6.4,10.7,3.5),(81,-6.6,11.6,3.3),(98,-4.5,12.8,3.),
                (109,-1,12.3,2.8),(118,3,10.4,2.3),(126,9,6.9,1.8),(133,16,.18,.2)]
        guard = [p(-23,0,28),p(-26,0,13),p(-25,0,-4),p(-17,0,-18),p(-4,0,-22)]
        lock(m,bone,guard,[3.7,3.1,2.4,2.,1.8],trim,ACROSS,.83,14)
        for s,_ in SIDES:
            m.sweep(bone,[pt+ACROSS*(s*d) for pt,d in zip(guard,(3.4,3.,2.31,1.92,1.42))],
                    [.36,.88,.91,.58,.23],plate,n=7,steps=4)
    else:
        cuts = [(22,0,9,5),(28,0,15,5.3),(38,0,13,5.1),(48,0,10,4.7),
                (94,0,13,4.5),(106,0,16,4.7),(112,0,18.4,4.7),
                (119,0,10,3.3),(137,0,.22,.21)]
    blade(m,bone,p,cuts,steel,plate,wire=trim)

    # Swept quillons made from one continuous solid, with trim on the two
    # ridges. Extend the sabre bow into the same seat as the heavy guard.
    guard = [(-29,29.68,30,.27),(-23,22,28,2.8),(-16,19.6,27.1,3.1),
             (-8,17,27.6,4.2),(0,14,35,5.31),(8,19.5,27.5,4.2),
             (18,21.4,27.5,3.),(24,25,30,2.43),(29,33.67,34,.26)]
    q = frame(base,ACROSS,UP,-FRONT)
    sections = list(whet(guard,3))
    def stripe(i,a,x,y,z,col,value):
        y += (sections[i][1]+sections[i][2])*.5
        lit = -sin(a)
        if abs(lit)>.935:
            col = trim
        elif abs(lit)>.77:
            col = mix(plate,INK,.38)
        elif lit>.25:
            col = mix(plate,STEEL_EDGE,.29)
        return x,y,z,col,value*(1+.28*lit+.21*sin(8*a+.3*i))
    loft(m,bone,q,[(x,0,thick,(high-low)*.5,1.) for x,low,high,thick in sections],
         plate,20,.83,stripe)
    for s,_ in SIDES:
        q = side_frame(p(0,3.6*s,23),s)
        setting(m,bone,q,7.67,10.1,6.5,glow,trim)
        if style=='cleaver':
            q = side_frame(p(0,4.75*s,42),s)
            # A low spear-shaped ricasso puts the weight at the hand.
            panel(m,bone,q,[(-8,-8),(0,-12),(8,-8),(5,4),(0,22),(-5,4)],
                  plate,trim,3,.16,1.1)
            setting(m,bone,lambda x,z,d:q(x,z,d+1.53),3.12,7.9,1.38,plate,trim)
    loft(m,bone,p,[(-33,0,2,2,.75),(-31,0,6,6,.87),(-29,0,8,8,1.08),
                   (-28.4,0,8.06,8.06,.68,plate),(-25,0,8.1,8.1,1.06,plate),
                   (-24,0,8.1,8.1,1.18),(-22,0,7,7,.97),(-21,0,5,5,.69)],
         trim,16,.78)


def polearm(m, bone, base, focus, plate, trim, glow):
    p = frame(base)
    shaft(m,bone,p,-81,101,5.4,trim,socket=68)
    binding(m,bone,p,68,8.4,8,plate)
    binding(m,bone,p,76,9.,3.6,trim)
    binding(m,bone,p,87,12.7,6.3,trim)
    blade(m,bone,p,[(81,0,5,4),(91,0,12,5.3),(103,0,8.5,5.6),
                     ((108 if focus else 147),0,.21,.21)],plate,trim,wire=trim)
    if focus:
        orb = m.pivot('Gem',p(0,0,119),bone)
        # The centre crystal rotates on its own pivot, separate from the claws.
        def cut(i,a,x,y,z,dye,light):
            # Seven existing corners, each with a narrow sparkling bevel.
            # The intermediate ribs lie on the chords connecting
            # the original seven corners, inside the spinning envelope.
            if cos(7*a)<0:
                scale = cos(pi/7)
                x,y = x*scale,y*scale
                dye = mix(glow,INK,.14 if i<4 else .21)
            spark = .18*cos(7*a)+.18*cos(3*a+.32*i)+.16*sin(a-.6*i)
            return x,y,z,dye,light*(1+spark)
        loft(m,orb,p,[(99,0,1.3,1.3,.46),(109.5,0,10.84,9.7,.6),
                      (111,0,12.3,11.1,.78),(113,0,12.63,11.46,.88),
                      (122,0,13.35,12.,.97),(124,0,13.5,12.2,1.01),
                      (126,0,12.21,10.98,.87),(137,0,3.78,3.45,1.19),
                      (141,0,.7,.7,1.26,mix(glow,IVORY,.54))],glow,14,.98,cut)
    # A continuous enamel collar ties the tines together. On the staff
    # this fitting holds the crystal above its freely rotating socket.
    for s,_ in SIDES:
        q = side_frame(p(0,7.02*s,95),s)
        setting(m,bone,q,8.2,10.5,5.5,plate,trim)
    for side,_ in SIDES:
        if focus:
            lock(m,bone,[p(0,0,90),p(side*12,0,97),p(side*21,0,113),
                         p(side*22,0,128),p(side*17,0,140),p(side*10,0,149)],
                 [8.4,8,5.6,4.8,3.5,.19],trim,ACROSS,.75)
            stroke(m,bone,p(side*7,0,94),p(side*28,0,111),p(side*30,0,132),
                   6,plate,trim,-ACROSS,bend=.92,leaf=True)
            for s,_ in SIDES:
                path = [p(side*x,s*d,z) for x,d,z in
                        ((5,8,92),(12,7.84,97),(21,5.52,113),(22,4.72,128),(17,3.35,140))]
                m.sweep(bone,path,[.31,1.23,1.09,.98,.23],plate,n=7,steps=3)
        else:
            blade(m,bone,p,[(87,0,5.7,3.3),(96,side*12,6,4.4),(106,side*16,5.1,4.4),
                             (116,side*17,6.1,3.9),(130,side*17,.2,.2)],plate,trim,wire=trim)
            lock(m,bone,[p(side*16,0,115),p(side*21,0,112),
                         p(side*25,0,108),p(side*28,0,101)],
                 [3.9,3.6,2.3,.25],trim,ACROSS,.87)
            for s,_ in SIDES:
                path = [p(side*x,s*d,z) for x,d,z in
                        ((13,4.4,100),(16,4.49,107),(17,4.,114),(17,3.,118))]
                m.sweep(bone,path,[.2,.76,1.,.21],trim,n=7,steps=2)
    m.pivot('Impact',p(0,0,119) if focus else p(0,0,146),orb if focus else bone)


def axe(m, bone, base, plate, trim):
    p = frame(base)
    shaft(m,bone,p,-34,109,6.1,trim,socket=77)
    # The bit sweeps through (-55,96). The two cheeks meet along a true
    # cutting edge, with a second reflective step below the dark socket.
    profile = [(57,-32,-31.76,.13),(66,-44,-29.52,3.8),(72,-48.3,-28,4.8),
               (79,-52,-20.9,5.44),(80,-52.36,-19,5.67),(83,-53.47,-2,6.3),
               (89,-54.62,7,7.5),(96,-55,7,7.73),(99,-54.94,7,7.67),
               (104,-54.61,-11,6.26),(110,-53.62,-29,5.12),(113,-53,-34,4.57),
               (118,-51.5,-40,3.72),(129,-46,-45.76,.13)]
    steel = mix(plate,STEEL,.59)
    shade = mix(plate,INK,.52)
    half = [(0,0,STEEL_EDGE,1.22),(.029,.084,STEEL_EDGE,1.21),
            (.154,.404,STEEL_EDGE,1.06),(.202,.483,STEEL_EDGE,1.02),
            (.214,.502,steel,.74),(.242,.507,shade,.55),(.27,.564,steel,.87),
            (.367,.731,steel,1.16),(.481,.838,steel,1.03),(.65,.932,plate,.98),
            (.78,1.,plate,.94),(.89,.98,plate,.87),(.97,.92,plate,.98),
            (.99,.86,steel,1.13),(1,.65,steel,.87),(1,0,plate,.71)]
    cuts = half+[(u,-d,c,v) for u,d,c,v in half[-2:0:-1]]
    n = len(cuts)
    first = len(m.coords)
    for i,(z,x,back,r) in enumerate(whet(profile,3)):
        row = len(m.coords)
        # Keep the grind continuous when the back of the head flares
        # abruptly into the socket. It tapers with the bit, not the cheek.
        span = back-x
        grind = .202*(44*(1.-((z-93)/36)**2)+.24)
        for t,d,dye,v in cuts:
            u = grind*t/.202 if t<.202 else grind+(span-grind)*(t-.202)/.798
            flash = .94+.11*cos(z*.23+t*3.6)+.12*(z-93)/36
            m.vertex(p(x+u,-r*d,z),dye,bone,v*flash)
        if i:
            m.band(row-n,n)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(row,row+n)))
    for s,_ in SIDES:
        # A flaring steel cheek with two rivets. Lift the spine just
        # enough for the return on the uprights to stay visible.
        q = side_frame(p(-16,8.3*s,94),s)
        panel(m,bone,q,[(-18,13),(-17.34,7),(-16,.4),(-15,-13),(-7,-10),(3,-8),
                        (10,-8.4),(17,-9),(18,9),(11,7.7),(1,7),(-8,8.45)],
              plate,trim,7,.11,2.14)
        for j in (-9,5):
            m.oval(bone,q(j,0,3.2),(2.28,1.46,2.28),trim,n=8)
        for top in (-1,1):
            path = [q(x,z*top,d) for x,z,d in
                    ((-12.6,6.6,1.23),(-8.2,4.61,1.87),(-1,3.64,2.16),(7,4.2,1.78),(11,5,1.4))]
            m.sweep(bone,path,[.21,.77,1.,.64,.19],mix(steel,trim,.56),n=7,steps=2)
    lock(m,bone,[p(0,0,93),p(12,0,93),p(24,0,97),p(35,0,109)],
         [10.8,9.,5.1,.23],plate,ACROSS,1.1)
    for s,_ in SIDES:
        path = [p(x,s*d,z) for x,d,z in
                ((2,10.3,96),(9,9.54,94),(17,7.48,94.8),(24,5.,97),(32,1.34,105))]
        m.sweep(bone,path,[.3,1.16,1.39,1.,.22],mix(steel,trim,.54),n=8,steps=3)
    binding(m,bone,p,77,10.2,6.2,trim)
    binding(m,bone,p,103,10.5,6.8,trim)
    loft(m,bone,p,[(109,0,7.7,7.7,.51),(110.1,0,8.37,8.37,.67),
                   (111,0,9.57,9.57,1.18),(112,0,9.8,9.8,1.1),
                   (114,0,9.,9.,1.),(118,0,5.6,5.6,.96,steel),(121,0,.57,.57,1.13,steel)],
         plate,16,.86,lambda i,a,x,y,z,col,v:(x,y,z,col,v*(.97+.23*cos(6*a))))


def hammer(m, bone, base, heavy, plate, trim, glow, frost):
    p = frame(base)
    shaft(m,bone,p,-34,114,6.4,trim,socket=67)
    binding(m,bone,p,67,11.6,7.6,plate)
    binding(m,bone,p,72,13.6,5,trim)
    shade = mix(plate,INK,.47)
    steel = mix(plate,STEEL_EDGE,.29)
    if heavy:
        # The broad striking face is centred on the original impact marker.
        # A broad lip protects the two narrower turned bands. The peen is
        # faceted along its length; the striking face stays dead flat.
        t = frame(p(0,0,97),ACROSS,UP,-FRONT)
        def ribs(i,a,x,y,z,col,value):
            if -27<z<-15 or z>27:
                value *= .91+.24*cos(8*a)
            return x,y,z,col,value*(1+.16*sin(3*a+.067*z))
        loft(m,bone,t,[
            (-40,0,9.4,9.4,.87,steel),(-39.83,0,10.7,10.7,.76,plate),
            (-39.74,0,11.2,11.2,.71,shade),(-39.88,0,12.,12.,1.12,steel),
            (-40,0,14,14,.85,steel),(-40,0,17,17,.97,steel),
            (-39.64,0,18.4,18.4,1.1,steel),(-38,0,21,21,1.23,steel),
            (-36,0,21,21,.92),(-35,0,20.72,20.72,.74,shade),
            (-34,0,21,21,.89),(-33.63,0,21.13,21.13,.68,trim),
            (-32,0,22,22,1.13,trim),(-29.36,0,22,22,.91,trim),
            (-28,0,21.87,21.87,1.15,trim),(-27.5,0,21.43,21.43,.87,trim),
            (-26,0,18.7,18.7,.57,shade),(-23,0,17.55,17.55,.89),(-17,0,16.1,16.1,.94),
            (-16,0,16,16,.59,shade),(-14,0,19.39,19.67,.83),
            (-12,0,20,21,1.21,steel),(-10,0,20,21,.93),
            (11,0,20,21,.89),(13,0,20,21,1.06,steel),(17,0,16,16,.71),
            (19,0,15,15,.62,shade),(22,0,16,16,.86),
            (24,0,17,17,1.18,trim),(27,0,17,17,.95,trim),
            (28,0,16.84,16.84,1.21,trim),(29,0,15.67,15.67,.56,shade),
            (31,0,14.3,14.3,.93),(38,0,7,7,1.11,steel),
            (44,0,1.,1.,.85,steel)],plate,24,.61,ribs)
        for s,_ in SIDES:
            q = side_frame(p(0,s*20.1,97),s)
            panel(m,bone,q,[(-14,13),(-14.74,8),(-15,-11),(-14.2,-13.58),
                            (0,-23),(13.3,-13.6),(14,-12),(14,12.3),(13.5,13.4),(0,22)],
                  mix(plate,INK,.31),trim,9,.113,3.14)
            setting(m,bone,lambda x,z,d:q(x,z,d+2.8),8.8,14,4.7,glow,trim)
            for sign in (-1,1):
                m.sweep(bone,[q(sign*x,z,d) for x,z,d in
                         ((1,-16,1.32),(9.91,-6,1.4),(10.4,1,1.58),
                          (8.11,10.14,1.4),(2,16,1.21))],
                        [.23,.84,1.05,.78,.2],steel,n=7,steps=2)
    else:
        core = plate if frost else Coat('Wood', 0x744031)
        tip = steel if frost else mix(core,IVORY,.23)
        def staves(i,a,x,y,z,col,value):
            # A stave catches light up one side. Keep the spike bases
            # dark to separate them from the hoops at gameplay size.
            groove = cos(12*a)
            return x,y,z,col,value*(.95+.16*groove+.11*sin(a*5-.12*z))
        loft(m,bone,p,[(69,0,7,7,.56),(73,0,14,14,.79),(76,0,18,18,.77),
                       (85,0,21.39,21.39,.73),(91,0,22,22,.88),
                       (99,0,22,22,.98),(106,0,21.4,21.4,.77),(114,0,20.6,20.6,.68),
                       (117,0,19.13,19.13,.88),(121,0,16.4,16.4,1.14),
                       (124,0,13,13,1.06),(125,0,10,10,1.04,tip),
                       (126,0,5,5,.86,tip)],core,24,.93,staves)
        for z in (77,107):
            binding(m,bone,p,z,23.2,8.1,plate)
            binding(m,bone,p,z+6,23.5,2.5,trim)
            # Recessed stave nails at the centre of the broad iron return.
            for j in range(6):
                a = tau*(j+.5)/6
                m.oval(bone,p(23.01*cos(a),23.01*sin(a),z+3.42),(1.6,1.6,1.52),
                       mix(steel,trim,.42),n=8)
        for j in range(6):
            d = V((cos(tau*j/6),sin(tau*j/6),0))
            q = p(0,0,95)
            seat = frame(q,UP.cross(d),UP,d)
            loft(m,bone,seat,[(18,0,8,8,.52),(21,0,9,9,.75,shade),
                 (22.2,0,8.95,8.95,1.16,steel),(23.5,0,8.4,8.4,1.09),
                 (24.4,0,8.,8.,.77,shade),(25,0,7.14,7.14,1.19,trim)],plate,16,.91)
            fluted(m,bone,[q+d*16,q+d*26,q+d*34+UP*2,q+d*43+UP*4],
                   [7.7,6.7,4,.23],plate,glow if frost else STEEL_EDGE,n=10,steps=2,rings=2)


def weapons(m, palm, base, style, plate, rim, glow, kind):
    v = lambda x,z: base+V((x,0,z))
    # A steel cheek or iron hoop can share a dye with the wearer's leather armor.
    if m.material(plate) == 'Leather':
        plate = Coat('Iron' if style == 'club' else 'WornSteel', plate)
    glow = Coat('Crystal', glow)
    if style=='fist':
        m.pivot('Impact',v(-20,1),palm)
    elif style in ('focus','fork'):
        m.pivot('Channel' if style=='focus' else 'Pike',v(0,4),palm)
        polearm(m,palm,base,style=='focus',plate,rim,glow)
    elif style in ('cleaver','sabre'):
        m.pivot('Cutlass',v(0,21),palm)
        sword(m,palm,base,style,plate,rim,glow)
        m.pivot('Impact',v(-9,113),palm)
    else:
        m.pivot('Maul',v(0,81),palm)
        if style=='axe':
            axe(m,palm,base,plate,rim)
        else:
            hammer(m,palm,base,style=='maul',plate,rim,glow,kind=='ice')
        m.pivot('Impact',v(-39,97),palm)


def shield(m, bone, center, plate, trim, cloth, style, glow):
    # A rounded buckler for brigands, a tapering kite for the guard. In
    # profile, the layered shoulder and weapon remain clear of the far hand.
    small = style in ('kerchief','pirate','raider','skull')
    q = frame(center+FRONT*8, -ACROSS, UP, FRONT)
    if small:
        outline = [(33*cos(tau*j/16),35*sin(tau*j/16)) for j in range(16)]
    else:
        outline = [(-36,24),(-32,-4),(-21,-26),(0,-48),(21,-26),(32,-4),
                   (36,24),(24,34),(0,42),(-24,34)]
    panel(m,bone,q,outline,plate,trim,15,.11,9.)
    r = lambda x,z,d=0:q(x,z,d+8.4)
    panel(m,bone,r,[(-21,6),(-14,-10),(0,-25),(14,-10),(21,6),(0,21)],cloth,trim,8,.1)
    gem(m,bone,lambda x,z,d:r(x,z,d+3),10,15,plate if small else glow,trim,5)
    for s,_ in SIDES:
        segment(m,bone,center+ACROSS*s*14,center+ACROSS*s*14+V((12,-15,0)),
                [(0,4,.43),(1,4,.8)],HIDE,9)


def grip(m, bone, hand, s, f, palette):
    """The palm cups the axis of the shaft. Tendons cross the knuckles."""
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    bare = style in ('tusk','raider','fur','stag','rot','devil','fin','crest','wraps')
    thin = build=='bones'
    claws = weapon=='fist'
    mailed = style in ('helm','horns','crown','boneking') and not thin
    size = min(1.23, f)*(1.18 if claws else 1.)
    leather = mix(plate,HIDE,.55) if mailed else Coat('Leather', HIDE)
    dye = skin if bare or thin else leather
    p = frame(hand, -FRONT*size, ACROSS*size, UP*size)
    def point(x,y,z):
        return p(x,y*s,z)
    loft(m,bone,p,[(-12,4,6,6,.61),(-10,4,9,8,.71),(-6,5,10,9,.91),
                   (3,4,10,10,1.08),(9,3,9,10,1.1),(12,3,6,7,.87)],
         dye,16,.72)
    for j in range(4):
        z = 9.33-6.05*j-.13*j*j
        tip = -12.8+1.39*abs(j-1.2)
        if claws:
            path = [point(6,7,z),point(-5,9,z+1),point(-12+j,7,z+.5),point(-17+j,3,z-.9),
                    point(-18+j,1,z-3),point(-16+j,-3,z-4.4)]
        else:
            path = [point(5,8,z),point(-5,9,z+.6),point(tip+1,7,z),point(tip-1,1,z-.9),
                    point(tip+1,-6,z-.8),point(-6,-8,z-.7)]
        r = (2.9 if thin else 3.72-.12*j)*size
        m.sweep(bone,path,[r*1.29,r*1.04,r*.91,r*.96,r*.86,r*.68],dye,10,2,UP)
        if claws and not thin:
            mid = path[1]
            stroke(m,bone,path[0]+ACROSS*s*1.3,mid+ACROSS*s*6.7,path[2]+ACROSS*s*1.4,
                   2.3,dye,mix(dye,IVORY,.28),ACROSS*s,bend=.59,n=5)
        if mailed or thin:
            q = side_frame(point(-6,12,z+.4),s,UP,size)
            panel(m,bone,q,[(-5,1),(-4,-2),(4,-2),(6,1),(3,3),(-3,3)],
                  plate if mailed else skin,rim if mailed else mix(skin,INK,.31),3,.08,.34)
        elif claws and style!='wraps':
            fluted(m,bone,[path[3],point(-21+j,3,z-1.7),point(-23+j,1,z-5),point(-21+j,0,z-9)],
                   [r*.86,r*.81,r*.47,.2],Coat('Horn', 0x804331),IVORY,n=8,steps=2,rings=2)
        elif j in (1,2):
            stroke(m,bone,path[1],point(2,13,z),point(12,8,z-2),1.7,
                   dye,mix(dye,IVORY,.14),ACROSS*s,bend=.56,n=5)
    thumb = [point(10,-4,1),point(6,-9,6),point(-2,-11,10),
             point(-9,-10,11),point(-14,-7,8),point(-15,-4,6)]
    m.sweep(bone,thumb,[r*1.78,r*1.62,r*1.41,r*1.23,r*1.15,r*.8],dye,11,2,UP)
    if not bare and not thin:
        q = side_frame(point(5,11,1),s,UP,size)
        panel(m,bone,q,[(-5,9),(-6,-8),(2,-10),(9,-5),(8,6),(0,10)],
              plate if mailed else mix(dye,INK,.25),rim if mailed else LACE,4,.115,1.4)
        m.oval(bone,q(1,1,2.4),(2.,1.5,2.),rim,n=8)


def laced_cuff(m, bone, a, b, s, size, color, rim, plated=True, leg=False):
    """Taper to the wrist or ankle. A returned lip catches light at each end."""
    r = size
    segment(m,bone,a,b,[(.08,r*.78,.52),(.13,r,.97),(.2,r*1.02,1.04),(.34,r,.89),
                        (.74,r*.76,.85),(.81,r*.75,.71),(.85,r*.82,1.1),(.92,r*.77,.79),
                        (.95,r*.59,.47)],color,18)
    for i,radius in ((.16,1.05),(.79,.84)):
        segment(m,bone,a,b,[(i-.04,r*radius*.97,.71),(i-.02,r*radius,1.11),
                            (i+.036,r*radius,1.),(i+.06,r*radius*.96,.67)],
                rim if plated else HIDE,16)
    # Center of the plate rides the outer plane. The broad top protects
    # the elbow on the arm and turns into a raised poleyn on the leg.
    f = min(1.25,r/18)
    q = side_frame(a.lerp(b,.46)+ACROSS*(s*r*.94),s,a-b,f)
    if plated:
        outline = ([(-18,13),(-12,1),(-6,-18),(3,-23),(10,-11),(14,6),
                    (12,18),(0,25)] if leg else
                   [(-16,14),(-12,-5),(-5,-20),(2,-23),(13,-10),(17,15),(5,23),(-6,20)])
        panel(m,bone,q,outline,color,rim,11,.115,2.8)
        ridge = lambda x,z,d=0:q(x-2,z+1,d+2)
        panel(m,bone,ridge,[(-6,8),(-3,-5),(0,-18),(6,9),(0,18)],
              mix(color,STEEL_EDGE,.19),mix(color,STEEL_EDGE,.44),4,.13,1.3)
        for u in (-9,9):
            m.oval(bone,q(u,11,2.5),(2,1.6,2),rim,n=8)
    else:
        panel(m,bone,q,[(-13,12),(-7,-17),(6,-19),(12,-7),(15,14),(1,19)],
              mix(color,HIDE,.68),BRONZE,10,.11,1.7)
        # One continuous thong pulls the wrist and elbow eyelets tight.
        # Leave open leather in the middle so the loop reads in profile.
        for z in (11,-11):
            m.oval(bone,q(0,z,1.34),(1.93,1.3,1.96),BRONZE,n=7)
        for side in (-1,1):
            path=[q(0,11,1.6),q(6.4*side,1,1.97),q(0,-11,1.57)]
            m.sweep(bone,path,[.94,1.38,.82],LACE,7,2)
        m.sweep(bone,[q(0,-11,1.58),q(-4,-10,1.89),q(-5,-6,1.91)],
                [.92,1.21,.67],mix(Textile('Braid', LACE),HIDE,.23),7,2)


def bindings(m, bone, a, b, width, cloth, strips=4):
    # Broad, visibly overlapping linen. The seam line is formed by the
    # cloth profile, so the arm can't poke through the teeth of the overlap.
    def edge(i,angle,x,y,t,color,value):
        return x,y,t+.045*sin(angle+i*.13),color,value
    courses = [(-.11,width*.81,.58)]
    for j in range(strips):
        t = j/strips
        radius = width*(1.32-.51*t)
        dye = mix(cloth,HIDE,.12*(j%3))
        courses += [(t-.032,radius*.95,.61,dye),(t,radius,1.16,dye),
                    (t+.165,radius*.93,.91,dye),(t+.208,radius*.9,.78,dye)]
    courses.append((1.09,width*.66,.61))
    segment(m,bone,a,b,courses,cloth,18,.85,edge)


def plumage_dye(style, cloth):
    return Coat('Feather' if style == 'crest' else 'Fur', cloth)


def mantle(m, bone, shoulder, s, f, palette):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    light = style in ('kerchief','rot','crest','fin','veil')
    leather = style in ('kerchief','raider','tusk','rot')
    beast = style in ('tusk','raider','devil')
    arcane = build in ('mage','ghost','coil')
    crowned = style in ('horns','crown','boneking','helm')
    size = min(f,1.28)*(.82 if light or build=='imp' else .94 if arcane else 1.)
    p = frame(shoulder, -FRONT*size, ACROSS*size, UP*size)
    color = mix(plate,HIDE,.43) if leather else plate
    edge = mix(rim,HIDE,.32) if leather else rim
    if style in ('fur','stag'):
        cloth = Coat('Fur', cloth)
        for j in range(6):
            x = -17+j*7
            q = p(x,s*9,17-abs(j-3)*2)
            end = q+V((12,j*s,-51+3*abs(j-2)))
            stroke(m,bone,q,q+V((0,29*s,-9)),end,13,cloth,mix(cloth,IVORY,.53),
                   ACROSS*s,bend=.93)
            lock(m,bone,[q,q+V((1,s*13,-9)),q+V((6,s*17,-22)),end],
                 [7,11,9,.2],mix(cloth,skin,.32),ACROSS,.96)
        return
    # No spherical caps. Each lame has its own angled flange and rolled lip.
    for j in range(3 if crowned else 2):
        shift = -18+j*10
        span = 18+j*4
        def lip(i,a,x,y,z,c,v):
            drop = (-.15*abs(y)-.18*x if crowned else -.2*abs(y)-.07*x)
            z += drop + 1.7*sin(a*3)
            y += s*(4+j*1.5)
            return x,y,z,c,v
        dye = color if j else mix(color,INK,.35)
        loft(m,bone,p,[(shift,0,span-3,span-4,.51),
                       (shift+1,0,span,span-1,.89,dye),
                       (shift+2,0,span+.4,span,1.12,edge),
                       (shift+4,0,span,span-1,1.03,edge),
                       (shift+5,0,span-1,span-2,.68,dye),
                       (shift+14,1,span-4,span-5,1.13,dye),
                       (shift+19,2,span-11,span-12,.88,dye)],dye,22,.78,lip)
    if not crowned:
        loft(m,bone,p,[(0,1,24,21,.58),(7,1,25,22,1.),(14,2,23,19,1.13),
                       (19,2,17,13,1.18),(22,2,8,7,1.)],color,20,.83)
    q = side_frame(p(1,s*(30 if crowned else 26),4),s,UP,size)
    if leather:
        outline = [(-23,-3),(-14,-12),(-1,-16),(13,-12),(24,-5),(19,9),(5,17),(-14,12)]
        panel(m,bone,q,outline,color,edge,17,.089)
        for j in (-14,14):
            m.oval(bone,q(j,2,2.4),(2.6,1.7,2.6),rim,n=8)
        if beast:
            for j in (-1,1):
                base = q(9*j,9,0)
                fluted(m,bone,[base,base+V((4*j,s*8,6)),base+V((10*j,s*11,16)),
                               base+V((14*j,s*12,24 if j>0 else 16))],
                       [6.8,5.4,3.4,.25 if j>0 else 2.3],Coat('Horn', 0x815338),IVORY,n=10,steps=2)
        else:
            m.sweep(bone,[q(-6,5,3),q(-1,-3,4),q(6,5,3)],[1.5,2.5,1.4],LACE,n=8,steps=2)
    elif arcane or style in ('crest','fin'):
        for i in range(3):
            a = q(-16+i*5,-9+i*6,-3)
            c = q(24+i*5,3+i*8,2-i*4)
            stroke(m,bone,a,q(9,3+9*i,8),c,9.,color,edge,ACROSS*s,bend=.74,leaf=True)
        gem(m,bone,lambda x,z,d:q(x-9,z,d+3.5),6.7,10,eye,edge,4.1)
    else:
        outline = [(-25,2),(-15,-12),(-3,-19),(15,-12),(26,2),(17,13),(4,21),(-15,13)]
        panel(m,bone,q,outline,color,edge,16,.117,4.)
        if style=='pirate':
            for j in range(3):
                v = q(-9+j*9,3,4.3)
                stroke(m,bone,v,v+V((3,7*s,-14)),v+V((6,4*s,-25+j*2)),4.5,
                       BRONZE,rim,ACROSS*s,bend=.9)
            gem(m,bone,lambda x,z,d:q(x,z+5,d+5),8.5,7.9,cloth,rim,3)
        elif crowned:
            for j in range(2):
                a = q(4*j-5,7+j*4,-5)
                stroke(m,bone,a,q(19,16+j*11,4),q(31+j*5,23+j*11,-1),
                       9.,color,mix(edge,STEEL_EDGE,.16),ACROSS*s,bend=.77,leaf=True)
            if style=='horns':
                panel(m,bone,lambda x,z,d:q(x,z,d+4),
                      [(-14,4),(-9,-9),(3,-12),(14,4),(3,14)],mix(color,INK,.34),edge,4,.09)
                m.sweep(bone,[q(5,12,7),q(-5,3,8),q(4,1,8),q(-7,-10,7)],
                        [.29,2.9,2.4,.25],eye,n=9,steps=2)
            else:
                gem(m,bone,lambda x,z,d:q(x-2,z,d+4.1),9.5,13.5,eye,edge,4)
        else:
            panel(m,bone,lambda x,z,d:q(x,z,d+4),
                  [(-10,0),(-4,-11),(2,-7),(9,4),(2,12),(-7,9)],cloth.dye if isinstance(cloth, Textile) else cloth,edge,6,.16)
            for j in (-1,1):
                m.oval(bone,q(4*j,2,7),(2.42,1.87,2.8),eye,n=8)


def arm(m,s,side,chest,palette,f,thin,low,kind):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    shoulder=chest+V((-4,38*s*f,1))
    elbow=shoulder+V((6 if s<0 else -4,s*11,-45 if not low else -34))
    hand=elbow+V((-49 if not low else -37,3*s,14 if s<0 else 23))
    name=m.bone('Bicep'+side,shoulder,elbow,'Chest')
    fore=m.bone('Elbow'+side,elbow,hand,name)
    palm=m.bone('Hand'+side,hand,hand+FRONT*20,fore)
    bare = style in ('raider','tusk','devil','fur','stag','rot','wraps','crest','fin')
    size = 7.5 if thin else (13.4 if low else 16)*f
    dye = cloth if style=='wraps' else skin if thin or bare else mix(cloth,INK,.22)
    r = size
    segment(m,name,shoulder,elbow,[
        (-.23,.52*r,.62),(-.08,.94*r,.81),(.16,1.13*r,1.09),(.35,1.12*r,.92),
        (.49,.98*r,.94),(.77,.82*r,.82),(.93,.68*r,.68),(1.1,.52*r,.56)],
        dye,18,.87)
    segment(m,fore,elbow,hand,[
        (-.13,r*.57,.64),(.02,r*.72,.91),(.17,r*.88,1.09),(.37,r*.9,1.),
        (.64,r*.69,.87),(.81,r*.58,.82),(1.05,r*.44,.59)],dye,16,.82)
    if bare and style not in ('wraps','fur','stag'):
        q = side_frame(shoulder,s,shoulder-elbow)
        v = q(-.5*r,-8,.57*r)
        stroke(m,name,v,q(-r,-19,1.12*r),q(-.54*r,-37,.56*r),
               r*.53,skin,mix(skin,IVORY,.16),ACROSS*s,bend=.91)
        stroke(m,name,q(.2*r,-1,.57*r),q(.64*r,-23,1.11*r),q(.5*r,-38,.52*r),
               r*.5,skin,mix(skin,INK,.11),ACROSS*s,bend=.85)
    if style=='wraps':
        bindings(m,name,shoulder,elbow,r,cloth)
        bindings(m,fore,elbow,hand,r*.91,cloth)
    else:
        if s<0 or style not in ('raider','tusk','rot','kerchief'):
            mantle(m,name,shoulder,s,f,palette)
        if not thin:
            metal = not bare and style!='kerchief'
            if style in ('fur','stag','fin','crest','devil','rot'):
                if style not in ('fur','stag'):
                    segment(m,fore,elbow,hand,[(.09,r*.89,.68),(.19,r,.89,rim),
                            (.66,r*.8,1.),(.72,r*.81,.92,rim),(.82,r*.68,.69)],plate,15)
                for i in range(4):
                    a = elbow.lerp(hand,.81-i*.07)+V((0,r*s*.61,i*5-8))
                    b = a+V((17,r*s*.69,3))
                    c = elbow+V((7+i*2,r*s*.58,i*10-12))
                    color = plumage_dye(style, cloth) if style in ('fur','stag','crest') else plate
                    edge = mix(color,IVORY,.38) if style in ('fur','stag') else rim
                    stroke(m,fore,a,b,c,8.4,color,edge,ACROSS*s,bend=.94,leaf=style=='fin')
            else:
                laced_cuff(m,fore,elbow,hand,s,r*1.09,plate if metal else HIDE,rim,metal)
        else:
            segment(m,fore,elbow,hand,[(.37,8,.58),(.41,10,1.,rim),(.78,8,1.),
                                       (.8,9,1.,rim),(.91,7,.62)],cloth,14)
    grip(m,palm,hand,s,f,palette)
    if s<0:
        weapons(m,palm,hand,weapon,plate,rim,eye,kind)
    elif build in ('guard','broad') or style in ('skull','kerchief'):
        center=hand+V((-12,15,0))
        guard=m.pivot('Guard',center,palm)
        shield(m,guard,center,plate,rim,RANKS[kind][1],style,eye)


def boot(m, bone, ankle, s, f, palette):
    """A broad grounded sole and a raised instep. The rest sole stays at -1 cm."""
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    p = frame(ankle,-FRONT*f,ACROSS*f,UP)
    claw = style in ('fur','stag','devil','tusk','crest','rot','wraps')
    if build=='bones' or claw:
        bare = style!='wraps'
        dye = skin if bare else cloth
        loft(m,bone,p,[(-18,-11,18,9,.46),(-17,-11,21,12,.65),(-14,-10,22,12,.87),
                       (-10,-8,21,11.2,1.11),(-6,-4,16,10.9,1.08),
                       (0,0,11,10,.81),(5,0,9,8,.68)],dye,18,.81)
        if build=='bones':
            # Separate the metatarsals from the heel with a bound leather sole.
            loft(m,bone,p,[(-18,-11,21,12,.55),(-17,-11,23,13,1.,HIDE),
                           (-15,-11,23,13,.87),(-14,-11,22,12,.63)],SOLE,16,.7)
            segment(m,bone,p(-6,0,-11),p(-6,0,0),
                    [(0,13,.8),(.18,14,.92,rim),(.67,13,1.),(1.,10,.63)],HIDE,16)
        count = 4 if build=='bones' else 3
        for j in range(count):
            y = (j-(count-1)*.5)*(6 if count==4 else 7.8)
            x = -32+abs(y)*.49
            pos = p(x,y,-11)
            radius = (3.1 if count==4 else 4.3)*f
            lock(m,bone,[p(-16,y*.7,-9),p(x+6,y,-10),pos,
                         p(x-4,y,-12),p(x-6,y,-14.5)],
                 [radius,radius*1.13,radius,radius*.79,radius*.52],
                 dye,ACROSS,.81)
            if claw and bare:
                fluted(m,bone,[pos,p(x-5,y,-12),p(x-8,y,-14),p(x-10,y,-16.3)],
                       [3.1,2.3,1.7,.21],HORN,IVORY,n=8,steps=2,rings=2)
        if style not in ('wraps','crest') and build!='bones':
            segment(m,bone,p(-1,0,-7),p(-1,0,4),[(.28,12,.63),(.51,12.6,1.08),
                    (.83,12.4,.91),(1.,11.6,.75)],Coat('Leather', mix(HIDE,plate,.23)),16)
        return
    # The heel stays under the ankle. Only the toe and outsole extend forward.
    plated = style in ('crown','helm','horns','fin')
    leather = Coat('Leather', mix(HIDE,plate,.21))
    loft(m,bone,p,[(-18,-11,23.5,12,.43),(-16.5,-11,25,13.5,.71),
                   (-14,-11,25,13.8,.9),(-13.3,-11,24.8,13.6,1.1,HIDE),
                   (-12.2,-11,24.3,13.3,.7),(-11.9,-11,23,13,.72)],SOLE,24,.64)
    loft(m,bone,p,[(-13,-11,23.7,12.8,.59),(-10,-11,24,13.15,.83),
                   (-6,-10,23.6,12.95,1.12),(-3,-7,20,12.2,1.16),
                   (1,-4,15.4,11.65,.95),(5,0,11.5,11.6,.93),
                   (10,0,10.4,10.2,.78)],leather,24,.75)
    if plated:
        loft(m,bone,p,[(-13,-23,13,13.2,.71),(-11,-23,13.5,13.7,1.12,rim),
                       (-9.9,-23,13.5,13.7,.91),(-6,-22,13.6,13.2,1.14),
                       (-2,-18,11.7,11.7,1.16),(1,-14,8,10,.93)],plate,18,.66)
    else:
        for x in (-16,-8):
            m.sweep(bone,[p(x,-12,-9),p(x,-10,-3),p(x+1,0,2+(x+16)*.54),
                          p(x,10,-3),p(x,12,-9)],[.8,1.45,1.62,1.45,.8],
                    HIDE if x==-8 else mix(leather,LACE,.31),n=7,steps=2,axis=FRONT)
    q = side_frame(p(-.5,12.2*s,-4),s,UP,min(f,1.1))
    panel(m,bone,q,[(-7,2),(-5,-5),(6,-4),(9,2),(2,8),(-4,6)],
          plate if plated else leather,rim if plated else BRONZE,5,.14,.93)
    m.oval(bone,q(0,1,1.86),(2.24,1.65,2.24),rim,n=8)


def leg(m,s,side,spine,f,thin,low,palette):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    a=spine+V((s*4,s*16*f,0))
    knee=V((-25+s*29,s*22*f,51 if not low else 36))
    ankle=V((3+s*35,s*25*f,17))
    name=m.bone('Leg'+side,a,knee)
    shin=m.bone(name+'Shin',knee,ankle,name)
    foot=m.bone(name+'Foot',ankle,ankle+FRONT*31,shin)
    bare = style in ('tusk','fur','rot','devil','stag','crest','wraps')
    radial = 6.6 if thin else (12.8 if low else 16.3)*f
    color = cloth if style=='wraps' else skin if thin or bare else Textile('MilledWool', mix(plate,INK,.57)[0])
    if style in ('raider','kerchief','pirate'):
        color = mix(cloth,INK,.61)
    plated = style in ('helm','horns','crown','fin','raider','pirate') or build=='guard'
    r = radial
    segment(m,name,a,knee,[
        (-.13,.82*r,.65),(.08,1.13*r,.79),(.32,1.17*r,1.04),(.56,1.06*r,.97),
        (.68,.96*r,.84),(.88,.82*r,.91),(1.,.8*r,.87),(1.12,.63*r,.67)],color,18,.82)
    segment(m,shin,knee,ankle,[
        (-.15,.61*r,.66),(0,.79*r,.87),(.26,.86*r,1.08),(.42,.89*r,1.),
        (.66,.75*r,.79),(.84,.57*r,.91),(1.13,.51*r,.69)],color,16,.81)
    if style in ('tusk','devil','rot','crest','kerchief','raider','pirate') and not thin:
        segment(m,name,a,knee,[
            (.04,r*1.13,.54),(.28,r*1.21,1.03),(.47,r*1.17,.85),
            (.55,r*1.13,.91),(.57,r*1.16,1.12,HIDE),(.66,r*1.08,.81,HIDE),
            (.68,r*1.04,.65)],mix(cloth,INK,.42),16,.82)
    if thin:
        m.sweep(shin,[knee+V((0,4*s,0)),knee.lerp(ankle,.57)+V((4,7*s,0)),ankle+ACROSS*s*3],
                [4.1,2.3,3.1],skin,n=9,steps=2)
        lock(m,name,[knee+V((-2,0,8)),knee+FRONT*5,knee+V((-2,0,-6))],
             [4.,7.,3.],skin)
        segment(m,shin,knee,ankle,[(.51,8,.78),(.56,8.4,1.,rim),(.79,7.2,.78),
                                   (.84,7.1,1.,rim)],HIDE,12)
    elif style=='wraps':
        bindings(m,name,a,knee,r,cloth)
        bindings(m,shin,knee,ankle,r*.97,cloth)
    elif style in ('fur','stag','crest'):
        plumage = plumage_dye(style, cloth)
        for j in range(4):
            start = knee+V((-12+j*8,s*11,9+3*sin(j)))
            middle = knee.lerp(ankle,.47)+V((-17+j*10,s*28,0))
            end = ankle+V((-26+j*13,s*13,-5+j*2+5*cos(j)))
            stroke(m,shin,start,middle,end,13,plumage,mix(plumage,IVORY,.34),
                   ACROSS*s,bend=.78,leaf=style=='crest')
    elif not low:
        if plated:
            laced_cuff(m,shin,knee,ankle,s,r*1.01,plate,rim,True,True)
            q = side_frame(knee+V((-4,r*s,3)),s,knee-ankle,min(f,1.19))
            panel(m,shin,q,[(-16,7),(-11,-5),(0,-13),(11,-6),(14,7),(5,14),(-8,13)],
                  mix(plate,STEEL,.27),rim,15,.13,2.35)
            m.oval(shin,q(0,1,3.12),(3.3,2.4,3.3),rim,n=9)
        else:
            dye = HIDE if not bare else Coat('Leather', mix(HIDE,plate,.21))
            segment(m,shin,knee,ankle,[
                (.21,r*.94,.64),(.27,r*1.03,1.1),(.42,r*.96,.87),
                (.72,r*.79,.74),(.94,r*.74,.86),(1.06,r*.67,.56)],dye,17)
            for t,rr in ((.31,1.06),(.78,.85)):
                segment(m,shin,knee,ankle,[(t-.07,rr*r,.7),(t-.05,rr*r,1.11),
                        (t+.04,rr*r*.98,1.),(t+.08,rr*r*.91,.83)],plate,14)
                v = knee.lerp(ankle,t)+ACROSS*s*(rr*r)
                m.oval(shin,v,(2.7,1.9,2.7),rim,n=8)
            q = side_frame(knee+ACROSS*s*r*.79,s,UP,min(f,1.1))
            panel(m,shin,q,[(-13,3),(-9,-9),(3,-12),(12,-4),(10,6),(0,12)],
                  dye,plate,11,.16)
    boot(m,foot,ankle,s,f,palette)


def robe(m, spine, palette):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    bone=m.pivot('Robe',spine-UP*6)
    # Bell-shaped folds, fluted all the way down to a broken hem. A narrow
    # facing folds under the skirt rather than exposing a flat cut end.
    def pleat(i,a,x,y,z,c,v):
        t = 1.-i/9
        k = .43*sin(7*a+2.1*t)+.51*sin(10*a+1.5*t)+.16*cos(14*a)
        x -= t*7.1*k*cos(a)
        y -= t*7.1*k*sin(a)
        z += t*t*(5.2*sin(4*a+.81)+4.1*sin(7*a)+4.2)
        return x,y,z,c,v*(1+.36*k)
    p = frame(spine)
    loft(m,bone,p,[
        (-87,29,31,35,.42),(-86,30,40,45,.69),(-83,29,41,46,.9,plate),
        (-80,28,40,45,1.21,rim),(-78,27,40,45,.67,plate),
        (-72,25,39,43,.81),(-58,19,36,40,.88),(-38,9,30,34,1.),
        (-17,3,25,29,.94),(-2,0,25,26,.68),(7,0,24,23,.58)],cloth,56,.97,pleat)
    for s,_ in SIDES:
        for j in range(3):
            a = p(-13+j*15,17*s,-4)
            b = a+V((3,22*s,-51))
            c = a+V((32+j*6,19*s,-86+9*j))
            stroke(m,bone,a,b,c,16,plate if j==0 else cloth,rim,
                   ACROSS*s,leaf=True,bend=.67)


def serpent(m, spine, palette):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    path=[spine,(18,0,66),(45,-8,31),(81,-26,25),(105,-57,19),(79,-77,16),(28,-85,16),(-13,-83,31)]
    chain=[]
    for i,(a,b) in enumerate(zip(path,path[1:])):
        part=m.bone('Snake'+str(i),a,b,chain[-1] if chain else 'Body')
        chain.append(part)
    radii = [28,32,29,24,22,17,11,2]
    m.sweep(chain+[chain[-1]],path,radii,skin,24,5)
    for i in range(2,7):
        a,b = V(path[i]),V(path[i+1])
        for j in range(2):
            q = a.lerp(b,.36*j)
            segment(m,chain[i],q,q.lerp(b,.41),
                    [(0,radii[i]*.96,.62),(.36,radii[i]*1.07,1.11),
                     (.48,radii[i]*1.06,1.,rim),(1.,radii[i]*.89,.83)],plate,18)
    stroke(m,chain[-1],path[-2],(-9,-83,38),(-35,-74,63),13,plate,eye,-ACROSS,leaf=True)


def chestpiece(m, spine, sternum, chest, h, palette, f, low, thin):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    exposed = style in ('raider','tusk','fur','stag','fin','rot','devil')
    heavy = style in ('crown','helm','horns') or build=='guard'
    if thin:
        m.sweep(['Body','Chest','Chest','Chest'],[spine,sternum,sternum+UP*23,h+UP*9],
                [9,7,8,8],skin,n=12,steps=4)
        for s,_ in SIDES:
            for i in range(5):
                j = i-2
                width = 29+j*1.9
                a = sternum+V((9,0,6.7*i))
                lock(m,'Chest',[a,a+V((6,.56*width*s,3)),a+V((-5,width*s,2)),
                                a+V((-28,width*s,-2)),a+V((-37,7*s,-5))],
                     [3.2,3.7,3.1,2.63,2.35],skin,UP,1.21)
            stroke(m,'Chest',chest+V((-16,0,9)),chest+V((-25,24*s,19)),
                   chest+V((-4,41*s,14)),5,skin,IVORY,FRONT,bend=.95)
        loft(m,'Chest',frame(sternum),[(-7,-25,4,4,.72),(1,-26,5.5,6,1.),
                                      (19,-27,6,7,.91),(27,-25,5,11,1.1)],skin,12)
        return
    dye = skin if exposed else plate if heavy else cloth
    width = f*(.87 if low else 1.)
    body = frame(spine,-FRONT*width,ACROSS*width,UP*(.78 if low else 1.))
    neck = (h.x-spine.x)/width
    def torso(i,a,x,y,z,c,v):
        # The centre of the rib cage is slightly concave. The planes above
        # the midriff turn into each shoulder, with a warm upper key.
        t = max(0,cos(a))
        if i in (5,6,7,8,9):
            bulge = (1.-abs(7.5-i)*.34)
            x -= bulge*(5*t-4.2*t**28)
            z += bulge*(2.1*abs(sin(a)) - 1.6*t**23)
        return x,y,z,c,v*(1.-.16*t**22+.06*sin(6*a))
    rows = [(-14,1,22,24,.73),(-3,0,24,29,.88),(7,-1,23,28,.78),
            (15,-3,22,25,.67),(25,-6,23,27,.84),(31,-8,24,30,.91),
            (37,-9,26,35,.96),(46,-10,28,39,1.16),(53,-10,27,40,1.2),
            (60,-9,23,35,1.04),(65,-9,21,28,.94),(70,neck*.71,16,19,.81),
            (75,neck*.93,14,15,.69),(82,neck,12,11,.58)]
    loft(m,['Body']*3+[blend('Body','Chest',.32),blend('Body','Chest',.72)]+['Chest']*9,
         body,rows,dye,32,.89,torso)
    m.sweep('Chest',[chest+V((2,0,-4)),chest+UP*11,h+UP*2,h+UP*11],
            [16*f,19*f,15*f,12*f],skin if exposed else mix(dye,INK,.42),16,2)
    if heavy:
        def flange(i,a,x,y,z,c,v):
            return x,y,z+4.1*sin(a)**2+1.5*sin(a*4),c,v
        for j in range(3):
            z = 17+j*8.9
            rx,ry = 24+j*2.35,29+j*3.7
            loft(m,'Chest',body,[
                (z,-6-j,rx-1,ry-1,.48), (z+.9,-6-j,rx,ry,.89,rim),
                (z+2.5,-6-j,rx+.6,ry+.6,1.08,rim),
                (z+3.2,-6-j,rx+.8,ry+.8,.89),
                (z+8,-7-j,rx+1.4,ry+2.3,1.08)],plate,24,.77,flange)
        q = frame(body(-40,0,46),-ACROSS*width,UP,FRONT)
        panel(m,'Chest',q,[(-23,10),(-18,0),(0,-16),(18,0),(23,10),(0,14)],
              mix(plate,STEEL_EDGE,.13),rim,13,.12,4.)
        gem(m,'Chest',lambda x,z,d:q(x,z+2,d+4),8.3,12,eye,rim,4)
    elif exposed:
        for s,_ in SIDES:
            a = body(-34,3*s,48)
            stroke(m,'Chest',a,body(-47,s*23,50),body(-19,37*s,54),
                   12*width,skin,mix(skin,IVORY,.2),FRONT,bend=.83)
            for j in range(2):
                stroke(m,'Chest',body(-24,s*26,45-6*j),body(-22,34*s,37-5*j),
                       body(-12,s*28,29-6*j),5*width,skin,
                       mix(skin,INK,.21),ACROSS*s,bend=.79)
    # A diagonal baldric avoids the same horizontal gold bands on every rank.
    if not heavy and style not in ('fur','stag','wraps','fin'):
        path = [body(-21,-20,13),body(-31,-15,29),body(-40,-7,42),
                body(-42,5,51),body(-34,21,61),body(-19,27,68),
                body(1,27,66),body(12,18,54),body(19,9,31),body(20,-5,13)]
        m.sweep(['Body']+['Chest']*8+['Body'],path,[(7.5,3.1)]*len(path),
                HIDE,n=12,steps=2)
        q = frame(body(-44,2,49),(-ACROSS+UP).normalized(),(UP+ACROSS).normalized(),FRONT)
        panel(m,'Chest',q,[(-8,-7),(8,-7),(8,7),(-8,7)],HIDE,rim,6,.25,1.2)
    if style in ('kerchief','pirate','veil','hood','wraps','rot','raider') or heavy:
        for i in range(2):
            a = h+V((5,0,-18+i*6))
            loft(m,'Chest',frame(a),[
                (-1,1,23*f,26*f,.54),(2,1,26*f,27*f,.96),
                (6,2,26*f,27*f,1.15),(9,2,22*f,24*f,.79)],
                cloth if i else mix(cloth,INK,.24),24,.9,
                lambda k,t,x,y,z,c,v:(x,y,z+3*sin(3*t+i)-cos(t)*6,c,v))


def sash(m, waist, f, palette):
    skin,cloth,plate,rim,eye,style,weapon,build = palette
    p = frame(waist, -FRONT*f, ACROSS*f, UP)
    def belt(i,a,x,y,z,c,v):
        return x,y,z+1.53*sin(a)-1.2*cos(2*a),c,v
    color = Coat('Leather', mix(HIDE,plate,.23))
    loft(m,'Body',p,[(-19,2,20,24,.71),(-13,1,25,29,.97),(-5,0,26,30,1.),
                      (1,0,25,30,.72),(7,-2,26,29,.73),(12,-3,24,27,.47)],
         mix(cloth,INK,.41),24,.76)
    loft(m,'Body',p,[(-4,0,25,30,.51),(-2,0,27,32,.97),
                     (0,0,27,32,1.16,BRONZE),(1,0,27,32,.78),
                     (9,-1,26,31,1.),(10,-1,26.5,31.5,1.09,BRONZE),
                     (12,-2,25,30,.76)],color,26,.78,belt)
    q = frame(p(-28,0,4), -ACROSS,UP,FRONT)
    panel(m,'Body',q,[(-12,8),(-12,-6),(-1,-11),(12,-6),(12,8),(0,11)],color,rim,7,.22)
    gem(m,'Body',lambda x,z,d:q(x,z,d+3),4.4,5.8,plate,rim)
    for s,_ in SIDES:
        if style not in ('wraps','rot','stag','fur','skull','hood','veil','boneking'):
            # The tassets stop above the flexing thigh and hang from the belt.
            q = side_frame(p(-5,33*s,-9),s,UP,min(f,1.22))
            panel(m,'Body',q,[(-14,8),(-11,-7),(0,-16),(11,-8),(14,6),(9,12),(-8,12)],
                  plate if style not in ('kerchief','crest','tusk','devil') else cloth,rim,11,.09)
            m.sweep('Body',[q(-9,2,2.7),q(-1,-6,3.3),q(8,2,2.7)],[.86,1.8,.88],
                    mix(rim,IVORY,.16),n=7,steps=2)
        q = side_frame(p(9,34*s,1),s,UP,min(f,1.17))
        dye = mix(color,HIDE,.45)
        panel(m,'Body',q,[(-8,6),(-8,-7),(0,-12),(8,-9),(8,6),(1,8)],
              dye,mix(dye,IVORY,.24),10,.08,1.5)
        panel(m,'Body',lambda x,z,d:q(x,z+4,d+2.1),
              [(-8,3),(-7,-2),(0,-6),(8,0),(7,5)],dye,BRONZE,4,.12,.87)
        m.oval('Body',q(0,1,4),(2.,1.51,2.1),rim,n=8)


def tails(m, bone, origin, s, cloth, rim, long, cape, torn):
    """Closed folded panels. The curved hem trails clear of knees and heels."""
    length = (119 if long else 105) if cape else (78 if long else 53)
    n = 24 if cape else 15
    # Lay the front edge over the shoulder, then fan the rear edge out
    # behind the hips. Every fold is supported by the existing coat joint.
    def point(t,u,d):
        wave = sin(2.5*pi*u+.9*t)+.57*sin(5.5*pi*u-t)
        hem = t**4*((sin(2.5*pi*u+.5)**2)*8.+(6 if torn else 2.4)*sin(6*pi*u))
        if cape:
            x = 1+75*t**1.9 +15*sin(pi*t) - (12+38*t)*u + 5.5*wave
            y = -29+u*(42+12*t)+5*sin(t*2.3)+wave*4
            x += d
        else:
            x = -16+13*t+(u-.23)*(29+17*t)+5*wave
            y = -1.5+6.5*sin(t*2.1)+3.9*wave+2*u
            y += d
        drop = -length*t + hem + 4*u + (0 if cape else 13*t*u*u)
        return origin+V((x,s*y,drop))
    start = len(m.coords)
    count = 2*(n+1)
    for i,t in enumerate((0,.08,.19,.34,.49,.64,.77,.87,.925,.94,.959,.985,1.)):
        row = len(m.coords)
        path = [(j/n,1) for j in range(n+1)] + [(1-j/n,-1) for j in range(n+1)]
        if (s>0)==cape:
            path.reverse()
        for u,sign in path:
            thickness = (2.8 if cape else 2.17)*(1.-.67*t)
            value = (.72+.32*sin(2.6*t)+.19*sin(2.5*pi*u+.9*t))*(1 if sign==1 else .79)
            edge = (i in (9,10) or u>.97) and not torn
            dye = mix(cloth,INK,.24) if u>.92 or i in (8,11) else cloth
            m.vertex(point(t,u,thickness*sign),rim if edge else dye,bone,value)
        if i:
            m.band(row-count,count)
    m.faces.append(tuple(reversed(range(start,start+count))))
    m.faces.append(tuple(range(row,row+count)))


def fighter(m,kind):
    skin,cloth,plate,rim,eye,style,weapon,build=RANKS[kind]
    plain_plate, plain_rim = plate, rim
    plate,rim=paint_metal(plate),paint_metal(rim)
    fabric = {'fur':'Fur', 'wraps':'Linen', 'veil':'Velvet', 'crown':'Velvet', 'hood':'Velvet'}
    m.materials.update({skin:'Skin', cloth:fabric.get(style, 'Wool'),
                        plate:'Leather' if style in ('kerchief','raider','tusk','rot') else 'WornSteel',
                        rim:'Gold' if rim == GOLD else 'Bronze', eye:'Rune', HIDE:'Leather',
                        SOLE:'Rawhide', BONE:'Bone', art.BONE:'Bone', IRON:'Iron',
                        BRONZE:'Bronze', BRASS:'Bronze', STEEL_EDGE:'Steel', LACE:'Braid'})
    m.materials[plain_plate] = m.materials[plate]
    if plain_rim == BONE:
        m.materials[rim] = 'Bone'
    elif kind == 'ice':
        m.materials[rim] = 'Ice'
    m.materials[plain_rim] = m.materials[rim]
    plate, rim = Coat(m.materials[plate], plate), Coat(m.materials[rim], rim)
    brute=build in ('broad','giant')
    big=build=='giant'
    thin=build=='bones'
    floating=build in ('ghost','mage','wing')
    snake=build=='coil'
    f=1.4 if big else 1.23 if brute else .85 if thin else 1.
    low=build=='imp'
    level=63 if low else 86 if snake else 94 if big else 90
    spine=V((9,0,level))
    sternum=V((-2,0,level+33))
    h=V((-28 if brute else -17,0,level+(84 if big else 73 if not low else 47)))
    m.bone('Body',spine,sternum,'Root')
    m.bone('Chest',sternum,h)
    own='Chest'
    skull(m,h,skin,cloth,plate,rim,eye,style,kind)
    if build=='wing':
        from .flight import wings
        wings(m,own,sternum+UP*19,False,cloth,0xffdd94,plate,.84)
    if build=='ghost':m.pivot('Spectral',spine+UP*15)
    if low or style=='devil':
        from .flight import wings
        wings(m,own,sternum,True,cloth,rim,plate,.61 if low else .75)
    waist=spine+UP*7
    chest=sternum+UP*(22 if big else 15)
    # The same swatch colours crests, shield fields and wild hair.
    # Only garment panels carry the weave through mix().
    if style != 'fur':
        garment = {'wraps':'WashedLinen', 'veil':'CutVelvet', 'crown':'CutVelvet'}
        cloth = Textile(garment.get(style, 'MilledWool'), cloth)
    palette=(skin,cloth,plate,rim,eye,style,weapon,build)
    chestpiece(m,spine,sternum,chest,h,palette,f,low,thin)
    sash(m,waist,f,palette)
    torn = style in ('rot','stag','devil','fur','skull','tusk','raider')
    for s,side in SIDES:
        b=m.bone('Coat'+side,waist+V((14,s*20,6)),waist+V((39,s*28,-47)))
        if not thin:
            tails(m,b,waist+V((14,s*25*f,6)),s,cloth,rim,floating,False,torn)
        if style in ('hood','veil','crown','helm','pirate','boneking','horns','kerchief'):
            a=chest+V((12,27*s,11))
            b=m.bone('Cape'+side,a,a+V((31,4*s,-58)),own)
            tails(m,b,a,s,cloth,rim,big or floating,True,torn)
    if floating and build!='wing':
        robe(m,spine,palette)
    elif snake:
        serpent(m,spine,palette)
    else:
        for s,side in SIDES:
            leg(m,s,side,spine,f,thin,low,palette)
    for s,side in SIDES:
        arm(m,s,side,chest,palette,f,thin,low,kind)
