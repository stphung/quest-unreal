"""Profile silhouettes, hinged jaws, feathered masks and sculpted crests."""
from math import cos, sin, pi
from .skin import V, UP, FRONT, ACROSS, SIDES, IVORY, INK, GUM
from .bloom import quilt, tint, satin
from .gouache import stroke, scale, fluted, glass_eye, hue
from .flight_plumage import vane


def ear(m,bone,base,s,hide,trim):
    """A folded, cupped pinna. Offset the far ear to keep both in profile."""
    near=s<0
    a=base
    b=a+V(((3 if near else -17),s*10,31))
    c=a+V(((23 if near else -18),s*20,68 if near else 73))
    normal=V((-.42,s*.9,.05)).normalized()
    dark=tint(hide,INK,.56)
    pink=tint(0xff7b85,trim,.34)
    def bowl(t,u):
        v=u*2-1
        axis=(b-a).lerp(c-b,t).normalized()
        side=axis.cross(normal).normalized()
        out=side.cross(axis).normalized()
        width=(20 if near else 18)*(.017+sin(pi*(.052+.948*t))**.71)*(1.35-.88*t)
        p=a*(1-t)**2+b*(2*t*(1-t))+c*t*t
        x=abs(v)
        pleat=max(0.,sin(t*23-v*3))**4
        p+=(side*v+out*(.66*x*x-.18+.124*pleat))*width
        field=tint(dark,pink,.12+.61*t+.16*v+.35*pleat)
        field=tint(field,dark,max(0.,(x-.63)*4.6))
        return p,satin(field,.86),bone,.76+.31*t+.13*v
    quilt(m,20,12,bowl)
    for i in (-1,1):
        points=[bowl(t,(i+1)*.5)[0] for t in (.0,.2,.44,.68,.85,1.)]
        fluted(m,bone,points,[3,4.8,4.6,3.7,2.5,.24],dark,hide,steps=3,n=9,rough=.85)
    stroke(m,bone,a,a+V((-8,s*17,9)),a+V((-7,s*20,28)),7.7,
           hide,pink,normal,bend=.7)


def crest(m,kind,head,chin,shoulder,h,neck,hide,trim,belly):
    # Every silhouette has a different sweep, root spacing, and length.
    reach,rise={
        'drake':(69,59),'frost':(53,76),'storm':(83,56),
        'wyrm':(65,75),'wyvern':(74,40),'gargoyle':(42,66)
    }[kind]
    cold=kind in ('frost','storm')
    keratin=tint(trim,0xe6f5ff if cold else IVORY,.77)
    brow=tint(hide,trim,.38)
    for s,_ in SIDES:
        def p(x,y,z):return h+V((x,s*y,z))
        x=reach if s<0 else reach*.44
        z=rise if s<0 else rise+14
        root=p(-8,17,17)
        stem=p(3,26,30)
        if kind=='gargoyle':
            horn=[root,stem,p(x*.37,38,z*.72),p(x*.26,42,z*.96),p(-7,36,z)]
        else:
            horn=[root,stem,p(x*.39,35,z*.67),p(x*.81,39,z*.79),p(x,31,z)]
        # Summit has its own heavy horn pair in finales.summit.
        if m.name!='SummitWyrm':
            fluted(m,head,horn,[12,14,10,5,.26],tint(hide,keratin,.36),
                   keratin,n=18,steps=5,rings=6)
        for i in range(3):
            a=p(-17,23,4-7*i)
            b=p(-4,40,11-8*i)
            c=p(33+7*i,39-i*2,29-14*i)
            stroke(m,head,a,b,c,13-i*2,hide,trim,ACROSS*s,leaf=True,bend=.67)
            scale(m,head,a+V((2,7*s,3)),c+V((-5,0,-2)),ACROSS*s,
                  6.7-i*.93,brow,trim,ridge=5.2,arc=.41)
        # Overlapping plates bridge the horn root and brow. A deep
        # groove down to the cheek separates horn from ear in profile.
        scale(m,head,p(-19,29,8),p(14,31,31),ACROSS*s,13,
              hide,tint(hide,trim,.71),ridge=9.)
        if kind=='wyvern':
            for j in range(3):
                vane(m,head,p(-6,29,5),p(4,53,17-11*j),p(51,46,36-22*j),
                     14,hide,trim,ACROSS*s,curl=.26)
        if kind=='storm':
            fluted(m,head,[p(13,35,30),p(34,43,47),p(41,43,74)],[7,4,.31],
                   brow,keratin,n=11)
        # Raised collar lamellae and backwards swept nuchal spines.
        for j,height in enumerate((38,35,28,21)):
            a=neck+V((j*16-14,s*8,18-4*j))
            q=a+V((11,7*s,17))
            r=a+V((29+2*j,s*9,height))
            fluted(m,shoulder,[a,q,r],[(9,10),7,.25],hide,trim,n=12,steps=4,rings=2)
    keel=h+V((-49,0,-21))
    fluted(m,chin,[keel,keel+V((1,0,-11)),keel+V((10,0,-18)),keel+V((27,0,-23))],
           [(10,8),8,4,.24],hide,keratin,n=14,steps=4)


