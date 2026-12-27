"""Sunny Fields. The two actors face -X with their near side at -Y.

The painted shapes follow the moving skin. Soft boundaries through the
shoulders and haunches meet rigid toes, ear cartilage and tusk tips.
All measurements are centimetres in the original Meadow armatures.
"""
from math import copysign, cos, pi, sin, sqrt, tau

from mathutils import Vector as V

from bestiary.bloom import curve, satin, tint
from bestiary.gouache import fluted, stroke
from bestiary.skin import ACROSS, FRONT, SIDES, UP, Skin, blend
from bestiary.varnish import temper
from rowan import bell, clamp, smooth, through


# Rust guard hairs over a dark hide. The meadow hare has a buff bib,
# a smoky mantle and black-tipped ears like a wild, long-legged runner.
SOOT, SHADE, RUST, COPPER, EMBER = 0x211927, 0x47222a, 0x87382a, 0xb8572e, 0xed9653
UMBER, CHESTNUT, SAND, HONEY, BUFF, MILK = 0x452538, 0x8e4631, 0xb96439, 0xe79a51, 0xffce87, 0xffe8b8


def signed(x, power):
    return copysign(abs(x)**power, x)


def rings(m, count, sides, surface):
    """One closed muscle, tuft or facial feature with a shaped perimeter."""
    first = len(m.coords)
    for i in range(count+1):
        row = len(m.coords)
        for j in range(sides):
            m.vertex(*surface(i/count, j*tau/sides))
        if i:
            m.band(row-sides, sides)
    m.faces.append(tuple(reversed(range(first, first+sides))))
    m.faces.append(tuple(range(row, row+sides)))


def tuft(m, bone, a, b, c, width, root, light, normal, depth=.64, n=9):
    """Taper from under the skin to a flowing tip. Shallow flutes catch light
    on a different plane to the return, with a cut into the shadow side."""
    a,b,c,normal = map(V,(a,b,c,normal))
    normal.normalize()
    profile=((-1,.03),(-.86,.27),(-.71,.35),(-.58,.31),(-.49,.42),
             (-.23,.73),(-.12,.78),(.005,1),(.21,.89),(.37,.56),
             (.49,.47),(.67,.56),(.87,.26),(1,0),(.75,-.41),(.15,-.52),(-.67,-.42))
    first=len(m.coords)
    for i in range(n+1):
        t=i/n
        path=((b-a)*(1-t)+(c-b)*t).normalized()
        sideways=path.cross(normal).normalized()
        up=sideways.cross(path)
        r=(.016+sin(t*pi)**.83)*(1.29-.73*t)*width
        p=a*(1-t)**2+2*b*t*(1-t)+c*t*t
        for j,(x,y) in enumerate(profile):
            ridge=.86 if j==7 else .66 if j==2 else .47 if j in (6,8,11) else .15
            dye=tint(root,light,(.13+.63*t)**1.37+.35*ridge)
            gleam=.75+.28*t+.21*y+.18*ridge-.19*(j in (3,10))+.08*sin(4*t+3*x)
            point=p+sideways*(r*x)+up*(r*depth*y)
            binding=body_weights(point.x,point.z) if bone is None else bone
            m.vertex(point,dye,binding,gleam)
        if i:m.band(first+(i-1)*len(profile),len(profile))
    m.faces.append(tuple(reversed(range(first,first+len(profile)))))
    m.faces.append(tuple(range(first+n*len(profile),first+(n+1)*len(profile))))


def body_weights(x, z):
    head = smooth(-36, -69, x-.43*(z-89))
    front = smooth(32, -23, x)
    return {'Head':head, 'Spine':(1-head)*front, 'Body':(1-head)*(1-front)}


# Nose to dock. Each station carries the throat, crown, breadth and the
# height of the widest plane. Shape the lower jaw independently of the brow.
HARE = ((-109.7,98,108,5,104),(-105,93,111,10,103),(-99,90,114,15,103),
        (-91,88,123,18.8,107),(-82,86,133,22.8,112),(-69,82,139,26,111),
        (-57,75,137,25,107),(-47,59,131,24,98),(-36,47,123,28,86),
        (-18,44,108,30,76),(1,45,96,27.5,70),(15,46,99,28,72),
        (38,44,109,31,77),(57,45,105,29,76),(69,51,95,21,74),
        (76,63,83,10,73),(77,68,79,4,73))
