"""Author the Storm Reef legend in a clean background Blender process.

Run blender -b --factory-startup --python-exit-code 1 --python Unreal/Tools/storm_leviathan.py
The head faces -X. Artwork is in centimeters at the shoal rig's bind scale.
"""
from math import cos, sin, pi, tau
from pathlib import Path
import sys

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from bestiary.skin import ACROSS, FRONT, SIDES, UP, Skin, V, blend, pigment
from bestiary.gouache import stroke, fluted
from bestiary.bloom import satin, tint
from bestiary.astral import bezel


# Storm clouds over a turquoise sea. Keep light in narrow channels, not the skin.
INK = 0x0c182d
DEEP = 0x142545
INDIGO = 0x233863
SLATE = 0x36537a
SEA = 0x155861
TIDE = 0x16757d
FOAM = 0x69b7af
BELLY = 0x91b9b3
IVORY = 0xffe1aa
MOUTH = 0x361527
GUM = 0x702739
BRONZE = (0x8e4932, .72, .27, 0.)
BRASS = (0xe3983e, .65, .32, 0.)
GOLD = (0xffce73, .61, .28, .025)
SPARK = (0x64e9fa, .76, 0., .9)
LIGHTNING = (0xc6fcff, .78, 0., 2.7)


def rig(m):
    # Same articulation and unit/axis references as tide.shoal('leviathan').
    m.bone('Body', (17,0,98), (-29,0,99), 'Root')
    m.bone('Keel', (-12,0,99), (-67,0,98))
    m.bone('Head', (-67,0,98), (-127,0,98), 'Keel')
    spine = [(20,0,98), (64,0,94), (108,0,91), (145,3,101), (175,8,118)]
    parent = 'Body'
    for i,(a,b) in enumerate(zip(spine,spine[1:])):
        parent = m.bone('Fluke'+str(i), a, b, parent)
    m.bone('Chin', (-63,0,90), (-120,0,71), 'Head')
    m.pivot('Impact', (-141,0,92), 'Head')
    m.pivot('Hook', (-145,0,95), 'Head')
    m.pivot('Crown', (-61,0,130), 'Head')
    for s,side in SIDES:
        m.bone('Fin'+side, (-28,s*31,89), (14,s*66,67), 'Keel')
        m.bone('Fan'+side, (14,s*66,67), (68,s*91,45), 'Fin'+side)
        m.pivot('Eye'+side, (-98,s*41,114), 'Head')
        m.pivot('Gills'+side, (-55,s*37,102), 'Keel')
        m.bone('Barb'+side, (-131,s*26,98), (-137,s*57,49), 'Head')
        m.bone('BarbTip'+side, (-137,s*57,49), (-70,s*74,32), 'Barb'+side)


# X, sweep center Y/Z, width, dorsal & ventral depths. Heavier in the
# shoulders and a compressed tail stock support a powerful sideways beat.
SECTIONS = [
    (-83,0,98,31,31,28), (-54,0,101,46,41,48), (-24,0,101,53,47,54),
    (5,0,99,55,51,54), (37,0,96,51,48,48), (68,0,93,41,41,39),
    (98,0,92,29,32,29), (124,1,95,19,21,19), (146,3,102,13,14,12),
    (169,7,114,9,12,9), (182,8,120,3,5,4)
]


def section(x):
    for i,(a,b) in enumerate(zip(SECTIONS,SECTIONS[1:])):
        if x <= b[0]:
            t = max(0., (x-a[0])/(b[0]-a[0]))
            p,n = SECTIONS[max(0,i-1)], SECTIONS[min(i+2,len(SECTIONS)-1)]
            return tuple(a[k] + t*(b[k]-a[k]) + .5*t*(1-t)*(
                (2*a[k]-b[k]-p[k])*(1-t) + (2*b[k]-a[k]-n[k])*t) for k in range(1,6))
    return SECTIONS[-1][1:]


def shell(x, angle, s, lift=0.):
    y,z,w,h,d = section(x)
    return V((x,y+s*(w+lift)*cos(angle),z+((h if sin(angle)>0 else d)+lift)*sin(angle)))


