"""Vortices, celestial watchers and the scar's many lost voices."""
from .skin import *
from .elders import crystal
from .gouache import fluted, scale, stroke
from .elder_craft import dye, glow, inset, plate, lock, collar, jewel, gaze

LILAC=(0xc494ff,.68,.02,1.51)
INDIGO=(0x6057ff,.7,0,.43)
AZURE=(0x60d9ff,.65,0,1.32)
JADE=(0x6bffcb,.68,.02,1.46)
AMBER=(0xffdb56,.72,0,1.21)
ASH=(0x773833,.69,.14,.05)
NIGHT=(0x1c1432,.75,.07,.025)
PEARL=(0xd2e2ff,.66,.18,.1)
OPAL=(0xd28bbb,.63,.3,0.)
VIOLET=(0x6e4483,.62,.27,0.)
BRONZE=(0xb07643,.55,.41,0.)

TORNADOES={
    'fire':(0x822033,0xe64c16,0xffb737,FIRE,ASH),
    'wind':(0x20677d,0x5ec0b6,0xa8f9d9,JADE,PEARL),
    'prism':(0x372761,0x8156bb,0xeb8bff,LILAC,STEEL),
    'djinn':(0x183060,0x365daa,0x62ccff,AMBER,GOLD),
    'storm':(0x272046,0x4f4a9e,0x866eea,AZURE,STEEL),
    'tempest':(0x182b52,0x3165ae,0x43c4e6,ICE,GOLD),
    'pyre':(0x291830,0x5a2947,0xd85333,FIRE,BRONZE),
    'night':(0x191129,0x382253,0x62417c,LILAC,VIOLET),
    'phantom':(0x13233f,0x3e407b,0x6a9eb5,JADE,PEARL),
    'dissonant':(0x211539,0x8b335e,0xd96872,AMBER,OPAL),
    'muted':(0x141631,0x314575,0x63b0ae,AZURE,STEEL),
    'time':(0x3a2551,0x714890,0xe77899,AMBER,GOLD),
}


def arc(m,bone,center,x,y,begin,end,r0,r1,paint,n=20):
    path=[center+x*cos(begin+(end-begin)*i/n)+y*sin(begin+(end-begin)*i/n) for i in range(n+1)]
    m.sweep(bone,path,[r0+(r1-r0)*j/n for j in range(n+1)],paint,10,2)