BOAR = ((-129,44,63,11,54),(-119,41,68,16,54),(-108,38,74,21,57),
        (-96,37,86,26,63),(-87,38,95,29.8,68),(-76,40,102,33,71),
        (-62,38,114,37,73),(-48,35,123,40,78),(-34,33,126,42,80),
        (-14,33,117,39,74),(7,36,104,33,72),(30,37,99,31,67),
        (51,34,98,31,68),(69,40,93,26,67),(80,50,83,14,65),(82,58,77,6,65))


def trunk(m, hare):
    stations = HARE if hare else BOAR
    def skin(t, a):
        x = stations[0][0] + t*(stations[-1][0]-stations[0][0])
        low, high, r, mid = through(stations,x)
        h = signed(sin(a),.89)
        z = mid + h*(high-mid if h>0 else mid-low)
        y = signed(cos(a),.88)*r
        # Recess the orbit under a continuous brow. Sharpen the turn of the
        # cheek, the transition into the neck and the ridge over each hip.
        cx, cz = (-82,118) if hare else (-89,81)
        mask = bell(x,cx,11)*bell(z,cz,7)
        cheek = bell(x,cx+5,15)*bell(z,cz-9,7)
        brow = bell(x,cx,12)*bell(z,cz+7+(x-cx)*.23,5)
        flank = bell(x,-32+.38*(z-78),9) - .67*bell(x,-18+.38*(z-76),6)
        pelt = sin(.26*z-.11*x+.56*sin(x*.13))*.56 + .28*sin(.53*z-.07*x)
        pelt += .17*sin(.84*z-.22*x+.73*sin(.21*x))+.27*cos(.11*z+.38*x)
        # The broken guard hairs follow the turn down from back to chest.
        stripe = (.5-.5*cos(.224*x+.12*z+.29*sin(.09*x)))**3
        mantle = bell(h,.42,.43)*smooth(-56,-19,x)
        y *= 1. + .12*cheek + .15*brow - .09*mask + .063*flank + .013*pelt
        if hare:
            bib = (1-smooth(-47,-26,x))*smooth(113,77,z)
            pale = max(bib, smooth(-86,-105,x), smooth(-.26,-.84,h))
            mantle = (.31*smooth(-.1,.79,h)+.23*bell(x,-13,30)*smooth(0,1,h)
                      +.37*mantle*stripe-.21*bell(h,.38,.08))
            pale += .33*bell(z,59+.1*x,8)*smooth(-43,-31,x)*smooth(33,14,x)
            dye = tint(tint(SAND,HONEY,.42+.26*pelt),UMBER,mantle)
            dye = tint(dye,BUFF,.95*pale)
            dye = tint(dye,MILK,.6*smooth(-88,-104,x))
            dye = tint(dye,CHESTNUT,bell(x,-89,15)*smooth(106,131,z)*.61)
        else:
            dye = tint(SHADE,COPPER,.52+.37*h+.1*pelt)
            dye = tint(dye,RUST,.65*bell(x,-94,24))
            dye = tint(dye,SOOT,smooth(.61,.97,h)*.76 + smooth(-.28,-.94,h)*.59 + .52*mantle*stripe)
            dye = tint(dye,COPPER,.48*bell(z,65-.17*(x+42),6.5)*smooth(-53,-11,x)*smooth(53,29,x))
        # One pale flame down the bridge of the muzzle, warm in silhouette.
        nose = .71*bell(abs(y),5.8,4.3)*bell(x,cx-2,22)*smooth(cz+3,cz+20,z)
        dye = tint(dye,BUFF if hare else COPPER,nose)
        dye = tint(dye,SOOT,.84*mask)
        return V((x,y,z)), dye, body_weights(x,z), .83+.22*h+.095*pelt+.17*brow
    rings(m,110,54,skin)


