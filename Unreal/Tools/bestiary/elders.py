"""Rooted elders, cut-stone sentinels and the fault line colossi.
Arms, knuckles, hanging foliage, brow and planted feet stay independent."""
from .skin import *
from .gouache import fluted, stroke, scale
from .elder_craft import dye, glow, inset, plate, lock, collar, jewel, gaze

LILAC=(0xc37cff,.67,.0,1.21)
PULSE=(0x6dffac,.62,.0,1.21)
CHALK=0xefe5c5
# Dark core, carapace, light edge, rune, growth or stone, trim.
ELDERS={
    'treant':(0x452f32,0x805232,0xb98440,PULSE,'leaf',0x69932a),
    'blight':(0x292236,0x533445,0x955143,FIRE,'thorn',0xbe4032),
    'root':(0x2b2034,0x64435b,0xcc8059,LILAC,'root',0xc07594),
    'taproot':(0x321933,0x4c2243,0xbf7258,FIRE,'bone',0xcfab91),
    'stone':(0x302a39,0x70645d,0xb2a187,SUN,'shale',0x8da842),
    'frost':(0x172e55,0x4c8aba,0xc8f8ff,ICE,'quartz',0x88deff),
    'magmite':(0x45152a,0x42293a,0xb54c2c,FIRE,'slag',0xe45b23),
    'gem':(0x2a1a46,0x493572,0xc67fe6,LILAC,'quartz',0x9a52cf),
    'prism':(0x142044,0x32619c,0x72edfc,ICE,'crown',0x4775c1),
    'colossus':(0x251535,0x5f2f70,0xb784f0,ICE,'crown',0x8c4ab9),
    'construct':(0x1e2944,0x4c5282,0xabb8d9,ICE,'bronze',GOLD),
    'spark':(0x12213d,0x43588a,0xcaa657,SUN,'coil',GOLD),
    'core':(0x24233f,0x375372,0x659cdf,ICE,'forge',GOLD),
    'scar':(0x211833,0x4d2635,0xc25437,FIRE,'spine',0xb02f22),
    'brute':(0x3a1928,0x67373a,0xd6a360,FIRE,'boar',0xd09665),
    'fault':(0x3b1e37,0x763a3b,0xd48649,SUN,'crown',0xf1662e),
    'mirror':(0x1b294e,0x426396,0xcccbff,LILAC,'mirror',(0x929ebb,.48,.49,0.)),
    'sun':(0x432339,0x976551,0xd29b56,SUN,'mirror',GOLD),
    'night':(0x151429,0x332943,0x555380,LILAC,'spine',0x73338c),
    'dust':(0x3e3041,0x755765,0xe7a771,SUN,'tomb',0xcaaa78),
    'gate':(0x372735,0x5b4658,0xb29175,FIRE,'tomb',GOLD),
    'impact':(0x1f273c,0x285f6b,0xb07b46,ICE,'coil',GOLD),
}


def crystal(m,bone,a,b,width,paint,shine):
    first = len(m.coords)
    d=b-a
    k=a+d*.71
    m.sweep(bone,[a,a+d*.17,k,b],[width*.81,width,width*.74,.3],paint,6,1)
    m.sweep(bone,[k-d*.035,k+d*.016],[width*.794,width*.755],shine,6,1)
    m.horn(bone,k,k+d*.132,b+UP*2,width*.73,shine,6)
    m.coat_since(first, 'Ice' if m.substrate == 'Ice' else 'Crystal')


def foliage(m,bone,a,s,kind,color,light):
    """Leaves and thorns share the terminal fork, even as a branch twists."""
    if kind=='leaf':
        shade=0x1a4434
        mid=0x548633
        for j in range(5):
            t=tau*j/5+.071*a.x
            root=a+V((cos(t)*18,sin(t)*14,6*cos(2*t)))
            m.oval(bone,root,V((19,17,12)),dye(mid,color,.6 if j%2 else .11),t*.23,n=12)
            for k in range(4):
                w=t+k*1.67
                end=root+V((28*cos(w),s*(24+11*sin(w)),9+19*sin(w*.84)))
                bend=root+V((13*cos(w),s*24,19))
                leaf=dye(color,0xd1d65b,.32+.24*cos(3*w))
                stroke(m,bone,root,bend,end,10,shade,leaf,V((.12,s,.5)),
                       bend=.61,leaf=True,n=6)
        return
    for j in range(4):
        t=tau*j/4
        p=a+V((cos(t)*12,sin(t)*14,6*cos(2*t)))
        fluted(m,bone,[a-UP*13,p,p+V((6,s*7,11)),p+V((29,13*s,22+sin(t)*14))],
               [5,7,4,.25],dye(color,INK,.54),color,n=11,steps=3,rings=3)
        if j%2==0:
            inset(m,bone,p+ACROSS*(s*6),s,6.3,color,light,sides=12)


