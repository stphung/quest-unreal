"""Flower Toad, sculpted on the original lunging amphibian skeleton."""
from .skin import *
from .bloom import satin, tint
from .gouache import fluted, glass_eye, scale, stroke

BACK=0x42735a
MOSS=0x92a13f
MINT=0xa0bd76
DEEP=0x1c413e
DARK=0x122938
BONE=0xefcc83
CHEEK=0x44714d
TONGUE=0xbe3d38
OCHRE=0xd98d37


def pouches(m):
    # Taut amber vocal sac, with vertical fluting from the joint under the jaw.
    bone='Sac'
    m.oval(bone,(-49,0,44),(40,46,25),satin(0xc46227,.64),.15,n=32)
    for s,_ in SIDES:
        for j in range(6):
            a=.23+j*.423
            points=[]
            for i in range(10):
                z=-1.28+.205*i
                q=a+.08*sin(z*2+j*.24)
                points.append((-49-40*cos(q)*cos(z),s*46*sin(q)*cos(z),44+25*sin(z)-6.3*cos(q)*cos(z)))
            m.sweep(bone,points,[.65+.47*sin(pi*j/9) for j in range(10)],satin(0xe69e47,.66),n=7,steps=1)
    m.sweep('Chin',[(-105,0,61),(-86,0,56),(-52,0,54),(-21,0,55),(-9,0,63)],
            [(12,5),(46,10),(58,13),(49,9),(23,8)],satin(BONE,.72),30,steps=5)
    m.oval('Chin',(-61,0,64),(44,53,7),TONGUE,.04,22)
    for s,_ in SIDES:
        m.sweep('Chin',[(-105,8*s,61),(-92,34*s,57),(-63,54*s,54),(-36,55*s,53),(-16,42*s,57)],
                [1.5,3,5,4,.4],satin(0x966433),n=12,steps=5)
        m.sweep('Chin',[(-105,8*s,64),(-92,34*s,61),(-63,54*s,60),(-36,54*s,62),(-16,42*s,67)],
                [2.0,3.5,6,6,.5],satin(0xffdf91),n=12,steps=5)
        for i in range(5):
            x=-83+i*10
            y=(47+11*sin(i*.76))*s
            fluted(m,'Chin',[(x,y,61),(x-2,y+s*.6,67),(x+1,y,75-i)],
                   [3.6,2.73,.2],0xb37a3b,0xffebc1,n=10,steps=3)
        fluted(m,'Chin',[(-91,35*s,58),(-96,39*s,66),(-93,41*s,75),(-89,42*s,80)],
               [5.6,4.65,2.2,.25],0xa8612d,0xffeaad,n=15)