def leg(m, s, suffix, k, hare):
    front = k<0
    name = ('Front' if front else 'Hind')+suffix
    shin, foot = name+'Shin', name+'Foot'
    x = k*43+s*(7 if front else -11)
    y = s*22
    shoulder = 'Spine' if front else 'Body'
    # Z, sagittal centre, depth, transverse radius, and local colour.
    # Pull the hind foot under the haunch while the knee folds forward.
    if front:
        shape = ((7,x+5,5,6),(15,x+8,6.6,6.7),(23,x+8,7.2,7.2),
                 (34,x+4,8.9,8.6),(43,x+6,11.7,11.2),(54,x+7,14.4,13.3),
                 (66,-39,17.6,14.1),(80,-36,16,12.7),(93,-36,8,7),(98,-35,2,1))
    else:
        shape = ((6,x+8,6,5),(13,x+10,6.7,6.6),(22,x+11,7.1,7.6),
                 (27,x+10,8.6,8.7),(34,x+2,11,9.8),(43,x-7,16,13.7),
                 (53,38+.28*(x-43),21,17.6),(68,40,26.3,18.2),
                 (81,44,23.8,15.2),(92,43.5,11,10),(97,42,3.1,3.))
    def limb(t,a):
        z=shape[0][0]+(shape[-1][0]-shape[0][0])*t
        cx,radius,w = through(shape,z)
        course = smooth(42,74,z)
        if not hare and front:
            radius *= 1.19
            w *= 1.26
        if not front and hare:
            radius *= 1.+.17*smooth(28,52,z)
            w *= 1.+.08*course
        i,j = signed(cos(a),.92), signed(sin(a),.95)
        muscle = .12*cos(a*3+.14*z)*bell(z,57,18)
        v=V((cx+radius*i,y+(w*j)*(1+muscle)-s*course*(1.67+5.72*smooth(70,96,z)),z))
        cuff = smooth(31,14,z)
        blend_shin = smooth(51,30,z)
        tuck = smooth(50,83,z)
        weight = {foot:cuff,shin:blend_shin-cuff,name:1.-blend_shin-tuck,shoulder:tuck}
        if hare:
            fleck = sin(.28*z+.13*i*radius)
            dye = tint(CHESTNUT,HONEY,.45+.16*course+.11*fleck)
            dye = tint(dye,CHESTNUT,.52*smooth(63,91,z))
            dye = tint(dye,BUFF,.56*bell(z,38,8)*smooth(.18,-.7,i))
            dye = tint(dye,BUFF,smooth(44,22,z)+.14*bell(z,53,11)*fleck)
        else:
            dye = tint(SOOT,RUST,.11+.77*smooth(27,74,z))
            dye = tint(dye,COPPER,.46*bell(z,61,21)*(.51+.34*i))
            dye = tint(dye,SHADE,.36*smooth(65,92,z))
        # Follow the diagonal sweep from hip to hock with a painted dappling.
        phase=.41*z-.19*v.x+.71*sin(a+.46*z)
        glint=(.5+.5*cos(phase))**4
        if not front:
            dye=tint(dye,UMBER if hare else SHADE,.47*glint*smooth(43,67,z))
            dye=tint(dye,BUFF if hare else EMBER,.46*glint*bell(z,67,14)*smooth(.4,.9,i))
        return v, dye, weight, .71+.27*course+.27*j*s-.12*i+.08*sin(phase*.59)
    rings(m,36,26,limb)
    out=ACROSS*s
    p=V((x,y,0))
    if hare:
        # A low metatarsal pad, three splayed toes and short slate claws.
        toe = -17 if front else -19
        m.sweep(foot,[p+V((13,0,10)),p+V((7,0,9.5)),p+V((-1,0,7.45)),p+V((toe+3,0,6))],
                [(4.1,4),(7.7,7),(9.6,6.9),(8,4.8)],BUFF,n=16,steps=3)
        for j in (-1,0,1):
            start=p+V((-.6,4.87*j,6.6))
            end=p+V((toe-5+2.46*abs(j),6.62*j,3.4))
            m.sweep(foot,[start,(start+end)*.5+UP*.27,end+UP*.8,end],
                    [(2.89,3.4),(4.4,5.83),(3.2,3.32),(1.9,2.19)],tint(BUFF,MILK,.57),n=11,steps=3)
            m.horn(foot,end+V((3,0,2)),end+V((-1.2,0,.75)),end+V((-2.4,0,-1.2)),1.54,
                   satin(0x925c45,.6),n=8)
        m.sweep(foot,[p+V((7,0,6)),p+V((-1,0,3.89)),p+V((toe+3,0,3.27))],
                [(5,4),(7.4,3.82),(7.11,2.9)],SAND,n=13,steps=3)
    else:
        # A cloven hoof with a flat bearing surface and a raised coronet.
        first = len(m.coords)
        for j in (-1,1):
            def clove(t,a):
                z,dx,r,w = curve(tuple(V(v) for v in (
                    (-.94,-5,10,4.4),(.34,-5.2,11.9,4.9),(2.1,-5,12,4.9),
                    (7.71,-3,9.4,4.77),(11.1,1,7,4.3),(13,2.13,6.3,3.9))),5*t)
                u,v=signed(cos(a),.75),signed(sin(a),.7)
                pt=p+V((dx+r*u,(4.46-1.41*t-u*.79)*j+w*v,z))
                hue=tint(0x211827,0x956e61,.17+.39*t+.17*cos(4*a+t))
                hue=tint(hue,0xc69274,.53*bell(t,.18,.074)+.24*bell(t,.62,.087))
                return pt,satin(hue,.56),foot,.63+.32*t+.17*cos(a*3)+.38*bell(t,.34,.13)
            rings(m,12,16,clove)
        m.sweep(foot,[p+V((6,0,9)),p+V((4,0,11)),p+V((4,0,15)),p+V((6,0,17))],
                [8.,9.6,8.67,6.2],SHADE,n=16,steps=2)
        fluted(m,foot,[p+V((10,5*s,17)),p+V((14,5*s,14)),p+V((16,5*s,8))],
               [3.9,3.34,.34],0x261727,0x99664e,n=9,steps=2,rings=1)
        m.coat_since(first, 'Horn')
    # The shoulder fur overlaps the bicep. Let the larger muscle of the
    # hind leg read through a few strokes on the outside of the hock.
    marks=(
        ((72,7.7,1.16,14),(65,5.74,.83,21),(62,3.81,.45,14)) if front else
        ((74,9.6,1.35,7),(67,6.78,1.13,11),(53,4.2,.64,18)))
    for j,(z,breadth,reach,drop) in enumerate(marks):
        cx,radius,w=through(shape,z)
        q=V((cx,y,z))
        base,tip=(CHESTNUT,HONEY) if hare else (SHADE,COPPER)
        if hare and front:
            base,tip=SAND,BUFF
        key=blend(name,shoulder,smooth(50,83,z))
        root=q+V((-radius*(.39+.16*j),w*.68*s,8.2-j*1.03))
        bow=q+out*w*(1.36-.04*j)+UP*((4 if front else 6)-j*5.2)
        end=q+V((radius*reach,w*(.7+.059*j)*s,-drop))
        tuft(m,key,root,bow,end,breadth,base,tip,out,.46,8)
        if j==0:
            tuft(m,key,root+UP*3,bow+out*1.52,end+UP*6.55-out,4.1,base,tip,out,.49,7)
    if hare:
        for j in (-1,1):
            tuft(m,foot,p+V((7,1.6*j,10)),p+V((1,8.6*j,16)),
                 p+V((-11,4*j,10)),4.9,HONEY,BUFF,UP,.57,6)
    else:
        tuft(m,foot,p+V((-3,s*3,13)),p+V((6,s*14,9)),
             p+V((13,s*5,8)),5.1,SOOT,RUST,out,.57,6)