def face(m,head,jaw,style,dark,skin,edge,light,trim,wood,mach):
    """Temple, forehead, cheek and chin are distinct planes around the eyes."""
    hollow=m.name=='HollowGiant'
    rock=dye(skin,dark,.28)
    highlights=dye(skin,edge,.59)
    # A stronger slope across the bridge avoids a featureless domed head.
    m.sweep(head,[(-42,0,151),(-48,0,169),(-49,0,188),(-45,0,202),(-33,0,211)],
            [(24,22),(34,33),(32,34),(29,26),(17,16)],skin,23,4)
    m.sweep(head,[(-36,0,172),(-65,0,175),(-77,0,175)],
            [(32,18),(26,16),(18,12)],dark,19,5)
    m.sweep(jaw,[(-47,0,156),(-68,0,150),(-79,0,153)],
            [(27,18),(25,14),(18,10)],rock,19,4)
    # Dark recessed mouth, then the lip and a small number of teeth.
    m.sweep(jaw,[(-50,0,162),(-68,0,160),(-80,0,160)],
            [(19,6),(24,5),(16,4)],0x21131f,15,3)
    m.sweep(head,[(-46,0,208),(-70,0,192),(-81,0,178),(-87,0,165)],
            [(11,9),(14,10),(9,8),4],highlights if wood else skin,16,4)
    scale(m,head,(-50,0,214),(-87,0,173),V((-.8,0,.53)),
          11,dark,edge,ridge=4.2)
    if mach:
        # Nest the ribbed crown inside a heavy forged brow.
        m.sweep(head,[(-42,0,186),(-38,0,208),(-27,0,223),(-24,0,227)],
                [(36,36),(34,32),(23,18),(11,12)],dye(trim,skin,.41),24,4)
        collar(m,head,(-47,0,192),(-44,0,201),37.,trim,skin,n=24)
        for j in range(-2,3):
            a=V((-74,j*8,154))
            end=V((-71,j*7,117+abs(j)*6))
            fluted(m,jaw,[a,a+V((-6,0,-13)),end+UP*9,end],
                   [7,6,4.7,.4],dark,trim,n=11,steps=3)
    for s,_ in SIDES:
        # The near lip sits just below the socket, even when the jaw
        # opens and the near tusk rolls down with the hinge.
        eye=V((-68,s*26,177))
        gaze(m,head,eye,s,light,1.01 if not wood else .91,.34)
        brow=V((-65,s*24,192))
        plate(m,head,brow,[(-19,-9),(-13,3),(-1,12),(18,15),(30,10),
                           (26,3),(1,-8),(-12,-12)],14.,skin,highlights,s,nick=.017)
        scale(m,head,(-84,12*s,181),(-41,31*s,209),UP,9,skin,edge,ridge=6.)
        cheek=V((-48,28*s,174))
        plate(m,head,cheek,[(-11,-3),(-5,9),(13,15),(18,6),(11,-7),(1,-12)],
              9.2,rock,highlights,s,nick=.019)
        if hollow:
            # A cleft catches skylight on the leading cheek, with a
            # deep cut below it to divide the jaw from the helmet.
            plate(m,head,(-47,36*s,173),[(-15,-2),(-7,5),(8,8),(15,6),(8,-4),(1,-8)],
                  7.7,0x51506a,0x889bc3,s,nick=.03)
            lock(m,head,[(-60,37*s,171),(-46,43*s,166),(-27,39*s,174)],
                 [1.6,3.3,.41],dark,0x777499,n=9)
        if mach:
            inset(m,head,(-41,36*s,181),s,6.,trim,light,sides=12)
        else:
            # Temple plates and a downward sweep under the orbit. Face
            # markings follow Head, the beard and tusks follow Jaw.
            scale(m,head,(-61,29*s,171),(-30,38*s,164),ACROSS*s,7.,
                  dark,edge,ridge=5.,rows=5)
            plate(m,head,(-43,34*s,189),[(-8,-3),(-3,8),(9,12),(14,-1),(6,-14)],
                  7.8,rock,highlights,s,nick=.043)
            lock(m,head,[(-61,31*s,187),(-43,39*s,194),(-21,33*s,201)],
                 [2.1,4,.25],rock,highlights,n=10,bark=wood)
        plate(m,jaw,(-66,21*s,150),[(-15,2),(-8,8),(12,9),(22,4),(8,-11),(-8,-9)],
              7,rock,highlights,s)
        for j in range(3):
            a=V((-79+6*j,s*(14+4*j),156))
            fluted(m,jaw,[a,a+UP*4,a+V((-1,0,9-j))],[3,2.57,.31],
                   rock,edge if mach else CHALK,n=8,steps=2,rings=1)
        if wood:
            # Rifts in the brows, a split trunk nose and twisted root beard.
            for i in range(3):
                q=V((-81+i*5,s*(16+5*i),187+4*i))
                lock(m,head,[q,q+V((13,8*s,7)),q+V((35,5*s,17))],
                     [2,4,.37],dark,edge,bark=True,n=9)
                start=V((-74+4*i,s*(4+8*i),149))
                lock(m,jaw,[start,start+V((-8,s*5,-21)),start+V((8,s*3,-41+9*i)),
                            start+V((7,-s,-52+11*i))],
                     [7,6,4,.3],skin,trim if i==1 else edge,bark=True)
        elif style in ('boar','spine','slag'):
            near=s<0
            # Split the silhouette so the eyes remain visible above both tusks.
            begin=V((-62,s*24,149))
            turn=V((-89,s*29,150 if near else 157))
            last=V((-110,32*s,174 if near else 188))
            tip=V((-107 if near else -99,35*s,182 if near else 208))
            horn=IVORY if style=='boar' else dye(trim,edge,.48)
            if hollow:horn=dye(horn,0xd9a08a,.42)
            fluted(m,jaw,[begin,turn,last,tip],[13,10.4,4.86,.24],dark,horn,n=16,steps=5)
            collar(m,jaw,begin.lerp(turn,.27),begin.lerp(turn,.57),13.6,
                   dye(edge,skin,.63),rock,n=14)
        elif not mach and m.name!='CrystalColossus':
            for j in range(3):
                a=V((-32+j*11,s*16,191))
                tip=a+V((19+j*9,s*(14-j*4),31+11*j))
                jewel(m,head,a,tip,11,trim if style!='shale' else skin,edge)
        if mach:
            plate(m,head,(-47,27*s,208),[(-17,-7),(-11,11),(5,18),(19,11),(20,-5),(-6,-11)],
                  7.,skin,trim,s)
            lock(m,head,[(-73,13*s,199),(-63,25*s,218),(-41,23*s,226),(-22,12*s,227)],
                 [3,5,3,.6],skin,trim,n=12)
            p=V((-28,33*s,203))
            inset(m,head,p,s,11,skin,light)
            for i in range(3):
                a=V((-33+9*i,s*(14+3*i),210-i*5))
                q=a+V((4,4*s,10+4*i))
                lock(m,head,[a,q,q+V((19+4*i,3*s,8))],[7,6,.24],skin,edge,n=10)
    if not mach:
        # The brow splits into an asymmetric crag over a narrow,
        # inlaid seam. Avoid a smooth helmet silhouette on living rock.
        for j in (-1,0,1):
            start=V((-78,13*j,186-abs(j)*2))
            crest=V((-54,21*j,207-abs(j)*5))
            blade=V((-27+4*j,22*j,222-abs(j)*9))
            if wood:
                lock(m,head,[start,crest,blade],[6.,10.,1.1],skin,edge,n=14,bark=True)
            else:
                fluted(m,head,[start,crest,blade],[8.,12.,2.2],dark,
                       dye(skin,edge,.51),n=14,steps=4,rings=2,rough=.84)
                scale(m,head,start,blade,UP,12.6,rock,highlights,ridge=8.)
        if hollow:
            # These small scorched cracks stay visible after the
            # boss-specific ash wash. Retain a cold eye in the shadow.
            lock(m,head,[(-68,-20,205),(-57,-25,199),(-50,-32,201),(-41,-37,192)],
                 [.35,1.24,.89,.37],0x6d3647,0xd08444,n=8,flame=True)
            plate(m,head,(-44,-25,197),[(-18,6),(-2,18),(15,13),(23,2),(8,-11),(-12,-12)],
                  15.,rock,highlights,-1,nick=.079)
            inset(m,head,(-44,-38,200),-1,6.,skin,light,sides=12)
    if wood:
        lock(m,head,[(-62,0,205),(-76,0,190),(-88,0,170)],[9,7,4],
             dark,edge,bark=True,n=15)