def mantle(m,spindle,center,i,kind):
    """The four independent whorls must stay legible at full spin.
    Thicker painted folds carry the body, the light skims just one lip.
    Each fold runs back to a point on the inside of the funnel."""
    dark,body,edge,light,_=TORNADOES[kind]
    airy=kind in ('wind','tempest')
    prism=kind=='prism'
    night=kind in ('night','muted','phantom')
    wide=51-8*i
    if prism:
        for j in range(5):
            u=(j+i*.43)*tau/5
            spoke=V((cos(u),sin(u),0))
            q=center+spoke*wide
            cap=q+UP*(11+4*cos(u))
            tip=q+spoke*7-UP*(29+j%2*13)
            jewel(m,spindle,cap,tip,10-i,body if j%2 else dark,light if j==i else edge)
    sections=2 if not (airy or prism) else 1
    for j in range(sections):
        n=12
        rows=29
        first=len(m.coords)
        for k in range(rows+1):
            t=k/rows
            angle=tau*(t*(.91 if airy else .768)+j*.48+i*.307)
            d=V((cos(angle),sin(angle),0))
            radial=(wide*(1.21 if airy else .85 if prism else .99)-13*t
                    +3*cos(angle*1.55+i*.37))
            h=14-38*t+3.7*sin(angle*1.7+.41*j)
            p=center+d*radial+UP*h
            turn=sin(pi*t)**.71
            w=.22+turn*(8.4 if airy or prism else 13.8)*(1.18-.49*t-.026*i)
            for a in range(n):
                u=a*tau/n+.25*sin(5.1*t)+t*.76
                x,y=cos(u),sin(u)
                # Deep shadow under the ridge. Reserve the strongest
                # accent for the crest crossing the side-lit plane.
                crest=max(0.,cos(u-.94))**11
                f=.15+.36*x+.33*t+.35*crest+.14*sin(3*u+t)
                base=dye(dark,body,.71 if j else .3)
                if night and j:f*=.57
                col=dye(base,edge,f)
                col=glow(dye(col,light,.37*crest*turn),.018+.26*crest*turn)
                off=(UP*x+d*(.62*y))*w*(1.+.11*sin(3*u-.63*t))
                m.vertex(p+off,col,spindle,.84+.29*x+.08*t+.12*y)
            if k:m.band(first+(k-1)*n,n)
        last=first+rows*n
        m.faces.append(tuple(reversed(range(first,first+n))))
        m.faces.append(tuple(range(last,last+n)))
    # A secondary wind line changes speed on the next pivot. Preserve
    # the sky gap on the air and prism variants.
    path=[]
    for j in range(16):
        t=j/15
        u=(i*.29+.81*t)*tau
        width=wide*(1.34 if airy else 1.25)-18*t
        path.append(center+V((cos(u)*width,sin(u)*width,12-28*t+4*sin(2*u))))
    lock(m,spindle,path,[.2+sin(pi*j/15)**.67*(2.1 if not night else 1.4) for j in range(16)],
         edge,light,axis=UP,n=8,steps=1,flame=True)
    if kind=='storm':
        for j in range(2):
            u=tau*(.21*i+.5*j)
            front=V((cos(u),sin(u),0))
            side=V((-sin(u),cos(u),0))
            a=center+front*(wide+4)
            bolt=[a+side*18+UP*18,a+UP*3+front*7,
                  a+side*9+front*6-UP*4,a-side*17-UP*31]
            lock(m,spindle,bolt,[.7,3.1,2.4,.27],edge,light,n=8,steps=1,flame=True)