def ear(m,s,suffix,hare):
    # Roll the outer leaf around a recessed inner bowl. The same vertices
    # carry the pink cartilage, the pale rim and the charcoal brush at the tip.
    if hare:
        fan = 26+22*s
        guide = [(-63,13*s,125),(-60+.09*fan,17*s,141),(-61+.32*fan,19*s,164),
                 (-55+.62*fan,24*s,188),(-48+.82*fan,25*s,204-3*s),(-42+fan,25*s,215-8*s)]
        widths=(6.7,10.72,14.6,14.8,9.3,.37)
    else:
        guide=[(-71,23*s,92),(-64,32*s,102),(-60,40*s,111),(-50,44*s,119),(-43,43*s,122)]
        widths=(6.1,13.1,15.38,9.4,.47)
    pts=tuple(V(q) for q in guide)
    count=len(pts)-1
    def leaf(t,a):
        i=t*count
        p=curve(pts,i)
        w=curve(widths,i)
        path=(curve(pts,i+.005)-curve(pts,i-.005)).normalized()
        n=(ACROSS*s+FRONT*(.51 if hare else .46)).normalized()
        u=n.cross(path).normalized()
        v=path.cross(u)
        x,y=cos(a),sin(a)
        ridge=bell(abs(x),.84,.13)
        inner=1-smooth(.52,.91,abs(x))
        cup=bell(x,-.18,.52)
        if y>0:
            z=(.17+.28*ridge-.24*cup+.13*x)*y
            base=tint(UMBER if hare else SOOT,0xdb7655 if hare else 0xa44837,.25+.64*cup)
            rim=tint(CHESTNUT,BUFF,.48+.41*ridge) if hare else tint(RUST,EMBER,.25+.39*ridge)
            dye=tint(rim,base,inner)
            light=.84+.19*ridge+.14*x+.12*sin(8*x+t)
        else:
            z=(.4+.085*sin(7*x+t*2))*y
            dye=tint(CHESTNUT if hare else SHADE,SAND if hare else COPPER,.5+x*.33)
            light=.78+.13*x+.1*sin(t*15+3*x)
        # A small notch in the near ear and a charcoal tuft along its edge.
        if hare:
            w*=1.-.21*bell(t,.667 if s<0 else .78,.021)*smooth(.28,.81,x)
            dye=tint(dye,SOOT,.51*bell(x,.61,.09)*bell(t,.81,.16))
        tip=smooth(.61+.06*x+.047*cos(17*x),.84+.051*x,t)
        dye=tint(dye,SOOT,.96*tip)
        weight=blend('Head','Ear'+suffix,smooth(.047,.27,t))
        return p + u*(x*w) + v*(z*w), satin(dye,.76 if y>0 else .88),weight,light
    rings(m,40 if hare else 24,38,leaf)
    q=V(guide[1])
    for j in (-1,1):
        tuft(m,'Head',q+V((-8,0,-14)),q+V((j*7,s*9,-8)),q+V((j*11,s*5,5.1-2*j)),
             5.02,HONEY if hare else RUST,BUFF if hare else EMBER,ACROSS*s,.62,7)