def step(m,calf,heel,knee,ankle,s,wood,mach,dark,skin,edge,light,trim):
    """Kneecap, shin, heel and three planted rays. Keep soles at zero."""
    washed=dye(skin,edge,.49)
    if wood:
        lock(m,calf,[knee,knee.lerp(ankle,.41),ankle],[20,21,16],dark,skin,n=18,bark=True)
    else:
        m.sweep(calf,[knee,knee.lerp(ankle,.2),ankle],[19,22,18],skin,17,4)
        collar(m,calf,knee.lerp(ankle,.54),knee.lerp(ankle,.81),22,
               trim if mach else washed,dark,n=14)
    plate(m,calf,knee+V((-6,15*s,1)),[(-17,8),(-5,16),(8,14),(19,6),
                                      (15,-6),(3,-16),(-11,-12)],
          9.,skin,washed,s,nick=.03)
    plate(m,calf,knee+V((-18,6*s,0)),[(-8,7),(1,15),(11,9),(12,-8),(-4,-16)],
          13,dark,skin,s,nick=.05)
    if not wood:
        inset(m,calf,knee+V((-9,22*s,1)),s,7.3,trim if mach else skin,light,sides=13)
    # The heel block has a rolled bevel in place of a floating round pad.
    m.sweep(heel,[ankle+V((15,0,-8)),ankle+V((0,0,-6)),ankle+V((-19,0,-7)),
                  ankle+V((-28,0,-9))],[(14,9),(21,12),(20,11),(14,8)],dark,20,4)
    plate(m,heel,ankle+V((-6,18*s,-6)),[(-20,3),(-9,12),(7,13),(21,2),
                                       (19,-7),(4,-10),(-16,-9)],7.,skin,washed,s)
    for j in range(-1,2):
        a=ankle+ACROSS*j*12
        end=a+V((-41-4*(1-abs(j)),j*7,-17))
        if wood:
            lock(m,heel,[a,a+V((-16,j*5,-4)),end+UP*3,end+FRONT*9],
                 [10,10,4,1],skin,edge,bark=True,n=11)
            root=a+V((7,j*4,-3))
            lock(m,heel,[root,root+V((14,5*j,-5)),root+V((26,j*8,-13))],
                 [8,5,1.1],dark,skin,n=10,bark=True)
        else:
            m.sweep(heel,[a,end+V((14,0,11)),end+V((5,0,8)),end+UP*4],
                    [(9,8),(11,11),(9,9),(6,5)],skin if j else washed,13,3)
            scale(m,heel,a+V((-6,0,4)),end+UP*7,UP,9,skin,washed,ridge=5.,rows=4)
            plate(m,heel,end+V((14,9*s,9)),[(-15,-4),(-9,7),(3,12),(13,7),
                                                 (15,-3),(7,-9),(-12,-9)],
                  5.1,skin,washed,s,nick=.019)