def maw(m,kind,n,shoulder,h,neck,hide,trim,belly,eye):
    """A dark palate separates interlocking teeth. Each gum rides its own jaw."""
    bat=kind=='bat'
    snout=.52 if bat else 1.11
    def p(x,z,y=0):return h+V((x*snout,y,z))
    # Head, Chin and Impact are the original flight.jaw reference points.
    head=m.bone('Head',h,h+V((-45,0,8)),n)
    hinge=h+V((-7,0,-7))
    chin=m.bone('Chin',hinge,h+V((-55,0,-18)),head)
    shade=tint(hide,INK,.38)
    muzzle=tint(hide,trim,.21)
    keratin=tint(belly,IVORY,.76)
    m.sweep(head,[p(17,5),p(-1,8),p(-20,10),p(-37,7),p(-51,7),p(-61,6),p(-65,2)],
            [(14,16),(33,25),(32,21),(26,13),(23,12),(18,9),(11,4)],hide,28,5)
    m.sweep(head,[p(-14,-4),p(-29,-4),p(-44,-4),p(-57,-3)],
            [(18,5),(23,4),(19,4),(14,3)],GUM,18,4)
    m.sweep(chin,[hinge,p(-21,-15),p(-42,-19),p(-56,-17),p(-60,-13)],
            [(21,11),(24,10),(20,9),(15,7),(9,4)],muzzle,20,4)
    m.sweep(chin,[hinge,p(-21,-11),p(-41,-12),p(-54,-11)],
            [(16,5),(24,5),(20,4),(15,3)],GUM,18,4)
    m.sweep(chin,[hinge,p(-17,-11),p(-32,-11),p(-51,-9)],
            [(12,3),(14,3),(12,2.9),(6,1.1)],0xbe4153,14)
    # A swept nasal plate and the raised scales over the nostrils.
    scale(m,head,p(-56,16),p(-6,34),UP,14,hide,muzzle,ridge=7)
    for s,_ in SIDES:
        socket=p(-24,10,30*s)
        iris=0xff9921 if kind in ('drake','wyrm') else hue(eye)
        glass_eye(m,head,socket,s,iris,.81 if bat else .99,angle=.24,slit=not bat)
        fluted(m,head,[p(-42,11,22*s),p(-31,17,33*s),p(-9,27,33*s),p(12,38,25*s)],
               [2,5.1,8,.42],hide,trim,n=13,steps=4,rough=.81)
        scale(m,head,p(-43,8,22*s),p(-11,-2,30*s),ACROSS*s,7.1,
              shade,muzzle,ridge=5.3)
        # Inset nostril, lip and the bony ridge rising behind the muzzle.
        m.oval(head,p(-56,9,21*s),(5.7*snout,2.9,2.9),shade,.32,16)
        m.oval(head,p(-57,9.2,23*s),(3.7*snout,1.5,1.6),INK,.42,14)
        stroke(m,head,p(-63,9,18*s),p(-54,21,24*s),p(-40,19,16*s),
               5.7,hide,muzzle,ACROSS*s,bend=.83)
        m.sweep(head,[p(-64,1,9*s),p(-55,-2,19*s),p(-40,-3,24*s),
                      p(-27,-3,27*s),p(-13,0,30*s)],[1.3,3.7,3.1,3.6,.42],muzzle,11)
        m.sweep(chin,[p(-59,-15,10*s),p(-46,-18,19*s),p(-23,-19,23*s),p(-11,-12,21*s)],
                [1.5,2.6,4,.49],muzzle if bat else tint(hide,trim,.54),11)
        length=(25 if s<0 else 20) if not bat else (28 if s<0 else 23)
        fluted(m,head,[p(-51,1,18*s),p(-56,-7,19*s),p(-57,-15,19*s),p(-51,-length,18*s)],
               [5.4,4.7,2.9,.24],0xc59769,0xfff2c2,n=12,steps=4,rough=.51)
        for j in range(2 if bat else 4):
            x=-42+7*j
            y=(21+j)*s
            fluted(m,head,[p(x,-4,y),p(x,-8,y),p(x+3,-12-(j%2),y)],
                   [2.94,2.31,.21],0xc39361,keratin,n=9,steps=3,rings=1)
            fluted(m,chin,[p(x+3,-14,y),p(x+2,-10,y),p(x+1,-7,y)],
                   [2.36,1.9,.21],0xb98562,keratin,n=8,steps=3,rings=1)
    m.pivot('Impact',p(-59,-9,-16),head)
    if not bat:
        crest(m,kind,head,chin,shoulder,h,neck,hide,trim,belly)
        return
    # Leaf nose, tragi and whisker pads distinguish the cave bat.
    stroke(m,head,p(-69,5),p(-76,18),p(-56,29),10.8,
           shade,tint(hide,trim,.64),FRONT,bend=.53)
    for s,side in SIDES:
        base=h+V((0,15*s,14))
        bone=m.pivot('Ear'+side,base,head)
        ear(m,bone,base,s,hide,trim)
        for i in range(5):
            a=p(-27,1-4*i,23*s)
            stroke(m,head,a,a+V((14,16*s,5-i)),a+V((27+4*i,10*s,12-8*i)),
                   9,hide,muzzle,ACROSS*s,bend=.64)
        m.oval(head,p(-63,4,12*s),(7,9,6),muzzle,.29,14)
        m.oval(head,p(-72,6,13*s),(3,4,2.7),INK,.34,12)