def eye(m,s,hare):
    # A continuous lens in a creased almond socket. Hang the pupil under
    # the upper lid and let it look out towards the fighter.
    core = V((-82.8,20.1*s,118.2) if hare else (-89,24.6*s,80.45))
    out = ACROSS*s
    tilt=.185 if hare else .31
    w,h = (9.4,5.8) if hare else (9.9,5.37)
    slope=.20 if hare else .29
    def plane(x,z,d=0):
        return core + V((x,(d+slope*x-.026*x*x-.026*z*z)*s,z+tilt*x))
    def socket(t,a):
        r=.02+1.26*t
        x,z=cos(a)*r,sin(a)*r*s
        z*=1-.29*abs(x)
        dx=x*w
        dz=z*h
        iris=sqrt(((dx+2.27)/5.91)**2+(dz/5.86)**2)
        inner=smooth(1.09,.93,iris)
        pupil=smooth(.59,.45,iris)
        dye=tint(0x652334,0xff9e1c if hare else 0xff7311,inner)
        dye=tint(dye,0xffea7d,smooth(.9,.62,iris)*smooth(.24,-.4,z))
        dye=tint(dye,SOOT,pupil)
        dye=tint(dye,0x170d1a,smooth(.81,.99,r))
        dye=tint(dye,UMBER,smooth(1.08,1.28,r))
        depth=5.32-1.22*r*r-1.74*smooth(.74,1.19,r)
        glow=inner*(1-pupil)*(1-smooth(.82,.98,r))*(.22 if hare else .51)
        return plane(dx,dz,depth),(dye,.32 if r<.9 else .7,0.,glow),'Head',.86-.28*z
    first = len(m.coords)
    rings(m,17,28,socket)
    m.oval('Head',plane(-4.3,1.14,5.36),(1.36,.67,1.39),(0xfff6dc,.29,0.,.89),.06,10)
    m.oval('Head',plane(.77,-1.94,5.3),(.57,.37,.57),(0xffdb8f,.31,0.,.56),0,8)
    m.coat_since(first, 'Crystal')
    m.sweep('Head',[plane(-w-.5,-1,.5),plane(-5,3.7,3.91),plane(1,4.79,4.8),
                    plane(7,3.58,4),plane(11,2,2)],
            [.36,1.27,1.53,1.81,.26],0x211422,n=10,steps=3)
    tuft(m,'Head',plane(-14,-.42,-.81),plane(-3,9.01,7.32),plane(16,3.87,4.6),
           5.7 if hare else 6.92,CHESTNUT if hare else SHADE,HONEY if hare else COPPER,
           out,.73,9)
    stroke(m,'Head',plane(-11,-2.4,-.41),plane(-1,-9.22,5.75),plane(13,-3.7,.71),
           2.68,BUFF if hare else RUST,MILK if hare else EMBER,out,bend=.61,n=7)
    for i in range(2):
        tuft(m,'Head',plane(1+2*i,5+i,1),plane(12,11-2.2*i,8.81),
             plane(19+3*i,7.68-5.8*i,7.73),4.73,CHESTNUT if hare else SHADE,HONEY if hare else COPPER,
             out,.61,7)