def visor(m,head,neck,kind):
    """A recessed face under a lifted metal rim. The hood has an
    open front so it cannot cover the glowing eyes in profile."""
    dark,body,edge,light,trim=TORNADOES[kind]
    airy=kind in ('wind','tempest')
    shade=kind in ('night','phantom','muted','dissonant')
    embers=kind in ('fire','pyre')
    helm=dye(body,trim,.32)
    silver=dye(trim,PEARL,.29)
    def at(x,y,z):return neck+V((x,y,z))
    m.sweep(head,[at(-9,0,-1),at(-3,0,17),at(1,0,30),at(5,0,45),at(9,0,52)],
            [(18,17),(28,26),(29,28),(24,22),(13,11)],dark if shade else body,22,4)
    m.sweep(head,[at(-19,0,-2),at(-20,0,17),at(-21,0,31),at(-9,0,40)],
            [(15,14),(22,18),(19,15),(14,13)],NIGHT,20,4)
    if kind in ('night','pyre','muted'):
        lock(m,head,[at(11,0,-8),at(13,0,26),at(10,0,49),at(29,0,64),at(61,0,62)],
             [(28,20),(35,28),(29,23),(18,13),.31],dark,dye(body,edge,.43),n=22)
    if kind=='dissonant':
        m.oval(head,at(-29,0,6),(10,17,23),edge,n=20)
        m.oval(head,at(-34,0,6),(11,15,20),NIGHT,n=20)
        axis=(ACROSS+FRONT*.28).normalized()
        for j in range(3):
            q=at(-43-j*10,0,6)
            arc(m,head,q,axis*(6+j*4),UP*(11+j*4),0,tau,1.2,1.2,glow(light,.59),16)
    else:
        # Twinned chin blades frame a shadowed mouth well clear of the palm.
        lock(m,head,[at(-22,0,13),at(-34,0,-2),at(-28,0,-21),at(-12,0,-39)],
             [(17,12),(12,8),(8,6),.23],dark,dye(body,edge,.44),n=15)
        for s,_ in SIDES:
            p=at(-20,s*12,13)
            lock(m,head,[p,at(-28,s*15,-5),at(-18,s*13,-19),at(-6,6*s,-24)],
                 [6.,6.2,3.7,.22],helm,edge,n=11,flame=embers)
    if kind=='storm':
        # From in front it glares from under the brow, over a torn mouth. In
        # profile the same light runs on into the eye.
        for s,_ in SIDES:
            lock(m,head,[at(-39,5*s,15),at(-41,11*s,20),at(-37,19*s,26),at(-30,25*s,31)],
                 [.5,4.3,3.6,.4],NIGHT,NIGHT,n=12)
            m.sweep(head,[at(-41.5,7*s,16),at(-44.5,12*s,20.5),at(-40,19*s,26),at(-33,24*s,30)],
                    [.3,2.5,1.9,.2],glow(light,1.25),10,3)
            lock(m,head,[at(-40,4*s,24),at(-45,12*s,28),at(-39,22*s,34),at(-26,31*s,42)],
                 [1.6,3.6,3.1,.3],helm,silver,n=11)
            maw=[at(-37,1*s,2),at(-38,5*s,5),at(-37,8*s,-1),at(-35,11*s,4),at(-32,14*s,0),at(-27,18*s,7)]
            lock(m,head,maw,[3.6,4.1,3.7,3.4,2.6,.4],NIGHT,NIGHT,n=9,steps=1)
            m.sweep(head,[q+V((-3.6,0,0)) for q in maw],[.5,1.,.7,.9,.5,.1],glow(light,1.1),8,1)
    for s,_ in SIDES:
        out=ACROSS*s
        eye=at(-25,s*22,24)
        gaze(m,head,eye,s,light,1.,.28)
        cheek=at(-12,23*s,9)
        plate(m,head,cheek,[(-15,7),(3,14),(19,13),(17,0),(6,-16),(-8,-24),(-6,-4)],
              8,dark,dye(helm,edge,.48),s,nick=.02)
        plate(m,head,at(-17,21*s,39),[(-26,-10),(-14,3),(-5,13),(17,14),(29,9),
                                           (16,-1),(1,-6),(-15,-12)],
              12.,helm,silver,s,nick=.016)
        lock(m,head,[at(-40,16*s,27),at(-26,29*s,38),at(-5,30*s,43),at(13,24*s,45)],
             [2.1,3.9,2.7,.23],helm,silver,n=10)
        lock(m,head,[at(-32,25*s,16),at(-12,31*s,21),at(5,29*s,30)],
             [.3,2.45,.27],body,edge,n=10,flame=True)
        # The temple and ear close the gap under the rear of the diadem.
        inset(m,head,at(0,29*s,28),s,8.1,trim,light,sides=14)
        for j in range(2 if airy else 3):
            q=at(-12+9*j,21*s,15)
            tip=at(25+j*6,31*s,5-j*10)
            stroke(m,head,q,q+V((22,19*s,-3-j*9)),tip,7.,dark,edge,out,bend=.65)
    lock(m,head,[at(-19,0,49),at(-31,0,40),at(-38,0,27),at(-41,0,12)],
         [10.,11.,6.,1.],helm,silver,n=14)
    if kind=='djinn':
        for j in range(3):
            q=at(1,0,38+8*j)
            m.oval(head,q,(38-5*j,36-5*j,14),0x392c61,.19 if j!=1 else -.19,22)
            if j==1:
                arc(m,head,q,FRONT*34,ACROSS*35,0,tau,2.6,2.6,GOLD)
        jewel(m,head,at(-35,0,30),at(-35,0,55),9,BRONZE,light)
        for j in (-1,0,1):
            lock(m,head,[at(5,7*j,54),at(29,11*j,81),at(72-12*j,9*j,74+6*j),
                         at(91-7*j,4*j,43-4*j)],[8,12,8,.25],
                 dark,edge if j else body,n=13)
        return
    for s,_ in SIDES:
        if airy:
            for j in range(2):
                a=at(-17,17*s,42-11*j)
                b=a+V((31,9*s,14))
                c=a+V((72,7*s,4))
                d=a+V((127+j*17,13*s,37-j*15))
                lock(m,head,[a,b,c,d],[(8,9),(9,14),(6,9),.23],helm if not j else body,
                     silver if not j else edge,n=17,steps=6)
                lock(m,head,[a+ACROSS*s*7,b+ACROSS*s*9,c+ACROSS*s*6,d],
                     [.39,2.4,1.5,.24],edge,light,n=9,steps=6,flame=True)
        elif kind=='storm':
            # A strike can leap the small gap between the ferrule and
            # the fork. Keep the two forks distinct in the side view.
            for j in range(2):
                a=at(30*j-15,16*s,42-8*j)
                b=a+V((21*j-7,13*s,24))
                c=b+V((34*j-11,s*13,58-j*9))
                fluted(m,head,[a,b-UP*8,b],[10,11,8],dark,silver,n=14)
                collar(m,head,b-UP*7,b+UP*2,9.7,trim,dark,n=14)
                zig=b+V((13,7*s,23))
                end=zig+V((-11,s*2,4))
                lock(m,head,[b+UP*5,zig,end,c],[4.4,5.8,4.6,.26],edge,light,n=10,steps=1,flame=True)
                m.sweep(head,[b+UP*6,zig+ACROSS*s*5,end+ACROSS*s*4,c],
                        [1.8,2.2,1.4,.13],glow(light,.78),8,1)
                lock(m,head,[end,end+V((19,6*s,8)),c+V((27,s*4,-12))],
                     [2,2.1,.24],body,light,n=8,steps=1,flame=True)
        elif kind=='prism':
            for j in range(3):
                a=at(12*j-17,17*s,41-j*6)
                jewel(m,head,a,a+V((18+j*13,s*13,48-j*4)),11,body,light if j==0 else edge)
        elif embers:
            for j in range(4):
                a=at(-18+9*j,17*s,40-7*j)
                b=a+V((6,9*s,26))
                c=a+V((27+12*j,7*s,39-6*j))
                d=c+V((-4+6*j,2*s,29-j*3))
                lock(m,head,[a,b,c,d],[11,13-j,7,.22],dark if j%2 else body,
                     0xffb737,n=15,steps=5,flame=True)
                lock(m,head,[b+ACROSS*(s*6),c+ACROSS*(s*4),d],
                     [3.8,3.2,.15],0xd64019,0xffec79,n=10,steps=5,flame=True)
        elif kind=='phantom':
            # Shell ridges and a webbed, swept ear for the brine spirit.
            for j in range(3):
                a=at(-13+8*j,17*s,44-6*j)
                tip=at(34+j*13,32*s,79-j*29)
                stroke(m,head,a,at(18+7*j,31*s,65-18*j),tip,
                       15,dark,edge,ACROSS*s,bend=.54,leaf=True)
                lock(m,head,[a,at(9+11*j,36*s,53-16*j),tip],
                     [6.,4.,.29],body,trim,n=12)
        elif kind=='muted':
            # The bell stands high behind the warden. No horns crossing it.
            for j in range(3):
                a=at(-11+12*j,17*s,41-j*4)
                lock(m,head,[a,a+V((17,12*s,18)),a+V((48,4*s,20+5*j))],
                     [9.,7.,.29],dark,trim,n=12)
        else:
            for j in range(3):
                a=at(-16+12*j,17*s,41-6*j)
                b=a+V((6,7*s,19))
                c=a+V((12+j*11,s*13,47-j*4))
                d=c+V((-4-3*j,s*3,14))
                fluted(m,head,[a,b,c,d],[12,10,5,.3],dark,
                       edge if j==1 else silver,n=14,rings=4)
                if j==0:
                    collar(m,head,a.lerp(b,.46),a.lerp(b,.84),13.4,trim,dark,n=15)
            if kind=='time' and m.name!='EternalEcho':
                q=at(12,6*s,38)
                arc(m,head,q,FRONT*46,UP*46,.56,3.7,2.8,.23,trim,16)
                for j in range(4):
                    t=1.6+.48*j
                    end=q+(FRONT*cos(t)+UP*sin(t))*46
                    m.oval(head,end,(3.3,3,3.3),glow(light,.51),n=8)


