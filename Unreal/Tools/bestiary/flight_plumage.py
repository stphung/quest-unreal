"""Plumage, membranes, body coats and plated claws for the flying cast.

The wing panels meet the actual spars and inherit the weight at either
edge. The body coat samples the rings of the same skinned torso beneath.
"""
from math import pi, tau, sin, cos
from .skin import V, UP, FRONT, ACROSS, SIDES, blend, IVORY, INK, pigment
from .bloom import tint, curve, quilt, satin
from .gouache import stroke, scale, fluted, hue


def vane(m, bone, root, bend, tip, width, base, lip, normal, *, bar=0., curl=.0, flame=False,
         rows=12):
    """A cupped remex, with a split vane, painted margin and integral shaft."""
    root,bend,tip,normal=map(V,(root,bend,tip,normal))
    base,lip=hue(base),hue(lip)
    # Unequal barbs and a turning rachis. The folded central ridge is
    # part of the vane, with no second mesh to separate during a turn.
    def sample(t,u):
        d=(bend-root).lerp(tip-bend,t).normalized()
        side=d.cross(normal).normalized()
        out=side.cross(d).normalized()
        x=(-1.,-.83,-.51,-.12,0.,.105,.47,.87,1.)[round(8*u)]
        arc=sin(pi*t)
        w=width*(.013+sin(pi*(.08+.92*t))**.73)*(1.22-.54*t)
        r=t-(.137+.076*curl)*abs(x)*arc
        p=root*(1-r)**2+bend*(2*r*(1-r))+tip*r*r
        ridge=1.-abs(x)
        split=1.-.27*(x>.82 and .64<t<.74)-.31*(x<-.8 and .39<t<.47)
        wave=.18*sin(t*9.+curl) if flame else .0
        p+=side*(x*w*split*(1.08 if x<0 else .91)+w*(wave+curl*.46*arc))
        p+=out*w*(.07+.19*ridge+.075*ridge**24+.18*abs(x)**9+.19*curl*x)
        # The feather emerges dark under its neighbour. Keep stripes
        # broad enough to survive the play camera and mobile-sized stills.
        rim=.34*abs(x)**8+.49*ridge**22
        sheaf=.5+.5*cos(13.7*t+2.7*x+curl*5.)
        stripe=bar*max(0.,1.-abs(t-.73)*8.)
        colour=tint(base,lip,.03+.39*t**2.38+rim+stripe+.076*sheaf)
        if bar>.4:
            colour=tint(colour,0x241c31,.42*max(0.,1.-abs(t-.57)*9.))
            colour=tint(colour,lip,.51*max(0.,1.-abs(t-.92)*9.))
        radiance=(.04+.38*t**2+.13*ridge**17) if flame else .008
        shade=(.53+.73*t+.13*sheaf)*(.87+.34*ridge+.14*x+.13*ridge**26)
        return p,(colour,.76,0.,radiance),bone,shade
    first = len(m.coords)
    quilt(m,rows,8,sample)
    m.coat_since(first, 'Feather')


def plumes(m,v,joints,bones,s,kind,coat,trim,edge,size):
    a,b,c,d=joints
    arm,wrist,fan=bones
    phoenix=kind=='phoenix'
    normal=V((-.09,s*.86,-.53)).normalized()
    pinion=hue(coat)
    gold=hue(trim)
    mantle=hue(edge)
    light=tint(pinion,gold,.61 if phoenix else .29)
    # Point each primary back from the moving wrist. The three
    # superimposed fans read as a single arc through the downstroke.
    tips=[(72,41,-8),(87,53,-8),(111,67,-7),(137,78,-2),
          (151,94,9),(163,109,24),(171,121,45),(172,136,65),
          (168,149,86),(155,161,107),(142,169,127),(123,177,144),
          (99,180,153),(77,176,159)]
    for i,coords in enumerate(tips):
        u=i/(len(tips)-1)
        if i<=4:
            start=a.lerp(b,.09+.203*i)
            bone=arm
        elif i<=8:
            start=b.lerp(c,(i-4)*.224)
            bone=wrist
        else:
            start=c.lerp(d,.041+.123*(i-9))
            bone=fan
        tip=v(*coords)
        mid=start.lerp(tip,.51)+V((9-13*u,16*s,16-18*u))*size
        # Dark barred primaries, each cocked a little differently.
        col=tint(pinion,mantle,.097+.19*sin(4*u)**2)
        gild=tint(light,gold,.4 if i<7 else .77)
        if kind in ('eagle','roc','condor'):
            gild=tint(gild,IVORY,.41)
        vane(m,bone,start,mid,tip,17*size,col,gild,normal,
             bar=.58 if i>4 else .27,curl=-.27+.19*sin(i*2.3),flame=phoenix,rows=15)
        mid2=start.lerp(mid,.81)+normal*(10*size)+UP*7
        tip2=start.lerp(tip,.68)+normal*(6*size)+UP*8
        vane(m,bone,start+UP*3,mid2,tip2,16.1*size,light if phoenix else mantle,
             gold,normal,bar=.24,curl=.26,flame=phoenix)
        if i%2==0:
            vane(m,bone,start,mid2+normal*10,tip2*.67+start*.33+normal*8,
                 13.1*size,mantle,light,normal,curl=.31,rows=9)
    # Shingle the leading edge so that there is no bare tube at the bend.
    for joint,end,bone in ((a,b,arm),(b,c,wrist),(c,d,fan)):
        for j in range(4):
            p=joint.lerp(end,.24*j)
            root=p+V((-9,s*3,8))*size
            mid=p+V((-4,16*s,14))*size
            tip=p+V((24,s*24,2+4*sin(3*j)))*size
            stroke(m,bone,root,mid,tip,12*size,mantle,light,
                   V((-.6,.76*s,.27)),bend=.64,n=7)
    for j in range(3):
        vane(m,fan,c+V((4,s*7,2))*j,c+V((-13+12*j,35*s,37)),
             v(38+16*j,158+9*j,145+7*j),11*size,mantle,gold,normal,
             curl=.27,flame=phoenix,rows=10)