def attachment(x):
    bone = 'Keel'
    for center,width,next_bone in [(-12,19,'Body'), (20,13,'Fluke0'), (64,16,'Fluke1'),
                                    (108,15,'Fluke2'), (145,15,'Fluke3')]:
        if x < center-width:
            break
        if x <= center+width:
            return blend(bone, next_bone, .5+.5*(x-center)/width)
        bone = next_bone
    return bone


def body(m):
    n = 48
    first = len(m.coords)
    xs = [a[0]+(b[0]-a[0])*i/6 for a,b in zip(SECTIONS, SECTIONS[1:]) for i in range(6)]
    for j,x in enumerate(xs+[SECTIONS[-1][0]]):
        start = len(m.coords)
        for k in range(n):
            a = tau*k/n
            h = sin(a)
            paint = (INK if h>.8 else DEEP if h>.26 else SEA if h>-.22 else
                     TIDE if h>-.5 else FOAM if h>-.72 else BELLY)
            m.vertex(shell(x,a,1), paint, attachment(x), .89+.19*h+.063*cos(.23*x+7*a))
        if j:
            m.band(start-n,n)
    m.faces.extend([tuple(reversed(range(first,first+n))), tuple(range(start,start+n))])


def scale(m,s,x,angle,width,arc,paint):
    # Each overlapping scute wraps the surface. A low shadow rim, a chamfer
    # and a raised ridge catch the key light without a wet plastic highlight.
    outline = [(1.,0.), (.56,.57), (-.14,1.), (-.74,.94), (-.95,.5),
               (-1.,0.), (-.95,-.5), (-.74,-.94), (-.14,-1.), (.56,-.57)]
    if s>0:
        outline.reverse()
    count = len(outline)
    for i,(r,lift,col) in enumerate(((1.,.2,INK), (.96,2.,DEEP), (.86,3.3,paint), (.47,4.7,paint))):
        start = len(m.coords)
        for u,v in outline:
            w = x+u*r*width
            a = angle + arc*v*r - .055*u
            # An eroded leading edge, with warm traces of the storm crest.
            if i==2:
                dye=tint(paint,FOAM if angle<.85 else BRASS[0],.14+.29*max(u,0))
            elif i==3:
                dye=tint(paint,FOAM,.11*max(v,0))
            else:
                dye=col
            m.vertex(shell(w,a,s,lift),satin(dye,.67),attachment(w),.93+.26*v+.12*u)
        if i:
            m.band(start-count,count)
    tip = m.vertex(shell(x,angle,s,5.5),paint,attachment(x),1.18)
    for i in range(count):
        m.faces.append((start+i,start+(i+1)%count,tip))


def flank(m,s):
    for row,(angle,xs,colors) in enumerate([
        (1.05, [-32,-2,26,54,80,103,122,138], (DEEP,INDIGO,SLATE)),
        (.59, [-16,15,44,71,95,116,133,148], (INDIGO,SLATE,INDIGO)),
        (.18, [1,31,59,84,106,125,141], (SEA,INDIGO,SEA)),
        (-.24, [18,49,78,103,124], (TIDE,SEA,TIDE))
    ]):
        for i,x in enumerate(xs):
            w = min(18., 6.8+section(x)[2]*.24)
            scale(m,s,x,angle+.036*sin(i*1.7),w,.265,colors[(row+i)%3])
    # Broken lightning follows the lateral line. The light narrows as it
    # travels down the tail, with both edges weighted to the same spine.
    for points in [[(-19,.30,0), (8,.13,3.5), (28,.27,3), (23,.09,4), (58,.27,.1)],
                   [(49,.04,0), (76,.17,2.4), (71,.01,3.), (96,.24,1.6), (119,.11,.1)],
                   [(121,.10,0), (138,.32,1.4), (155,.08,.3)]]:
        for i,(x,a,w) in enumerate(points):
            p = shell(x,a,s,5.9)
            start = len(m.coords)
            for d in (-1,0,1):
                m.vertex(p+UP*(max(.1,w)*d)+ACROSS*(s*(1-abs(d))),SPARK,attachment(x),1.-.25*abs(d))
            if i:
                for j in (start,start+1):
                    face = (j-3,j,j+1,j-2)
                    m.faces.append(face if s<0 else face[::-1])