def whiskers(m,s):
    q=lambda x,y,z: V((x,s*y,z))
    out=ACROSS*s
    # White jaw with a dark lower return, two pads and a divided upper lip.
    m.sweep('Head',[q(-106,1.8,98),q(-97,4,94),q(-84,9,95),q(-72,9.7,99)],
            [(5,3),(8.9,6.28),(8.3,7.8),(7,8)],BUFF,n=15,steps=3)
    m.sweep('Head',[q(-109,3,101),q(-104,8,101),q(-97,12,101),q(-87,15,104),q(-78,17,107)],
            [3.14,(5.4,5.71),(7.1,6.6),(6.9,7),4.41],MILK,n=18,steps=3)
    m.sweep('Head',[q(-109,0,99.4),q(-106,6,95.6),q(-99,14,94.5),q(-90,18,94.4),q(-84,18,95.17)],
            [.56,1.09,1.02,1.2,.21],UMBER,n=11,steps=5)
    for j in range(3):
        a=q(-102+3.5*j,15.31+j*1.84,103.8-j*1.76)
        m.oval('Head',a,(1.12,1.39,1.22),0xb37040,n=9)
        m.sweep('Head',[a,a+q(1.8+j,8,.44-.96*j),q(-95+6*j,35,103-j*4.15),q(-91+j*11,46.3,104-j*10.61)],
                [.59,.63,.37,.18],MILK,n=7,steps=5)
    tuft(m,'Head',q(-102,8,104),q(-96,19,108),q(-92,15,115),3.17,
         BUFF,MILK,out,.58,7)
    for j in range(4):
        x,z=-89+j*3.17,108-j*5.76
        root=q(x,15+j*.66,z)
        bend=q(x+14,34.51-j,z+(-5.02+j*1.7))
        end=q(x+33+4.4*j,26+j*.41,z+9.1-4.61*j)
        base=(SAND,HONEY,BUFF,BUFF)[j]
        tip=(HONEY,BUFF,MILK,MILK)[j]
        tuft(m,'Head',root,bend,end,7.45-j*.31,base,tip,out,.61,9)
        if j in (0,2):
            tuft(m,'Head',root+out*2,bend+out*4,end+V((-4,0,4.66)),3.18,base,tip,out,.46,7)


def tusks(m,s):
    q=lambda x,y,z: V((x,s*y,z))
    out=ACROSS*s
    m.sweep('Head',[q(-128,8,53),q(-117,13,49),q(-101,17,45),q(-89,18,46),q(-80,22,55)],
            [4.1,(5.2,6.8),7.29,(9,8),10.3],SHADE,n=15,steps=3)
    m.sweep('Head',[q(-130,10,54),q(-118,16,52),q(-105,19,51),q(-93,24,54),q(-84,26,57)],
            [.75,1.71,2.5,2.7,.61],SOOT,n=10,steps=3)
    m.sweep('Head',[q(-127,9,58),q(-117,13,60),q(-109,16,61),q(-96,22,64),q(-86,21,66)],
            [3.81,(4.5,6.8),6.05,(6.8,8.7),6],RUST,n=15,steps=3)
    first = len(m.coords)
    # Attachment to the jowl stays broad. The worn lower hook passes
    # through the original contact mark at (-134, -37, 76) on the near side.
    path=[q(-86,19,55),q(-95,28,42),q(-106,33,39),q(-119,36,44),q(-129,37,57),q(-134,37,76)]
    fluted(m,'Head',path,[11.46,10.31,8.91,6.77,4.07,.19],0xb96538,0xffedbc,
           n=28,steps=6,rings=8,rough=.53)
    # Warm root, chalky cutting face, and a darker ridge from rubbing the
    # opposing tooth. Keep the silhouette and the contact point intact.
    for i in range(31):
        t=i/30
        hue=tint(0x9a5432,0xffebbb,smooth(.06,.73,t))
        for j in range(28):
            k=len(m.coords)-31*28+i*28+j
            v=sin(j*tau/28-.34*t)
            groove=.25*bell(t,.42+.027*v,.018)+.18*bell(t,.5+.036*v,.019)
            light=.89+.24*v+.09*sin(j*.81+t)-groove
            m.colors[k*4:k*4+3]=[light*(((hue>>d)&255)/255.)**2.2 for d in (16,8,0)]
    fluted(m,'Head',[q(-85,22,57),q(-92,32,51),q(-100,36,54),q(-104,36,64)],
           [6.24,5.77,3.51,.21],0xa05131,0xffe2a1,n=15,steps=4,rings=3)
    m.coat_since(first, 'Bone')
    tuft(m,'Head',q(-107,13,64),q(-91,39,63),q(-75,36,58),6.41,
         RUST,COPPER,out,.73,9)
    for j in range(3):
        x=-115+5*j
        m.oval('Head',q(x,18.4+j*2.64,61-j*1.74),(1.74,.96,1.33),SHADE,n=9)
        stroke(m,'Head',q(x-6,11+j*1.69,65-j*.72),q(x-3,17+j*2.4,68-j),
               q(x+5,16+j*2.3,67-j*.37),1.42,RUST,EMBER,out,bend=.61,n=6)