def membrane(m,v,joints,bones,s,kind,coat,trim,edge,size):
    """Tension between six fingers. Rime in finales.summit uses the same rays."""
    a,b,c,d=joints
    arm,wrist,fan=bones
    bat=kind=='bat'
    web,hide,rim=map(hue,(coat,edge,trim))
    dark=tint(hide,0x251532,.52)
    translucent=tint(web,rim,.36)
    hot=kind in ('drake','wyrm')
    if bat:
        translucent=tint(web,0xff8172,.43)
    # These centre lines and the spar sweep both use Catmull-Rom
    # interpolation. Avoid straight chords across the arched finger.
    rays=[]
    for root,tip,bone in zip((a,b,c,c,c,c),
            (v(71,22,4),v(112,50,11),v(143,80,28),v(159,111,58),
             v(149,146,89),v(121,178,136)),(arm,wrist,fan,fan,fan,fan)):
        mid=root.lerp(tip,.5)+UP*13
        points=[root,mid,tip]
        rays.append((points,bone))
        # Finale dress supplies these four spars and hooks in rime.
        if m.name=='SummitWyrm' and bone==fan:
            continue
        fluted(m,bone,points,[7.7*size,5.3*size,.81],dark,hide,
               n=11,steps=6,rough=.79,rings=2)
        flare=(tip-mid).normalized()
        fluted(m,bone,[mid.lerp(tip,.72),tip,tip+flare*(11 if bat else 15)-UP*3],
               [3.5*size,2.83*size,.24],hide,IVORY if not bat else rim,
               n=9,steps=3,rings=2)
    for i,((p,first),(q,last)) in enumerate(zip(rays,rays[1:])):
        def panel(t,u):
            # Start inside the leading bone. The edge is scalloped,
            # with shallow veins branching towards the brightest part.
            k=.051+.949*t
            a0=curve(p,2*k)
            a1=curve(q,2*k)
            pos=a0.lerp(a1,u)
            arch=sin(pi*u)
            slack=sin(pi*t)*arch
            pos+=V((-13,2*s,15))*(arch*t*t*size)
            pos+=V((.6,-5.6*s,-7.))*slack
            fork=cos(t*8.9+i*.7)
            thread=u+.059*fork*t
            frame=abs(2*u-1)
            cap=(.49+.51*cos(thread*4*pi))**3
            vein=.65*cap+.35*(.5+.5*cos(6*pi*thread+1.5*t))**4
            pos+=V((-.1,s*.78,-.59))*((1.9*vein+.67*cos(6*u+7*t))*slack)
            field=tint(web,translucent,.046+.74*t*t+.186*vein)
            field=tint(field,dark,.57*frame**4+.53*(1-t)**3+.22*vein)
            # A narrow irregular line of light leaks through the web.
            bright=max(0,1-abs(t-.943)*20)
            field=tint(field,rim,.37*bright+.61*t**24)
            glow=(.023+.16*t*t*arch) if hot else (.015+.057*t*t*arch)
            light=.71+.43*t-.13*vein+.078*cos(8*t+3*u)+.095*bright
            bind=first if first==last else blend(first,last,u)
            return pos,(field,.84,.0,glow),bind,light
        start = len(m.coords)
        quilt(m,16,14,panel,reverse=s<0)
        m.coat_since(start, 'Rock' if kind == 'gargoyle' else 'Skin')
    def knuckle(joint,bone,thickness):
        for i in range(3):
            root=joint+V((-4,4*s,-8+6*i))*size
            end=joint+V((18+3*i,s*16,1+8*i))*size
            mid=joint+V((2,19*s,5+6*i))*size
            stroke(m,bone,root,mid,end,thickness,hide,translucent,
                   V((-.4,s,.1)),bend=.82,n=7)
    for j in range(4):
        p=a.lerp(b,.13+.18*j)
        along=(b-a).normalized()
        scale(m,arm,p+ACROSS*8*s-along*8,p+ACROSS*11*s+along*17,
              V((-.34,s*.9,-.31)),13*size,hide,translucent,ridge=6.3)
    knuckle(b,wrist,11*size)
    knuckle(c,fan,9*size)
    def w(x,y,z):
        return c+V((x,s*y,z))*size
    if bat:
        fluted(m,fan,[c,w(-9,2,8),w(-18,5,18),w(-16,4,26)],
               [7,6,3,.24],dark,IVORY,n=12,steps=4)
    else:
        fluted(m,fan,[c,w(-7,4,9),w(-10,3,19),w(-4,2,32),w(6,0,37)],
               [9,10,7,3,.22],hide,tint(rim,IVORY,.68),n=14,steps=4)
        scale(m,fan,w(-8,4,8),w(23,15,23),ACROSS*s,7.5,dark,rim,ridge=5)
        scale(m,wrist,b+ACROSS*s*7,b+V((24,21*s,24)),ACROSS*s,11,hide,rim,ridge=8)