def sail(m,bones,rays,size=1.):
    """A fan of curved spines joined by scalloped, two-sided webbing."""
    def along(ray,t):
        a,b,c = ray
        return a*(1-t)**2 + b*(2*t*(1-t)) + c*t*t

    def bend(t):
        return blend(*bones, min(1.,max(0.,3*t-1))) if isinstance(bones,tuple) else bones

    points = [tuple(map(V,ray)) for ray in rays]
    for a,b in zip(points,points[1:]):
        # Tighten the web between the long tips and paint a pale worn edge.
        for face in (-1,1):
            for i in range(13):
                for j in range(7):
                    v = j/6
                    t = i/12*(.94-.22*sin(pi*v)**.85)
                    p,q = along(a,t),along(b,t)
                    normal = (along(a,t+.01)-p).cross(q-p).normalized()
                    pos = p.lerp(q,v) + normal*(size*face*(.19+sin(pi*v)))
                    # Fine, irregular rays converge on the cast spine. Keep
                    # both sides shaded when the web folds past the camera.
                    color=tint(DEEP,TIDE,.07+.86*t)
                    color=tint(color,FOAM,.81 if i==12 else .35 if i==11 else .06)
                    line=cos(v*pi*5+.19*sin(11*t))
                    pos+=normal*(.91*face*line*sin(pi*v))
                    k=m.vertex(pos,satin(color,.72),bend(t),.76+.24*sin(pi*v)+.28*t+.18*line)
                    if i and j:
                        quad = (k-8,k-1,k,k-7)
                        m.faces.append(quad if face>0 else quad[::-1])
    for i,ray in enumerate(points):
        p = [along(ray,j/3) for j in range(4)]
        w = size*(1.25 if i==0 else .86)
        link = [bones[0],bones[0],bones[1],bones[1]] if isinstance(bones,tuple) else bones
        m.sweep(link,p, [w*6,w*4.8,w*2.8,.28],BRASS if i==0 else INDIGO,13,5)
        if i==0:
            m.sweep(link,[a+UP*(b*w) for a,b in zip(p,[4,4.1,2.3,0])],
                    [1.8*w,1.45*w,1.1*w,.16],GOLD,9,5)
        else:
            bone = bones[1] if isinstance(bones,tuple) else bones
            m.horn(bone,p[2],along(ray,.84),p[3],3.2*w,SPARK if i==1 else BRASS,11)


def fins(m):
    sail(m,'Crown',[
        [(-91,0,127),(-84,0,186),(-39,0,211)],
        [(-73,0,130),(-42,0,180),(-7,0,190)],
        [(-49,0,132),(-15,0,160),(22,0,165)]
    ],1.2)
    sail(m,'Body',[
        [(-4,0,142),(26,0,190),(72,0,194)],
        [(18,0,141),(63,0,171),(84,0,174)],
        [(36,0,138),(62,0,153),(90,0,153)]
    ])
    sail(m,'Fluke1',[
        [(77,0,123),(101,0,156),(140,0,157)],
        [(91,0,116),(122,0,133),(142,0,134)]
    ],.76)
    # Forked caudal fin. Two lobes make the breach read in silhouette.
    for s,h in ((1,1.),(-1,.86)):
        sail(m,'Fluke3',[
            [(151,4,105),(166,5,116+s*62*h),(224,4,116+s*92*h)],
            [(158,5,111),(187,6,116+s*44*h),(223,6,116+s*57*h)],
            [(165,6,114),(198,8,116+s*26*h),(217,8,116+s*34*h)],
            [(170,7,117),(191,8,116+s*6*h),(201,8,117)]
        ],h)
    for s,side in SIDES:
        sail(m,('Fin'+side,'Fan'+side),[
            [(-37,s*39,85),(-11,s*85,33),(71,s*112,17)],
            [(-28,s*36,91),(12,s*76,54),(89,s*105,45)],
            [(-23,s*35,98),(26,s*67,63),(78,s*92,66)]
        ],1.17)