def focus(m,gem,c,kind):
    """A sliver of the storm set within the orbit of a broken brass cage."""
    _,_,edge,light,trim=TORNADOES[kind]
    q=c+V((-24,0,25))
    if kind=='prism':
        jewel(m,gem,q-UP*14,q+UP*19,12,edge,light)
    elif kind in ('fire','pyre'):
        for j in range(-1,2):
            p=q+V((j*6,j*3,-8))
            lock(m,gem,[p,q+V((j*6,j*5,1)),q+V((9*j,0,12)),q+V((6+j*8,j,25-10*abs(j)))],
                 [6,8,5,.24],0xf45014,0xffe875,n=12,flame=True)
    else:
        m.oval(gem,q,(10,10,11),glow(light,.49),n=18)
        for j in range(2):
            # Two arcs round the luminous heart. They rotate with Gem
            # and open towards the tips of the fingers.
            a=j*pi+.54
            points=[]
            for k in range(12):
                t=k/11
                u=a+t*pi*1.09
                width=9+t*5
                points.append(q+V((width*cos(u),-11+5*t,width*sin(u))))
            lock(m,gem,points,[.23+2.4*sin(i/11*pi) for i in range(12)],
                 edge,light,n=8,steps=1,flame=True)
        p=q-ACROSS*10.1
        white=glow(dye(light,PEARL,.79),1.09)
        for j in range(4):
            a=tau*j/4+.25
            d=V((cos(a),0,sin(a)))
            m.sweep(gem,[p,p+d*4,p+d*(10 if j%2 else 7)],[2.8,1.8,.21],white,8,2)
    if kind in ('time','djinn'):
        for j in range(2):
            a=j*pi+.41
            arc(m,gem,q,FRONT*16,UP*16,a,a+1.7,1.9,.22,trim,10)