def torso(m,kind,wyrm,origin,chest,neck,h,body,shoulder,n,coat,belly,rim):
    """One breast and throat. The lower mail follows the skinned surface."""
    bat=kind=='bat'
    rings=[origin+V((24,0,-9)),origin,V((18,0,79)),chest,neck,h]
    weights=[body,body,body,shoulder,n,n]
    radii=[(8,10),(22,23),(35,36),(41,44),(30,31),(18,19)]
    if not wyrm:
        rings[0]=origin+V((12,0,-5))
        radii=[(8,10),(18,19),(31,31),(39,39),(31,24),(14,14)]
    if wyrm:
        rings[3]=chest+V((3,0,-4))
        rings[4]=neck+V((-4,0,-8))
        radii[4]=(32,32)
    sides,steps=36,6
    count=(len(rings)-1)*steps
    start=len(m.coords)
    m.sweep(weights,rings,radii,satin(coat,.87),sides,steps)
    # A cool back, warmer shoulder, shaded centre and exposed breast.
    tint_back=tint(coat,INK,.36)
    under=tint(belly,coat,.18)
    for i in range(count+1):
        for j in range(sides):
            a=tau*j/sides
            k=start+sides*i+j
            border=sin(a)+.044*cos(i*.91)
            color=tint(coat,under,6.*(border-.55))
            color=tint(color,tint_back,.38-.41*cos(i*.4))
            m.colors[4*k:4*k+3]=pigment(color)[0]*(.91-.17*sin(a))
    def shingle(base,angle,length,width,edge,field,depth,tip=.71):
        def surface(t,u):
            x=2*u-1
            # Sample the same two rings and angles as the skin. Even the
            # scales crossing the neck joint have no independent hinges.
            r=max(.0,min(count-.001,base-length*t+.27*x*x))
            i=int(r)
            a=(angle+width*x*(.016+sin(pi*(.04+.96*t))**tip)*(1.21-.57*t))%tau
            k=sides*a/tau
            j=int(k)
            def ring(row):
                off=start+row*sides
                return m.coords[off+j].lerp(m.coords[off+(j+1)%sides],k-j)
            pos=ring(i).lerp(ring(i+1),r-i)
            out=(pos-curve(rings,r/steps)).normalized()
            crest=.76-.71*abs(x)**1.26
            pos+=out*(.48+depth*(.19+.81*crest)*sin(t*pi*.76)**.71)
            q=min(len(rings)-2,int(r/steps))
            f,g=weights[q:q+2]
            bind=f if f==g else blend(f,g,r/steps-q)
            color=tint(field,edge,.47*t**3+.19*abs(x)**6+.18*crest**3)
            return pos,satin(color,.79 if wyrm else .86),bind,.59+.48*t+.24*crest
        quilt(m,6,6,surface,reverse=True)
    if wyrm:
        for j in range(8):
            shingle(11.4+2.37*j,pi/2,3.95,.86,tint(belly,IVORY,.52),under,4.6,.56)
    shade=tint(coat,INK,.26)
    for s,_ in SIDES:
        for row in range(4):
            for j in range(5):
                a=pi/2+s*(.73+.43*row)
                r=9.1+4.21*j+(row%2)*2.13
                undercoat=row==0 and not bat
                base=tint(shade,belly if undercoat else coat,.39 if undercoat else .69)
                light=tint(coat,rim if not undercoat else belly,.32+.084*sin(j*1.91+row))
                if not wyrm:
                    base=tint(coat,belly,.53 if row==0 else .073)
                    light=tint(base,belly if row<2 else rim,.36)
                shingle(r,a,5.8 if wyrm else 6.6,.369,light,base,5.2 if wyrm else 7.4)
    # A deep mane under each wing, rolling over the socket.
    for s,_ in SIDES:
        for i in range(4):
            p=chest+V((-17,(20+5*i)*s,18-9*i))
            q=p+V((17,s*(25-4*i),6))
            r=p+V((40+4*i,s*(16-3*i),-5-4*i))
            light=tint(coat,rim,.39 if wyrm else .34)
            stroke(m,shoulder,p,q,r,14 if wyrm else 12,coat,light,
                   ACROSS*s,bend=.71 if wyrm else .54,leaf=wyrm)
        if bat:
            for i in range(6):
                p=chest+V((-21+4*i,s*(11+3*i),2-i*3))
                stroke(m,shoulder,p,p+V((-10,s*13,-13)),p+V((-9+i*3,s*13,-26-i)),
                       11,coat,tint(coat,rim,.46),V((-.64,s*.81,.0)),bend=.61)