def mask(m,s):
    def p(x,y,z):return V((x,y*s,z))
    N=ACROSS*s
    head='Head'
    # A dark stripe from the nasal ridge through the eye to the tympanum.
    m.sweep(head,[p(-105,15,79),p(-88,40,85),p(-60,57,92),p(-24,54,86),p(-4,43,78)],
        [(3,4),(6,10),(9,14),(8,12),1],DEEP,18,steps=5)
    m.oval(head,p(-53,43,104),(32,25,25),satin(BACK),.19,26)
    m.oval(head,p(-56,58,105),(21,10.6,16),satin(DARK),.29,22)
    glass_eye(m,head,p(-61,63,104),s,0xf3ac2a,1.23,angle=.23)
    m.sweep(head,[p(-86,41,90),p(-69,64,94),p(-52,67,96),p(-38,59,101)],
            [.64,3.8,4.3,.46],satin(MOSS),n=13,steps=4)
    # The brow and facial ridge are continuous in profile.
    m.sweep(head,[p(-96,25,88),p(-85,43,97),p(-69,59,113),p(-45,60,121),
                  p(-27,54,129),p(-10,43,145)],
            [(2,1),(6,6),(7,8),(10,13),(7,9),.5],satin(0x6f953e),21,5)
    fluted(m,head,[p(-74,57,112),p(-58,66,118),p(-38,67,123),p(-24,57,132),p(-10,43,145)],
           [4.,5.5,6.3,5.1,.21],0x617c2c,0xe7c670,n=16)
    m.sweep(head,[p(-93,37,87),p(-64,58,82),p(-37,60,80),p(-17,52,85)],
            [(2,3),(4,5),(5,4),1.6],satin(MOSS),n=15,steps=4)
    m.oval(head,p(-97,29,87),(6.2,4,3.8),satin(DEEP),-.26,14)
    m.oval(head,p(-98,31.6,89),(3.6,2.2,2.4),DARK,-.27,14)
    m.sweep(head,[p(-107,13,73),p(-91,39,72),p(-61,56,72),p(-30,61,72),p(-9,46,85)],
            [2,4,5,6,.6],satin(0xcca95a),n=14,steps=6)
    m.sweep(head,[p(-107,14,71),p(-91,39,68),p(-61,56,66),p(-30,60,68),p(-15,50,80)],
            [1.4,2.,3.,3.,.6],satin(DARK),n=12,steps=5)
    for j in range(5):
        at=p(-91+j*4,35+5*j,95+j*3.8)
        m.oval(head,at,(2.9,2.3,1.77),satin(0xd2bb58),.4,n=11)
    for j in range(4):
        z=88+j*7
        a=p(-39+j*1.1,60,z)
        scale(m,head,a,p(-7+j*5,52,z+13+j*1.8),N,8.-.52*j,
              0x295946,0x84a541,ridge=4.8,rows=8)
    for j in range(7):
        u=j/6
        at=p(-82+55*u,49+12*sin(u*2.3),79+5*sin(u*6.1))
        r=1.5+1.72*abs(sin(j*2.13))
        m.oval(head,at,(r,r,r*.84),OCHRE if j%3 else DEEP,n=10)
    for j in range(4):
        fluted(m,head,[p(-43+10*j,45,110-j*1.5),p(-34+11*j,49,117-j),
                       p(-19+11*j,43,131-j*3)],
               [6,5,.3],BACK,MOSS,n=13,steps=3)


def legs(m,s,side):
    N=ACROSS*s
    for front in (True,False):
        name=('Front' if front else 'Hind')+side
        a,b,c=map(V,[(-21,s*40,66),(-4,s*64,33),(-43,s*65,12)] if front else
                    [(56,s*36,53),(13,s*67,40),(84,s*69,12)])
        arm=m.bone(name,a,b)
        shin=m.bone(name+'Shin',b,c,arm)
        foot=m.bone(name+'Foot',c,c+FRONT*27,shin)
        if front:
            m.sweep(arm,[a,a.lerp(b,.35)+V((3,7*s,4)),b+UP*5,b],
                    [13,(18,17),16,13],satin(BACK),n=20,steps=5)
            # A fold of loose skin follows the reaching elbow.
            m.sweep(shin,[b,b.lerp(c,.31)+UP*2,b.lerp(c,.67),c],
                    [14,(17,14),(13,9),9],satin(0x345344),n=20,steps=4)
        else:
            m.sweep(arm,[a+V((32,0,-4)),a+UP*13,a.lerp(b,.33)+UP*12,b+UP*7,b],
                    [(14,16),(34,28),(32,31),(28,25),15],satin(BACK),n=34,steps=6)
            m.oval(arm,a+V((2,17*s,-1)),(32.,28.,31.),satin(BACK),.18,24)
            # A pair of dark saddle marks folds around the haunch. Their
            # warm broken sides echo the smaller spots over the spine.
            for i in range(3):
                p=a.lerp(b,.28+i*.16)+N*(28+i*1.24)+UP*(23-i*3.)
                q=p+V((7-i*.92,s*4,-13))
                e=p+V((12+i*1.84,1*s,-26))
                m.sweep(arm,[p,q,e],[3.7,6.1,1.4],DEEP,n=12,steps=4)
                m.sweep(arm,[p+N*2,q+N*4,e+N*2],[1.5,2.5,.38],satin(MOSS),n=9,steps=4)
                for j in range(2):
                    at=q+V((2*j,s*5.7,2-5*j))
                    m.oval(arm,at,(1.9,1.4,2.4),satin(0xd9ae43),-.27,n=10)
            m.sweep(shin,[b,b.lerp(c,.31),b.lerp(c,.73),c],
                    [20,(20,18),(16,12),10],satin(DEEP),n=20,steps=5)
        for j in range(3):
            o=a.lerp(b,.28+j*.18)+N*((14 if front else 30)+j)
            stroke(m,arm,o+UP*5,o+V((5,4*s,-2)),o+V((17,2*s,-12)),4+j,DEEP,
                   MOSS if j==0 else 0x66873a,N,bend=.39)
            o=b.lerp(c,.22+j*.21)+N*((15 if front else 19)-j*1.5)
            m.oval(shin,o,(4,.94,3.),OCHRE if j==0 else MOSS,.23,n=10)
        m.sweep(shin,[b+N*15+UP*6,b.lerp(c,.4)+N*16+UP*5,c+N*8+UP*4],
                [1.2,3.,.4],satin(0x7d9742),n=10,steps=5)
        m.oval(foot,c+FRONT*10,(16,11,8),BACK,.05,n=18)
        for i in range(-1,2):
            tip=c+V((-41+abs(i)*9,i*s*19,-6))
            knuckle=c.lerp(tip,.61)+UP*2
            m.sweep(foot,[c,knuckle,tip],[6,4,2.4],satin(0xb69043),n=12)
            m.oval(foot,tip,(6.7,5.,3.8),satin(OCHRE,.55),n=14)
            m.oval(foot,tip+UP*1.8,(4.,3.1,1.92),satin(BONE,.59),n=12)