def nose(m,hare):
    """Sculpt the nostrils into a single plane with a raised marginal rim."""
    half,height=(6.77,3.97) if hare else (18.1,13.74)
    center=103.24 if hare else 55.6
    axis=-112.15 if hare else -133.84
    rim=(.93,.965,1.,.993,.94,.79)
    def section(t,a):
        f=.93*t/.8 if t<.8 else curve(rim,(t-.8)*25)
        z=signed(sin(a),.85)*f
        y=signed(cos(a),.85)*f
        key=abs(y)
        x=t*1.07 if t<=.8 else .856+(t-.8)*39
        if hare:
            z+=.11*key
            u=(key-.46)/.34
            v=(z-.22-.15*u)/.25
            r=sqrt(u*u+v*v)
            x+=.85*bell(r,0,.7)-.41*bell(r,1.13,.34)
            edge=.57+.41*z
            hue=tint(0x251628,0x944239,edge)
            hue=tint(hue,0x180f1d,smooth(1.,.53,r))
            pos=V((axis+x,y*half*(.79+.34*z),center+height*z))
        else:
            u=(key-.46-.04*z)/.192
            v=(z-.055+.1*u)/.364
            r=sqrt(u*u+v*v)
            x+=4.93*bell(r,0,.88)-.83*bell(r,1.2,.25)-.51*bell(f,.88,.042)
            x+=.88*bell(y,0,.13)*smooth(.1,-.88,z)
            hue=tint(0x362032,0xae564a,.58+.33*z)
            hue=tint(hue,0xc47655,.58*bell(r,1.18,.22)+.47*bell(f,.89,.041))
            hue=tint(hue,0x221327,smooth(1.14,.68,r))
            # Tuck the cut edge back under the lower lip in profile.
            x+=1.18*bell(z,-.94,.14)+1.19*bell(z,.96,.14)
            pos=V((axis+x+.68*z,y*half*(1.-.06*z),center+height*z))
        return pos,satin(hue,.57),'Head',.86+.19*z+.11*cos(a*4+t)-.44*bell(r,0,.7)
    rings(m,24 if hare else 43,38 if hare else 62,
          lambda t,a:section(.01+.99*t,a))