def hollow_rim(m,arm,a):
    """Soot, cracked basalt and a last ember around the spent furnace.

    The seven segments are made in the widened shoulder's space.
    Return the edges into the dark socket, leaving gaps at each break.
    """
    center=a+V((0,-38,1))
    def place(angle,radius,height):
        return center+V((-cos(angle)*radius,-height,sin(angle)*radius))
    # Keep the hollow open. An inner bevel lets the dark face recede
    # behind a broken lip, while a few seams still catch furnace light.
    soot=0x231831
    flint=0x624a5d
    hot=0xd56a48
    for i in range(7):
        a0=i*tau/7+.056
        a1=i*tau/7+.811
        lip=0xad7763 if i%2 else 0x786071
        shape=((20,5,soot),(24,11,soot),(27,17,flint),(30,20,lip),
               (32,19,flint),(37,20,flint),(43,16,lip),(47,12,flint),(49,4,soot))
        first=len(m.coords)
        n=9
        for j,(radius,height,dye0) in enumerate(shape):
            for k in range(n):
                u=k/(n-1)
                angle=a0+(a1-a0)*u
                chip=1.26*cos(17.61*angle+1.91*j)+.87*cos(4.9*angle+j)
                color=dye0
                if j==2 and i in (0,3,5) and k in (2,3,4,5):
                    color=glow(hot,.43)
                p=place(angle,radius+chip,height+chip*.5-2.8*abs(u*2-1)**4)
                idx=m.vertex(p,color,arm,.83+.29*sin(angle)+.14*chip)
                if j and k:m.faces.append((idx-n-1,idx-n,idx,idx-1))
        for u,k in ((0.,0),(1.,n-1)):
            angle=a0+(a1-a0)*u
            cap=m.vertex(place(angle,35,1),soot,arm,.68)
            for j in range(1,len(shape)):
                v=first+(j-1)*n+k
                m.faces.append((cap,v,v+n) if k else (cap,v+n,v))
        # A chisel scar runs into an inlaid piece of brass.
        angle=(a0+a1)*.5
        origin=place(angle,35,20)
        if i in (0,2,4,6):
            inset(m,arm,origin,-1,4.1,0x98604d,hot,sides=10)
        else:
            p=place(angle-.12,32,21)
            q=place(angle+.07,37,22)
            r=place(angle+.04,43,18)
            m.sweep(arm,[p,q,r],[.36,1.52,.28],glow(hot,.49),7,2)