def toad(m):
    m.bone('Body',(46,0,54),(-35,0,64),'Root')
    m.sweep('Body',[(97,0,40),(71,0,52),(30,0,64),(-16,0,65),(-40,0,61)],
            [(14,17),(48,37),(61,48),(56,46),(32,30)],satin(BACK,.7),32,steps=6)
    m.oval('Body',(24,0,43),(63,55,30),satin(0xcf903a),.02,24)
    m.bone('Head',(-22,0,74),(-86,0,80))
    m.sweep('Head',[(3,0,82),(-31,0,90),(-64,0,84),(-95,0,78),(-108,0,77)],
            [(45,25),(61,36),(60,28),(42,15),(18,6)],satin(0x628c47,.68),32,steps=6)
    m.oval('Head',(-55,0,66),(54,60,10),GUM,.03,24)
    m.bone('Chin',(-16,0,65),(-90,0,58),'Head')
    m.pivot('Sac',(-39,0,54),'Chin')
    pouches(m)
    for s,side in SIDES:
        legs(m,s,side)
        mask(m,s)
        for i in range(6):
            x=-11+15*i
            z=108-1.01*i*i
            y=24+4*sin(i*.7)
            a=V((x,y*s,z))
            N=V((.08,.61*s,.78))
            scale(m,'Body',a,a+V((23,3*s,-1+6*sin(i*.6))),N,11,0x295b42,
                  0xb3bf4c,ridge=8,rows=9)
            m.oval('Body',a+V((1,21*s,-12)),(7.,7.,6.),satin(0x253c33),.3,n=13)
            m.oval('Body',a+V((1,23*s,-9)),(4.,5.,4.),satin(MOSS),.3,n=11)
        for j in range(2):
            m.sweep('Body',[(0.,s*(43-j*11),100+7*j),(14.,s*(41-j*11),96+8*j),
                            (36.,s*(44-j*10),91+8*j),(62,s*(33-j*8),80+11*j),(83.,s*23.,65.)],
                    [3.,6.,6.,4.1,.55],satin(0x688437 if j else DEEP),n=12,steps=5)
        # Small pond-lily crest ties this silhouette to the Flower Serpent.
        for j in range(4):
            a=V((4+j*9,(15+4*j)*s,104-.85*j*j))
            b=a+V((7,5*s,14+6*sin(j*.71)))
            e=a+V((29+8*sin(j*1.6),14*s,14-2.9*j))
            stroke(m,'Body',a,b,e,9.6,0x464e25,0xcab544,ACROSS*s,leaf=True,n=11)
    base,mid,tip=(-56,0,67),(-77,0,68),(-94,0,69)
    m.bone('Tongue',base,mid,'Head')
    m.pivot('Lick',mid,'Tongue')
    m.pivot('Tip',tip,'Lick')
    m.sweep(['Tongue','Lick','Tip'],[base,mid,tip],[11,6,8],TONGUE,18,8)
    m.oval('Tip',tip,(15,11,10),0xe95654,.08,18)
    m.pivot('Impact',(-108,0,68),'Tip')