def jaws(m):
    # A heavy, blunt ram of a snout, undercut so the mouth reads when closed.
    m.sweep('Head',[(-42,0,106),(-68,0,108),(-96,0,111),(-121,0,107),
                    (-141,0,103),(-149,0,97)],
            [(37,35),(48,39),(43,27),(35,19),(24,14),(10,5)],SEA,36,6)
    m.sweep('Head',[(-47,0,120),(-78,0,130),(-105,0,128),(-135,0,115),(-149,0,100)],
            [(33,19),(40,19),(29,12),(22,7),(5,3)],INDIGO,27,5)
    m.sweep('Head',[(-77,0,120),(-98,0,130),(-127,0,112),(-148,0,102)],
            [(22,20),(18,13),(14,10),(5,5)],SLATE,21,5)
    m.horn('Head',(-109,0,129),(-103,0,154),(-84,0,170),14,BRASS,19)
    m.sweep('Head',[(-71,0,91),(-107,0,90),(-134,0,92),(-143,0,96)],
            [(37,17),(37,8),(22,6),(15,3)],MOUTH,24,5)
    m.oval('Head',(-78,0,82),(22,35,25),MOUTH,-.09,24)
    m.sweep('Chin',[(-50,0,90),(-77,0,72),(-108,0,62),(-134,0,65),(-146,0,73)],
            [(36,19),(43,22),(36,16),(26,11),(9,5)],TIDE,30,5)
    m.sweep('Chin',[(-56,0,70),(-86,0,55),(-112,0,51),(-139,0,61)],
            [(27,14),(34,13),(30,8),(12,5)],BELLY,25,5)
    # Sculpt the tongue into the mouth floor itself. The two curved folds
    # taper into the gingiva, so a deep pitch cannot expose a flat end cap.
    start = len(m.coords)
    n,steps = 40,7
    m.sweep('Chin',[(-61,0,82),(-91,0,78),(-117,0,72),(-137,0,76),(-144,0,74)],
            [(35,14),(39,10),(32,7),(19,5),(4,1)],MOUTH,n,steps)
    tint = pigment(GUM)[0]
    for i in range(start,len(m.coords)):
        row,k = divmod(i-start,n)
        up = -sin(tau*k/n)
        if up < .71:
            continue
        u = row/(4*steps)
        weight = sin(pi*u)**.82 * ((up-.71)/.29)**.75
        fold = min(1.,abs(m.coords[i].y)/5.)
        m.coords[i].z += weight*(2.6+2.8*fold)
        for c in range(3):
            base = m.colors[4*i+c]
            m.colors[4*i+c] = base + weight*(tint[c]*(.8+.32*fold)-base)
    for s,side in SIDES:
        for i,(x,y,z,length) in enumerate([
                (-138,16,93,12),(-130,25,94,30),(-120,30,92,12),(-110,34,91,10),
                (-100,37,90,18),(-90,38,91,10),(-81,39,89,8)]):
            w = 6.4 if i==1 else 3.8
            m.horn('Head',(x,y*s,z+4),(x-2,(y+2)*s,z-length*.51),
                   (x+4,(y+1)*s,z-length),w,IVORY,13)
            base = 72+max(0,i-2)*1.4
            m.horn('Chin',(x+4,y*s,base),(x+3,(y+1)*s,base+7),
                   (x+5,(y+2)*s,base+(17 if i==2 else 11)),3.7,IVORY,12)
        m.sweep('Head',[(-145,s*15,97),(-130,s*28,95),(-109,s*36,94),(-87,s*41,93),(-73,s*39,99)],
                [3,4.8,4.1,4.7,.2],TIDE,13,5)
        m.sweep('Head',[(-137,s*24,100),(-129,s*31,98),(-111,s*39,98),(-89,s*45,96)],
                [.2,1.7,1.5,.15],FOAM,11,5)
        m.sweep('Chin',[(-144,s*13,74),(-134,s*24,70),(-112,s*35,65),(-85,s*40,70),(-59,s*40,88)],
                [3,4.8,7,11,9],SEA,16,5)
        m.sweep('Chin',[(-144,s*13,70),(-125,s*27,64),(-102,s*34,57),(-68,s*38,75)],
                [1,3,4,.2],FOAM,11,5)
        m.horn('Chin',(-100,s*33,55),(-77,s*43,44),(-57,s*43,48),9,BRASS,14)
        m.sweep('Chin',[(-136,s*24,69),(-116,s*33,66),(-91,s*43,64),(-63,s*46,81)],
                [.18,2.3,3.4,.22],FOAM,13,5)
        m.horn('Chin',(-116,s*32,64),(-121,s*39,77),(-117,s*42,86),5.8,IVORY,14)
        # Twin flared nostrils on the crest of the muzzle.
        m.oval('Head',(-133,s*23,111),(9,6,6),TIDE,-.38,17)
        m.oval('Head',(-136,s*27,112),(5,2,3),INK,-.38,15)
        m.sweep('Head',[(-147,s*13,103),(-129,s*24,116),(-110,s*28,131),(-88,s*33,143)],
                [1.2,3.5,6,.25],BRASS,12,5)