def coat(m,hare):
    for s,suffix in SIDES:
        out=ACROSS*s
        def q(x,y,z):return V((x,s*y,z))
        ear(m,s,suffix,hare)
        eye(m,s,hare)
        if hare:
            whiskers(m,s)
            # Throat ruff flows diagonally into the shoulder and away from
            # the jaw. Dark and light tips separate it from the foreleg.
            for j in range(4):
                root=q(-76+.64*j,2+j*4,94+j*2.78)
                bend=q(-63,10+j*6,60+j*5.12)
                end=q(-46+j*6.11,3+j*9.1,46+j*6.43-4.7*(j%2))
                tuft(m,None,root,bend,end,9-j*.91,HONEY if j==3 else BUFF,MILK,out+FRONT*.43,.71)
                if j in (1,3):
                    tuft(m,None,root,bend+out*5.1,end+q(-4.3,0,11),6.1,BUFF,MILK,out,.47,7)
            for j in range(4):
                x=-63+j*10
                z=136-5.8*j
                root=q(x,8,z-9)
                bend=root+q(17,8,8.4-j*2.1)
                end=root+q(31+j*2,4.1,-8.7-j*2.2)
                tuft(m,None,root,bend,end,8.7,CHESTNUT,HONEY,out,.67)
            for j in range(3):
                x,z=-41+7.3*j,111-7.63*j
                tuft(m,None,q(x,15,z),q(x+9,33,z-12),q(x+27+j*3,25,z-23-j),
                     8.37-j*1.18,CHESTNUT,HONEY,out,.53)
            # The ochre flank light leads the eye towards a tapering stripe.
            for j in range(3):
                x,z=-13+8*j,78+5*j
                tuft(m,None,q(x-7,22,z),q(x+5,31-j*1.3,z+3.71),
                     q(x+23,23,z-4.61+3.2*j),5.17-j*.81,SAND,HONEY,out,.31)
        else:
            tusks(m,s)
            for i in range(3):
                for j in range(3):
                    x,z=-88+14*i+4*j,77+7*i-10*j
                    root=q(x,23+5.6*i-.67*j,z)
                    bend=root+q(17+i*2,16,-4.1-j*1.71+i*2.33)
                    end=root+q(34+4*i-5*j,9,-6-8.32*j-i*2.31)
                    base=(RUST,SHADE,RUST)[(i+j)%3]
                    tip=(COPPER,RUST,0xc06c39)[j]
                    tuft(m,None,root,bend,end,10.16-i*.32-j*.6,base,tip,out,.63)
                    if i!=j:
                        tuft(m,None,root,bend+out*3.71,end+q(-4,2.1,6.38),4.63,base,tip,out,.77,7)
            for i in range(3):
                x=-40+18*i
                z=111-5*i
                q0=q(x,28-i*1.7,z)
                tuft(m,None,q0,q0+q(12,17,-12),q0+q(28+3*i,7.1,-29+6.6*i),
                     10-i*.91,SHADE,COPPER,out,.69)
                tuft(m,None,q0,q0+q(11,17,-19),q0+q(24+1.31*i,6.7,-36+5.2*i),
                     6.74-i*.71,RUST,COPPER,out,.54)
            for i in range(3):
                x=4+16*i
                z=98-.65*i
                tuft(m,None,q(x,9,z),q(x+17,24,z+2),q(x+30,17,z-6),
                     6.2,RUST,COPPER,out+UP*.62,.66)
    if hare:
        m.oval('Cottontail',(74,0,81),(13.9,14.41,15),BUFF,.29,20)
        for s,_ in SIDES:
            for j in range(4):
                start=V((62+1.88*j,4*s,85-3.33*j))
                tuft(m,'Cottontail',start,start+V((12,s*14,13-j*2.26)),
                     start+V((23-j*.45,s*5,-5.22*j+13.1)),8.03-j*.32,BUFF,MILK,ACROSS*s,.75)
    else:
        # Stagger the visible locks and raise the tallest over the shoulder.
        for i in range(9):
            x=-81+13*i
            z=through(BOAR,x)[1]
            high=134.9-2.31*i-.79*(i-3)**2+6.3*cos(i*2.16)
            for j in (-1,0,1):
                root=V((x+1.63*j,11*j,z-11))
                r=V((x+7,17*j,high+12-8*abs(j)))
                tip=V((x+40-3*abs(j)+2*sin(2.1*i),16*j,high-5*abs(j)))
                normal=(UP*.37+ACROSS*j).normalized()
                tuft(m,None,root,r,tip,12.8,SOOT if i%2 else SHADE,
                     RUST if j else COPPER,normal,.74)
                if j:
                    tuft(m,None,root,r+ACROSS*j*6,tip-UP*7,7.7,SHADE,COPPER,normal,.61,7)
                elif i%2:
                    tuft(m,None,root,r+UP*2,tip-FRONT*5+UP*4,5.36,SOOT,RUST,ACROSS,.76,8)
        m.sweep('Tail',[(67,0,77),(82,0,79),(93,0,87),(95,0,98),(90,0,103),(84,0,102),
                        (82,0,96),(89,0,90),(99,0,86)], [5,4.43,3.91,3.73,3.3,3,2.66,2.42,1.43],
                RUST,n=14,steps=5)
        tuft(m,'Tail',(94,0,90),(102,0,83),(103,0,69),5.18,SHADE,COPPER,ACROSS,.86)
        tuft(m,'Tail',(96,0,89),(101,-1,85),(102,-1,75),3.51,SHADE,RUST,FRONT,.72)


def build(mesh, name, hare):
    m=Skin(name)
    m.substrate = "Fur"
    trunk(m,hare)
    for s,suffix in SIDES:
        for k in (-1,1):
            leg(m,s,suffix,k,hare)
    first = len(m.coords)
    nose(m,hare)
    m.coat_since(first, 'Skin')
    coat(m,hare)
    obj=mesh(name,m.coords,m.faces)
    data=obj.data
    dye=data.color_attributes.new(name='Dye', type='FLOAT_COLOR', domain='POINT')
    data.color_attributes.active_color=dye
    paint,surfaces,_,_=temper(data,m.colors,m.finish,m.roles)
    dye.data.foreach_set('color',paint.ravel())
    groups=[{} for _ in m.coords]
    for (key,w),indices in m.influences.items():
        for index in indices:
            groups[index][key]=w
    # Keep bone ownership legible for future edits in Blender.
    regions={bone:i for i,bone in enumerate(dict.fromkeys(key for key,_ in m.influences))}
    primary=[regions[max(row, key=row.get)] for row in groups]
    data.attributes.new('part_index','INT','POINT').data.foreach_set('value',primary)
    data.attributes.new('finish_index','INT','POINT').data.foreach_set('value',range(len(m.coords)))
    finishes=[(*f, 1.) for f in surfaces.tolist()]
    def weights(x,y,z,part,index):
        return groups[index]
    return weights, finishes