def gauntlet(m,arm,fore,hand,a,b,c,s,style,dark,skin,edge,light,trim,wood,mach):
    washed=dye(skin,edge,.53)
    hollow=m.name=='HollowGiant'
    casing=trim if mach else washed
    # Each shoulder has separate plates. Leave the front of the boss's
    # shoulder open for the ore, broken arch or furnace in the finale.
    cap=a+ACROSS*(s*24)
    plate(m,arm,cap,[(-31,5),(-24,23),(-5,35),(24,31),(35,12),(31,-14),
                    (3,-33),(-21,-22)],13,skin,casing,s,nick=.043 if not mach else .007)
    if not mach and not wood and not hollow:
        plate(m,arm,cap+ACROSS*(s*9),[(-22,-2),(-6,27),(14,24),(25,1),
                                     (5,-29),(-14,-18)],8,dark,washed,s,nick=.041)
        if m.name!='CrystalColossus':
            inset(m,arm,cap+ACROSS*(s*16),s,12.,skin,light)
    if wood:
        # A knot cut into the live bough. Each uneven ring shares the
        # shoulder control, including the small spray of young leaves.
        darkwood=dye(skin,dark,.48)
        for j in range(4):
            points=[]
            for i in range(16):
                t=i/15
                angle=t*tau+2.83*j
                d=24-4.1*j-2.2*t
                p=cap+V((d*cos(angle),s*(8+2*j),d*.84*sin(angle)))+UP*3
                points.append(p)
            lock(m,arm,points,[1.8+1.31*sin(i/15*pi) for i in range(16)],
                 darkwood,edge,steps=1,n=7,bark=True)
        inset(m,arm,cap+V((1,s*14,3)),s,7.,skin,light,sides=12)
        for j in range(6):
            p=cap+V((15+4*sin(j*2.7),s*8,12+j*3))
            stroke(m,arm,p,p+V((7,15*s,7)),p+V((8+7*sin(2.1*j),s*16,-18+8*sin(.9*j))),
                   6.1,skin,trim,ACROSS*s,leaf=style=='leaf',n=6)
    # A swept ridge binds the elbow to the forearm. The wrist and
    # three finger blocks are independent of the sliding elbow guard.
    if wood:
        for j in (-1,0,1):
            p=b+ACROSS*s*14+UP*(j*9)
            lock(m,fore,[p,p.lerp(c,.45)+V((-5,18*s,4*j)),c+V((-2,19*s,10*j))],
                 [6,7,5],dark,edge if j==1 else skin,n=10,bark=True)
    else:
        collar(m,fore,b.lerp(c,.19),b.lerp(c,.42),27.7,casing,dark,n=18)
        collar(m,fore,b.lerp(c,.8),b.lerp(c,.98),26.,casing,dark,n=18)
        mid=b.lerp(c,.54)+ACROSS*(s*24)
        plate(m,fore,mid,[(-19,6),(-8,14),(12,16),(22,4),(17,-11),(5,-17),(-18,-11)],
              9.6,skin,casing,s,nick=.024)
        if hollow:
            for t in (-1,1):
                q=mid+ACROSS*(s*4)
                start=q+V((-18,0,t*12-6))
                curl=q+V((-2,3*s,t*17-1))
                end=q+V((18,1*s,t*11+8))
                lock(m,fore,[start,curl,end],[1.7,4,.35],skin,0xb0c8dd,n=9)
        if m.name!='CrystalColossus':
            source=0xff6f17 if hollow else light
            inset(m,fore,mid+ACROSS*s*6.4,s,9.2,casing,source,sides=16)
            for j in (-1,1):
                d=V((12*j,7*s,5*j))
                m.sweep(fore,[mid+d+UP*5,mid+d+V((1.5,0,0)),mid+d-UP*5],
                        [.28,1.6,.34],glow(source,.57),7,2)
    palm=c+V((-9,s*19,-6))
    plate(m,hand,palm,[(-18,2),(-13,17),(7,19),(21,6),(19,-6),(4,-18),(-17,-14)],
          9.,skin,casing,s,nick=.016)
    if not wood:
        for k in (-1,0,1):
            origin=palm+V((6*k,8*s,2*k))
            m.sweep(hand,[origin+UP*8,origin,origin-UP*9],[.3,1.59,.34],
                    glow(0xfc5512 if hollow else light,.51),7,2)