def mix(a,b,t):
    t = min(1.,max(0.,t))
    return sum(int((a>>k&255)*(1-t)+(b>>k&255)*t)<<k for k in (0,8,16))


def gaze(m,bone,s):
    """The eye itself, a clear dome with an iris around a slit. Its low roughness tells the hide material that it is an eye."""
    rings,n = 12,48
    along,rise = V((cos(.32),0,sin(.32))),V((-sin(.32),0,cos(.32)))
    middle = V((-100,s*49.6,114))
    for j in range(rings+1):
        r = max(j/rings,.004)
        start = len(m.coords)
        for i in range(n):
            a = tau*i/n
            # An almond with a point at each corner.
            x,z = 13.4*r*cos(a),6.1*r*sin(a)*(1-.32*abs(cos(a))**3)
            d = (x*x+z*z)**.5
            slit = abs(x)/(1.15*max(.02,1-(z/5.2)**2)**.7)
            # Broad colors for the plain surface. The hide material paints
            # the threads over them.
            color,glow = (0x35b9cf,.6) if d<5.4 else (0x123c44,.1)
            if slit<1.:
                color,glow = 0x010204,0.
            bulge = 5.2*(1-r*r)**.5 if r<1 else 0.
            m.vertex(middle+along*x+rise*z+ACROSS*(s*bulge),(color,.12,0.,glow),bone)
        if j:
            for i in range(n):
                k = (i+1)%n
                a,b,c,d = start-n+i,start-n+k,start+k,start+i
                m.faces.append((a,b,c,d) if s>0 else (d,c,b,a))