def sleeve(m,arm,elbow,hand,a,b,c,s,kind):
    dark,body,edge,light,trim=TORNADOES[kind]
    airy=kind in ('wind','tempest')
    embers=kind in ('fire','pyre')
    out=ACROSS*s
    metal=dye(dark,trim,.36)
    gilt=dye(trim,IVORY,.23)
    lock(m,[arm,arm,elbow,elbow],[a,a.lerp(b,.67),b,c],[23,19,19,15],
         dark,body,n=18)
    for j in (-1,1):
        lock(m,arm,[a+FRONT*11*j,a.lerp(b,.49)+out*13+FRONT*12*j,
                    b+out*13+FRONT*7*j],[8,9,.37],body,edge,n=12)
    # Raised shoulder cap, back-swept vanes and an engraved medallion.
    m.oval(arm,a,(27,25,24),dark,n=20)
    p=a+out*19
    plate(m,arm,p,[(-29,4),(-21,21),(-7,28),(16,24),(34,18),(24,-6),(4,-23),(-15,-12)],
          14.,metal,trim,s,nick=.017)
    plate(m,arm,p+out*9,[(-21,5),(-5,24),(28,14),(14,-4),(3,-19),(-16,-7)],
          7.,dark,dye(trim,edge,.42),s,nick=.02)
    if m.name!='EternalEcho':
        inset(m,arm,p+out*15+UP*4,s,11.2,trim,light,sides=18)
    for j in range(2 if airy or kind=='storm' else 3):
        q=a+V((-12+13*j,(8+j*2)*s,16-3*j))
        r=q+V((19+5*j,11*s,20-j*4))
        tip=r+V((25+7*j,3*s,7-9*j))
        if kind=='prism':
            jewel(m,arm,q,tip,11,body,light if j==1 else edge)
        else:
            lock(m,arm,[q,r,tip],[(9,11),(6,8),.27],metal,edge if j else trim,
                 n=13,flame=embers)
    # Tuck the elbow guard into the upper arm. The elbow can fold
    # without leaving a flat cylinder cap behind the wrist.
    q=b+out*14+V((4,0,0))
    plate(m,arm,q,[(-10,-12),(-13,11),(-9,22),(7,25),(14,8),(15,-5),(5,-15)],
          11.,metal,dye(metal,trim,.63),s,nick=.023)
    for j in (-1,1):
        lock(m,arm,[q+V((1+8*j,7*s,15)),q+V((7*j,11*s,5)),q+V((2,7*s,-8))],
             [.3,1.74,.2],body,edge,n=8,flame=True)
    # An open seam runs along the bracer between two bevelled fittings.
    m.sweep(elbow,[b,b.lerp(c,.31),b.lerp(c,.78),c],[17,21.5,19,16],
            metal,n=20,steps=4)
    for v,w,r in ((.09,.28,23.8),(.73,.91,22.5)):
        collar(m,elbow,b.lerp(c,v),b.lerp(c,w),r,trim,dark,flare=-.09)
        collar(m,elbow,b.lerp(c,w),b.lerp(c,w+.05),r-.78,
               glow(light,.37),dark,n=16)
    mid=b.lerp(c,.51)+out*18
    plate(m,elbow,mid,[(-26,3),(-15,13),(11,17),(24,3),(11,-15),(-11,-16)],
          9.1,metal,gilt,s,nick=.012)
    if kind=='prism':
        jewel(m,elbow,mid+out*7-UP*9,mid+out*7+UP*12,9,body,light)
    else:
        inset(m,elbow,mid+out*7,s,8.5,trim,light,sides=14)
    for j in (-1,1):
        t=mid+V((11*j,6*s,-j*1.6))
        lock(m,elbow,[t+UP*7,t+V((4*j,s,0)),t-UP*7],
             [.2,1.3,.24],edge,light,n=8,flame=True)
    # The knuckles and base of the thumb travel with the palm. Individual
    # claw roots are left untouched so they close around the moving focus.
    m.sweep(hand,[c+V((6,0,1)),c+FRONT*11,c+V((-22,0,-3))],
            [(13,14),(18,15),(17,8)],body,n=18)
    plate(m,hand,c+V((-10,16*s,-3)),[(-15,8),(-3,13),(10,9),(12,-8),
                                      (3,-13),(-10,-8)],6.,body,metal,s)
    lock(m,hand,[c+V((-4,-9*s,3)),c+V((-12,-17*s,9)),c+V((-17,-19*s,18))],
         [8,6,3],body,edge,n=12)