def beak(m,kind,n,h,coat,trim,belly,eye):
    phoenix=kind=='phoenix'
    condor=kind=='condor'
    def v(x,y,z):return h+V((x,y,z))
    mask=trim if condor else belly
    head=m.bone('Head',h,v(-45,0,8),n)
    shadow=tint(coat,INK,.51)
    ruff=belly if condor else mask
    throat=tint(ruff,coat,.17)
    m.sweep(head,[v(27,0,3),v(12,0,5),v(-8,0,10),v(-27,0,8),v(-38,0,4)],
            [(13,15),(30,26),(32,30),(22,19),(14,11)],satin(mask,.89),28,5)
    # Ridged upper mandible over a dark cutting edge and movable bill.
    gold=0xffbc32 if not condor else 0xc9a57e
    tip=tint(0x21172b,0x987337,.32)
    m.sweep(head,[v(-17,0,-4),v(-37,0,-6),v(-53,0,-7)],
            [(12,4),(17,3),(9,2)],0x421b29,14)
    fluted(m,head,[v(-22,0,6),v(-40,0,7),v(-56,0,1),v(-64,0,-11),v(-62,0,-22)],
           [(17,11),(19,13),(12,10),(5,5),.37],gold,tip,n=24,steps=5,rough=.53,rings=1)
    low=m.bone('Bill',v(-12,0,-8),v(-52,0,-12),head)
    m.sweep(low,[v(-11,0,-10),v(-24,0,-14),v(-44,0,-14),v(-56,0,-9)],
            [10,(16,8),(14,6),1.5],tint(gold,0x933321,.47),18,5)
    m.sweep(low,[v(-15,0,-7),v(-32,0,-8),v(-52,0,-8)],
            [(12,3),(15,2.4),(7,1.6)],0x803233,14)
    for s,_ in SIDES:
        # A visible cere and lifted brow, with darker cheek markings.
        m.oval(head,v(-40,18*s,8),(4.1,1.96,2),0x512630,.37,13)
        m.sweep(head,[v(-57,11*s,-3),v(-39,18*s,-3),v(-25,21*s,-4),v(-15,26*s,-2)],
                [.6,1.71,2,.49],tint(gold,IVORY,.48),10,4)
        stroke(m,head,v(-33,19*s,12),v(-8,31*s,14),v(18,26*s,3),
               12,shadow,coat,ACROSS*s,bend=.63)
        glass_eye(m,head,v(-21,29*s,15),s,eye,.98,angle=.29,slit=False)
        stroke(m,head,v(-36,19*s,17),v(-18,41*s,28),v(17,25*s,38),
               8.9,coat,mask,ACROSS*s,bend=.71)
        stroke(m,head,v(-25,24*s,9),v(-10,36*s,5),v(11,31*s,-3),
               4.3,throat,mask,ACROSS*s,bend=.48)
        for i in range(5):
            base=v(-9+i,25*s,8-i*4)
            mid=base+V((16,23*s,6-i*2))
            end=base+V((41+i,(6-i)*s,-11-i*6))
            if condor:
                base+=V((15,0,-5))
                mid+=V((12,0,-12))
                end+=V((6,0,-14))
            vane(m,head,base,mid,end,11,throat,ruff,ACROSS*s,curl=.27,rows=9)
        # Short raised crown feathers, with the crest overhanging the
        # neck. Keep the outer edge clear of the wrist on the upstroke.
        if condor:
            for j in range(3):
                a=v(-6+9*j,27*s,8)
                stroke(m,head,a,a+V((3,9*s,9)),a+V((-3,0,24-j*2)),
                       4.1,0x77202d,0xe37842,ACROSS*s,bend=.78)
        for j in range(0 if condor else 3):
            base=v(-21+5*j,(6+5*j)*s,31-j)
            stroke(m,head,base,base+V((12,s*7,13)),
                   base+V((37+3*j,s*5,11-4*j)),9.,throat,mask,UP,bend=.55)
        for i in range(4):
            base=v(11 if condor else -15,14*s,23-i*3)
            stroke(m,head,base,base+V((27,18*s,21-i*5)),
                   base+V((49+5*i,s*9,18-9*i)),11.7,ruff,tint(ruff,trim,.41),
                   ACROSS*s,bend=.64)
        for i in range(3):
            p=v(-8,(13+4*i)*s,-8)
            stroke(m,head,p,p+V((6+4*i,15*s,-17)),p+V((3+12*i,10*s,-35+3*i)),
                   11,throat,ruff,ACROSS*s,bend=.64)
    if kind in ('phoenix','stormhawk','roc'):
        for i in range(5):
            a=v(-11,6*(i-2),26)
            if kind=='roc':
                end=v(30+6*i,3*i,71-8*i)
                bend=a+V((3+i*4,2,44-i*4))
            elif kind=='stormhawk':
                end=v(57+3*i,3*i,84-14*i)
                bend=a+V((29,4,27-i*4))
            else:
                end=v(19+i*7,2*i,103-15*i)
                bend=a+V((-7+i*7,0,49-i*4))
            vane(m,head,a,bend,end,12.6,coat if i%2 else mask,trim,-ACROSS,
                 flame=phoenix,curl=.41,rows=14)
            if phoenix:
                stroke(m,head,a,bend+V((0,-3,0)),end+V((-3,0,4)),
                       5,0xc92c16,0xffc022,-ACROSS,bend=.7)