def face(m,s,side):
    # Deep eye socket, a wedge of lightning and a black slit under a
    # stepped brow.
    eye = 'Eye'+side
    m.oval('Head',(-96,s*40,113),(23,10,14),INK,.31,24)
    m.oval(eye,(-98,s*45,114),(17,7,7.2),INK,.32,25)
    gaze(m,eye,s)
    m.sweep('Head',[(-117,s*36,114),(-101,s*44,123),(-78,s*43,135),(-43,s*39,150)],
            [4,(10,11),(13,12),1],DEEP,18,6)
    m.sweep('Head',[(-116,s*38,116),(-101,s*50,126),(-77,s*50,140),(-39,s*43,159)],
            [1.2,5.2,8,.2],BRASS,15,5)
    m.sweep('Head',[(-112,s*42,122),(-90,s*52,138),(-62,s*47,149),(-39,s*43,159)],
            [.5,2.2,2.9,.18],GOLD,10,5)
    m.sweep('Head',[(-106,s*41,104),(-87,s*48,106),(-69,s*52,117),(-35,s*50,131)],
            [4,9,11,.3],TIDE,16,5)
    m.sweep('Head',[(-94,s*46,98),(-74,s*51,104),(-56,s*55,114)],
            [1.5,3,.3],FOAM,11,5)
    fluted(m,'Head',[(-85,s*38,134),(-68,s*46,149),(-41,s*56,164),(-9,s*62,175)],
           [11,10,6,.22],INDIGO,FOAM,n=20,steps=6,rings=6)
    for j in range(3):
        a=(-83+j*11,s*(38+j*2),133-j*5)
        b=(-62+j*9,s*(59+j*2),144-j*6)
        c=(-24+j*6,s*(57-j),159-j*9)
        stroke(m,'Head',a,b,c,8.6,INDIGO,FOAM if j!=1 else BRASS[0],
               ACROSS*s,bend=.62,leaf=True)
    for j in range(5):
        m.oval('Head',(-119+j*3.2,s*(37+1.17*j),109+2.4*j),
               (1.18,1.27,.81),FOAM if j%2 else SPARK,.34,n=9)
    m.horn('Head',(-78,s*47,140),(-50,s*62,163),(-9,s*62,175),4.3,GOLD,13)
    m.sweep('Head',[(-104,s*46,105),(-86,s*54,108),(-65,s*62,120),(-49,s*55,124)],
            [.16,2.7,3.4,.2],FOAM,11,5)
    m.sweep('Head',[(-88,s*55,104),(-77,s*61,108),(-64,s*63,118)],
            [.2,1.7,.23],SPARK,10,4)
    m.horn('Head',(-108,s*41,121),(-115,s*43,129),(-110,s*43,140),5.,SLATE,13)
    # Vents open behind the cheek. Only the rigid outer opercula move.
    gill = 'Gills'+side
    m.oval('Keel',(-41,s*45,103),(22,7,29),INK,-.27,23)
    for j in range(3):
        x,y = -60+13*j, s*(47+3*j)
        m.sweep(gill,[(x-6,y*.75,131),(x+4,y,118),(x+7,y+s*3,104),(x+1,y*.93,81)],
                [1.2,6,6.3,.55],SLATE if j==0 else SEA,14,5)
        m.sweep('Keel',[(x+4,y,126),(x+10,y+s*4,114),(x+12,y+s*5,100),(x+7,y,89)],
                [.25,2.5,2,.2],SPARK,11,5)
        stroke(m,gill,(x-4,y*.82,127),(x+14,y+s*8,108),(x+6,y,82),
               6.7,INDIGO,FOAM,s*ACROSS,bend=.94,leaf=True)
    # Barbs are independently weighted, with a hanging brass collar and
    # an arcing split tip to retain their shape in a hard turn.
    a,b = 'Barb'+side,'BarbTip'+side
    path = [(-131,s*26,98),(-153,s*43,79),(-137,s*57,49),
            (-101,s*70,30),(-66,s*75,31),(-40,s*77,45)]
    m.sweep([a,a,a,b,b,b],path,[4.7,4,3.4,3,2,.35],BRASS,14,6)
    m.sweep(a,[(-135,s*31,96),(-143,s*37,91),(-148,s*39,87)],
            [5,6,4.7],GOLD,14,3)
    m.sweep(a,[(-154,s*44,77),(-154,s*46,72),(-152,s*49,67)],
            [4.5,5,4.3],BRONZE,13,3)
    m.sweep(a,[(-154,s*45,75),(-154,s*46,72),(-153,s*47,69)],
            [4.9,5.6,5.2],GOLD,13,2)
    bezel(m,a,V((-154,s*50,72)),5.6,3.8,GOLD,DEEP,SPARK,s,n=10,aspect=1.15)
    for j in range(3):
        p=V((-85+j*8,s*(72+j),31))
        stroke(m,b,p,p+V((18,s*7,2)),p+V((32,s*6,13+j*4)),2.8,
               SEA,FOAM,ACROSS*s,bend=1.06)
    m.horn(b,(-83,s*73,30),(-54,s*77,31),(-40,s*77,45),3.1,SPARK,12)


def sculpt():
    m = Skin("StormLeviathan")
    rig(m)
    body(m)
    fins(m)
    jaws(m)
    for s,side in SIDES:
        flank(m,s)
        face(m,s,side)
    return m


def export():
    if not bpy.app.background:
        raise RuntimeError("Run Blender in a dedicated background process.")
    output = Path(__file__).resolve().parents[1] / 'Art' / 'Sculpt'
    output.mkdir(parents=True,exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = .01
    scene.view_settings.view_transform = 'Standard'
    scene.render.engine = 'BLENDER_WORKBENCH'
    shade = scene.display.shading
    shade.color_type = 'VERTEX'
    shade.light = 'STUDIO'
    shade.studio_light = 'paint.sl'
    shade.show_specular_highlight = False
    shade.show_cavity = True
    shade.cavity_type = 'BOTH'
    shade.show_shadows = True
    model = sculpt()
    model.export(output,0)
    bpy.ops.wm.save_as_mainfile(filepath=str(output / (model.name+'.blend')),compress=True)


if __name__ == '__main__':
    export()