def trails(m,brush,q,s,j,kind):
    """Four strokes of the same plume follow different beats of the cast."""
    dark,body,edge,light,trim=TORNADOES[kind]
    embers=kind in ('fire','pyre')
    airy=kind in ('wind','tempest')
    out=ACROSS*s
    if kind=='prism':
        tip=q+V((112-j*13,46*s,-50+52*j))
        jewel(m,brush,q,tip,19-j,body if j%2 else dark,light if j==1 else edge)
        jewel(m,brush,q+out*10,q.lerp(tip,.71)+out*24,10,body,edge)
        return
    if kind=='storm':
        # A painted storm cloud, then a forked lightning thread across
        # the outer plane. Avoid solid crossed spears at the tips.
        b=q+V((37,17*s,-12+8*j))
        c=q+V((75,35*s,-34+22*j))
        d=q+V((122-j*5,41*s,-56+j*46))
        lock(m,brush,[q,b,c,d],[17,18,11,.36],dark,body if j%2 else edge,n=14)
        path=[b+out*14,c+out*8,c+V((-9,12*s,9)),d]
        lock(m,brush,path,[2.1,4.6,3.3,.15],edge,light,n=9,steps=1,flame=True)
        m.sweep(brush,[path[0]+out,path[1]+out*4,path[2]+out*4,d],
                [.31,1.35,1.2,.15],glow(light,.82),8,1)
        if j%2:
            lock(m,brush,[c,c+V((19,13*s,4+5*j)),d+V((-13,6*s,-17))],
                 [4,3.,.2],body,light,n=9,steps=2,flame=True)
        return
    b=q+V((34,19*s,j*7))
    c=q+V((91+j*7,37*s,-19+j*17))
    if airy:
        b=q+V((45,17*s,9))
        c+=V((15,s*4,-18))
        d=q+V((169-j,46*s,33*j-76))
    elif embers:
        c+=V((-23+8*cos(j*3.5),0,j*12))
        d=c+V((31+9*sin(3*j+.78),6*s,24+j*9))
    else:
        d=c+V((26,s*4,j*11-9))
    paint=(dark,body,dark,body)[j]
    tip=(body,edge,trim,light)[j]
    lock(m,brush,[q,b,c,d],[(11,17),(13,16),(7,11),.19],
         paint,tip,n=15,steps=6,flame=embers)
    lock(m,brush,[q+out*9,b+out*13,c+out*7,d],[.26,3.1,2.2,.21],
         body,edge if j%2 else light,n=10,steps=6,flame=True)
    if embers:
        lock(m,brush,[b,c+out*6,d+V((11+9*j,-2*s,-11-4*j))],[6.,7.7,.1],
             body,0xffb737,n=11,flame=True)