def construct(m,arm,chest,a,s,style,dark,skin,edge,light,trim):
    # Recess the luminous core in a bevelled socket and a second forged ring.
    out=ACROSS*s
    center=a+out*31
    inset(m,arm,center,s,31,trim,light,sides=28)
    for j in range(8):
        d=V((cos(tau*j/8),0,sin(tau*j/8)))
        p=center+d*24+out*7
        m.oval(arm,p,(2.7,2,2.7),dark,n=9)
        m.oval(arm,p+out*1.34,(1.6,1.4,1.6),edge,n=8)
    if m.name=='StoneProcession':
        # Keep the processional arch and both bells clear of the exhaust vents.
        return
    for j in range(2 if style!='coil' else 3):
        p=a+V((29+11*j,-11*s*j,5))
        q=p+V((19,0,37+11*j))
        collar(m,chest,p,q,11.7,skin,dark,n=13)
        collar(m,chest,q-UP*5,q+UP*5,13.4,trim,dark,n=14)
        jewel(m,chest,q,q+UP*21,8.3,skin,light)


def giant(m,kind):
    dark,skin,edge,light,style,trim=ELDERS[kind]
    wood=style in ('leaf','thorn','root','bone')
    mach=style in ('bronze','tomb','forge','coil')
    m.substrate = 'Bark' if wood else 'Iron' if mach else 'Rock'
    if style in ('quartz', 'crown'):
        m.substrate = 'Ice' if kind == 'frost' else 'Crystal'
    if style == 'mirror':
        m.substrate = 'Steel'
    m.materials.update({light:'Rune', trim:'Bronze' if mach else m.substrate, GOLD:'Gold'})
    if style == 'leaf':
        m.materials[trim] = 'Leaf'
    hollow=m.name=='HollowGiant'
    if hollow:
        # The furnace has gone cold except in the damaged rim and hand.
        # Paint the basalt towards slate blue to hold the silhouette at dusk.
        dark,skin,edge,trim=0x20213a,0x404060,0x899cc2,0x806179
    rad=1.07 if style in ('spine','boar','coil') else 1.
    trunk=m.bone('Body',(8,0,79),(3,0,124),'Root')
    chest=m.bone('Heart',(3,0,124),(-23,0,173),trunk)
    m.pivot('Bough' if wood else 'Basalt' if not mach else 'Pulley',(23,0,145),chest)
    m.sweep([trunk,trunk,chest,chest,chest],[(7,0,67),(14,0,93),(5,0,129),(-6,0,155),(-17,0,174)],
            [(26,25),(37,31),(47,38),(62,43),(29,25)],dark,24,4)
    for j in range(9 if wood else 6):
        t=tau*j/(9 if wood else 6)
        def rib(x,z,r,tw):
            return V((x+r*cos(t+tw),r*1.32*sin(t+tw),z))
        a,b,c,d=rib(9,76,21,0),rib(13,105,24,.27),rib(3,141,35,.45),rib(-15,165,26,.67)
        if wood:
            lock(m,[trunk,trunk,chest,chest],[a,b,c,d],[11,10.5,17,16],
                 dark,skin if j%2 else edge,bark=True,n=15)
            fluted(m,chest,[c,c+UP*30,c+V((22,0,41))],[9,6,.22],dark,skin,n=11)
        else:
            m.sweep([trunk,trunk,chest,chest],[a,b,c,d],[14,15,25,19],skin,14,4)
            if j%2==0:
                pos=c+V((cos(t+.45),sin(t+.45),0))*25
                m.oval(chest,pos,(4,5,11),glow(light,.57),n=12)
    if not wood:
        collar(m,trunk,(11,0,78),(11,0,93),39.,skin,dark,n=22)
        for s,_ in SIDES:
            for j in range(3):
                p=V((16,s*(33+j*4),83+j*13))
                plate(m,trunk,p,[(-29,1),(-2,12),(24,8),(34,1),(24,-9),(-5,-5)],
                      8,skin,dye(skin,edge,.54),s,nick=.03)
    head=m.bone('Head',(-26,0,150),(-57,0,181),chest)
    jaw=m.bone('Jaw',(-50,0,158),(-81,0,153),head)
    face(m,head,jaw,style,dark,skin,edge,light,trim,wood,mach)
    for s,side in SIDES:
        if wood:
            a=V((-35,s*19,197))
            b=V((-14,41*s,214))
            c=V((6,s*55,248 if style!='root' else 225))
            twig=m.bone('Crown'+side,a,b,head)
            lock(m,twig,[a,b,c],[13,9,3],dark,skin,n=14,bark=True)
            lock(m,twig,[b,b+V((-6,23*s,15)),b+V((-19,23*s,39))],
                 [7,4,.27],skin,edge,n=11,bark=True)
            foliage(m,twig,c,s,style,trim,light)
        hip=V((13+11*s,23*s,89))
        knee=V((-11+s*18,s*32,56))
        ankle=V((12+s*23,34*s,19))
        thigh=m.bone('Leg'+side,hip,knee,trunk)
        calf=m.bone('Leg'+side+'Shin',knee,ankle,thigh)
        heel=m.pivot('Leg'+side+'Foot',ankle,calf)
        m.sweep([thigh,thigh,calf,calf],[hip,knee,knee.lerp(ankle,.48),ankle],[19,17,16,21],dark,16)
        step(m,calf,heel,knee,ankle,s,wood,mach,dark,skin,edge,light,trim)
        a=V((-4,s*56*rad,150))
        b=a+V((14,s*14,-54))
        c=b+V((-48,s*4,-22))
        arm=m.bone('Arm'+side,a,b,chest)
        fore=m.bone('Crook'+side,b,c,arm)
        hand=m.bone('Knuckle'+side,c,c+V((-21,0,-11)),fore)
        m.sweep([arm,arm,fore,fore],[a,a.lerp(b,.56),b,c],[24,20,17,21],dark,18)
        m.oval(arm,a,(34,31,36),skin,.45,24)
        m.oval(arm,b,(21,19,21),skin,n=16)
        m.sweep(fore,[b,b.lerp(c,.32),b.lerp(c,.88),c],[17,26,27,22],skin,16,4)
        m.oval(hand,c+V((-8,0,-7)),(27,25,23),skin,-.4,18)
        if s<0:
            m.pivot('Impact',c+V((-38,0,-14)),hand)
        for j in range(-1,2):
            p=c+V((-14,j*14,-12))
            f=m.pivot('Finger'+str(j+1)+side,p,hand)
            if wood:
                lock(m,f,[p,p+V((-25,j*3,-9)),p+V((-44,j*7,-4)),p+V((-52,j*7,7))],
                     [10,8,4,.3],skin,edge,bark=True,n=13)
            else:
                m.sweep(f,[p+UP*14,p+V((-14,0,6)),p+V((-12,0,-13)),p+V((1,0,-19))],
                        [10,12,13,9],skin,13,4)
                plate(m,f,p+V((-11,9*s,-3)),
                      [(-11,5),(-7,14),(5,17),(11,8),(9,-12),(-9,-9)],
                      6.,skin,dye(skin,edge,.57),s,nick=.04)
        m.sweep(hand,[c+V((2,-18*s,4)),c+V((-14,-21*s,8)),c+V((-24,-21*s,3))],[10,9,7],skin)
        gauntlet(m,arm,fore,hand,a,b,c,s,style,dark,skin,edge,light,trim,wood,mach)
        if wood:
            for j in range(-2,3):
                u=V((j*10,s*(25-3*abs(j)),15))
                lock(m,arm,[a+u,a+u+V((-12,s*4,-27)),b+u],[9,7,.4],skin,edge,n=10,bark=True)
            p=a+V((8,s*9,24))
            branch=m.pivot('Branch'+side,p,arm)
            end=p+V((37,14*s,52))
            lock(m,branch,[p,p+V((15,s*8,36)),end+UP*11],[14,10,.45],dark,skin,n=14,bark=True)
            foliage(m,branch,end,s,style,trim,light)
        elif mach:
            construct(m,arm,chest,a,s,style,dark,skin,edge,light,trim)
        elif style=='shale':
            for j in range(5):
                q=a+V(((j-2)*12,s*15,19+7*sin(j*2.38)))
                plate(m,arm,q,[(-13,0),(-3,11),(8,14),(15,6),(9,-8),(-11,-6)],
                      12.,skin,trim,s,nick=.12)
        elif not hollow and m.name!='CrystalColossus':
            for j in range(-2,3):
                p=a+V((j*12,s*13,17))
                tip=p+V((13+j*16,s*12,52-9*abs(j)))
                jewel(m,arm,p,tip,13,trim if j%2 else skin,edge if j%2 else light)
            for j in range(3):
                p=b.lerp(c,.25+j*.26)+V((0,16*s,8))
                jewel(m,fore,p,p+V((8,4*s,28-j*6)),8,edge,light)
    if hollow:
        # Continue the ash armour around the far side of the balled
        # shoulder. The broad central opening belongs to the finale.
        for j in range(3):
            p=V((67,-25,159-j*21))
            plate(m,'Basalt',p,[(-23,6),(-11,18),(8,16),(23,2),(13,-11),(-13,-15)],
                  11.,0x35283e,0x85505a,-1,nick=.047)
            q=p+V((2,-8,5))
            lock(m,'Basalt',[q+V((-11,1,3)),q,q+V((11,0,1))],
                 [.35,1.14,.23],0x872231,0xe67437,flame=True,n=7)
    if style=='mirror':
        disk=m.pivot('Mirror',(33,0,156),chest)
        for j in range(10):
            a=tau*j/10
            d=V((0,cos(a),sin(a)))
            p=V((33,0,156))+d*79
            jewel(m,disk,p,p+d*38,14,trim,light)