def talons(m,kind,wyrm,coat,trim):
    bat=kind=='bat'
    bird=not (wyrm or bat)
    legpaint=tint(trim,0xd48731,.46) if bird else tint(coat,trim,.34 if wyrm else .22)
    glint=tint(legpaint,IVORY,.34)
    nail=tint(INK,0x764a3c,.31) if bird or bat else tint(coat,INK,.61)
    point=tint(IVORY,0x867381,.46) if bird or bat else IVORY
    for s,side in SIDES:
        x=-29 if s<0 else -13
        a,b,c=V((6,19*s,79)),V((x,27*s,56)),V((x+8,27*s,30))
        thigh=m.bone('Rake'+side,a,b)
        leg=m.bone('Hock'+side,b,c,thigh)
        foot=m.bone('Talon'+side,c,c+FRONT*25,leg)
        m.sweep(thigh,[a,(a+b)*.5,b],[17,18,10],coat,16)
        m.sweep(leg,[b,b.lerp(c,.36),b.lerp(c,.78),c],[10,8.3,6.7,8.6],legpaint,14)
        m.sweep(foot,[c+V((9,0,0)),c,c+V((-12,0,1))],[(6,5),(12,9),(9,6)],legpaint,14)
        m.oval(leg,b,(10,11,10),legpaint,n=12)
        for j in range(3):
            root=b+V((3*j,8*s,7))
            stroke(m,thigh,root,root+V((-7+3*j,5*s,-6)),root+V((-5+5*j,3*s,-13)),
                   6.3,coat,tint(coat,legpaint,.36),s*ACROSS,bend=.59,n=6)
        for i in range(3):
            start=a+V((-18,s*(5-2*i),7+5*i))
            mid=b+V((2+7*i,16*s,11-i*2))
            end=b+V((5+11*i,s*(6-i),-3-i*3))
            stroke(m,thigh,start,mid,end,10,coat,tint(coat,trim,.38),s*ACROSS,bend=.59)
            root=b.lerp(c,.16+i*.215)
            scale(m,leg,root+V((-6,4*s,4)),root+V((-3,5*s,-5)),
                  V((-.71,.86*s,.3)),6.1,legpaint,glint,ridge=2.4,rows=4)
        # A fleshy articulated pad precedes the dark keratin hook.
        # The three claws splay and curl at different rates in profile.
        for j in (-1,0,1):
            length=(26 if j==-1 else 35 if not j else 31)+(0 if s<0 else -3)
            drop=5*j if s<0 else 4-4*j
            p=c+V((-5,5*j,2))
            q=c+V((.52*-length,11*j,6+drop*.69))
            k=c+V((.81*-length,15*j,1+drop))
            m.sweep(foot,[p,q,k],[6.1,5.4,4.9],legpaint,10)
            scale(m,foot,q+V((4,-1,3)),k+V((-2,-1,3)),UP,4.7,legpaint,glint,
                  ridge=2.,rows=4)
            arch=c+V((-length-2,16*j,-9+drop))
            end=c+V((-length+4,14*j,-21+drop*.61))
            fluted(m,foot,[k+(q-k)*.33,k,arch,end],[4.6,5.3,2.9,.25],
                   nail,point,n=12,steps=4,rough=.51,rings=2)
        fluted(m,foot,[c+V((4,0,1)),c+V((14,s*3,-2)),c+V((17,s*4,-9)),c+V((10,s*4,-18))],
               [5,5.3,3,.24],nail,point,n=10,steps=4,rough=.56)
        if s<0 and bird:
            m.pivot('Impact',c+V((-34,0,-14)),foot)