def storm(m,kind):
    dark,body,edge,light,trim=TORNADOES[kind]
    p=V((4,0,99))
    chest=V((-10,0,136))
    root=m.bone('Body',p,chest,'Root')
    bow=m.bone('Vortex',chest,(-17,0,165),root)
    neck=V((-25,0,160))
    head=m.bone('Head',neck,neck+V((-4,0,36)),bow)
    for i in range(4):
        a=p+V((i*7,0,-23*i))
        spindle=m.pivot('Whirl'+str(i),a,root)
        mantle(m,spindle,a,i,kind)
    lock(m,[root,root,bow,bow,bow],[(10,0,67),p,chest,neck,neck+UP*14],
         [18,31,(47,33),(41,32),20],dark,body,n=24)
    for j in range(6):
        a=tau*j/6
        v=V((cos(a),sin(a),0))
        u=V((-sin(a),cos(a),0))
        lock(m,[root,root,bow,bow],[p-UP*18+v*18,p+v*27+u*8,chest+v*36+u*17,neck+v*25+u*24],
             [8,11,16,.47],dark,body if j%2 else edge,n=12)
    collar(m,root,p-UP*9,p+UP*7,37.,trim,dark,n=22)
    for j in range(-2,3):
        a=tau*j/10
        q=p+V((-36*cos(a),36*sin(a),-1))
        jewel(m,root,q+UP*6,q-UP*14,6.3,body,light)
    visor(m,head,neck,kind)
    for s,side in SIDES:
        a=chest+V((0,s*44,7))
        b=a+V((11,s*19,-41))
        c=b+V((-63,s*5,6))
        arm=m.bone('Gust'+side,a,b,bow)
        elbow=m.bone('Brace'+side,b,c,arm)
        hand=m.bone('Palm'+side,c,c+FRONT*32,elbow)
        sleeve(m,arm,elbow,hand,a,b,c,s,kind)
        for j in range(-1,3):
            q=c+V((-11,(j-.5)*9,7 if j<1 else -4))
            digit=m.pivot('Claw'+str(j+1)+side,q,hand)
            knuckle=q+V((-14,j*3,-5))
            r=q+V((-25,j*5,-1))
            tip=r+V((-12,j*2,20-2*j))
            lock(m,digit,[q,knuckle,r],[7.1,7.8,5.4],body,edge,n=12)
            fluted(m,digit,[r+V((4,0,-1)),r+V((-7,j,5)),tip],
                   [6.7,5,.23],dark,trim,n=12,rings=2)
            scale(m,digit,knuckle+ACROSS*(s*5),r+ACROSS*(s*4),ACROSS*s,
                  5.1,body,edge,ridge=2.6,rows=4)
        if s<0:
            m.pivot('Channel',c,hand)
            gem=m.pivot('Gem',c+V((-24,0,25)),hand)
            focus(m,gem,c,kind)
            m.pivot('Impact',c+V((-24,0,25)),gem)
        for j in range(4):
            q=chest+V((7-j*4,s*24,j*3))
            brush=m.pivot('Smoke'+str(j)+side,q,bow)
            trails(m,brush,q,s,j,kind)