def chimney(m,bone,a,b,r,phase):
    """Chipped flues of a dormant kiln. A broken ridge separates the
    polished slate face from the seam of old copper under the shoulder."""
    d=(b-a).normalized()
    x=d.cross(ACROSS).normalized()
    y=d.cross(x).normalized()
    core=0x242339
    ash=0x515674
    slate=0x95a1bb
    brass=0xb77356
    # Broad irregular planes with a narrow return beside each arris.
    ring=((-1.,-.19),(-.98,-.01),(-.72,.53),(-.51,.67),(.12,.82),(.25,.84),
          (.81,.42),(.92,.32),(.94,-.1),(.82,-.36),(.16,-.71),(-.11,-.72),
          (-.78,-.49),(-.88,-.46))
    # Return the winding to a counter-clockwise order around the spine.
    ring=tuple(reversed(ring))
    n=len(ring)
    shape=((0.,.72,core),(.15,1.,core),(.26,.93,ash),(.31,.94,0x6f6072),
           (.34,.87,core),(.48,.84,ash),(.73,.56,ash),(.786,.53,slate),
           (.81,.45,ash),(.963,.18,slate),(1.,.065,ash))
    first=len(m.coords)
    for j,(t,w,c) in enumerate(shape):
        for k,(u,v) in enumerate(ring):
            skew=.128*sin(phase+u*4.3+v*2)*sin(pi*t)**2
            amber=(u<-.4 and j in (2,3,4,7))
            col=dye(c,brass,.63 if amber else .0)
            shading=.78+.29*v+.17*u+.16*cos(k*2+phase)+.24*t
            p=a.lerp(b,t+skew)+x*(r*(w*u+.19*sin(t*pi)*sin(phase)))+y*(r*v*w)
            m.vertex(p,col,bone,shading)
        if j:m.band(first+(j-1)*n,n)
    last=first+n*(len(shape)-1)
    m.faces.append(tuple(reversed(range(first,first+n))))
    m.faces.append(tuple(range(last,last+n)))
    base=a.lerp(b,.22)+y*r*.67
    joint=a.lerp(b,.44)+y*r*.69+x*(r*.32)
    tip=a.lerp(b,.78)+y*r*.37-x*(r*.09)
    lock(m,bone,[base,joint,tip],[r*.13,r*.21,.22],0x382e4b,0xb3adc2,n=10,steps=4)
    # The light splits into short weak discontinuities by the broken edge.
    m.sweep(bone,[base-x*(r*.38),base-x*(r*.15)+d*(r*.23),joint-y*.53],
            [.3,1.2,.21],glow(0xbe6334,.31),8,2)
