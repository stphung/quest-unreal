"""Crown lights, echoes and mirrored engines. The core looks on, while
the broken rings and mirrors turn around an axis of their own."""
from .skin import *
from .elders import crystal
from .spirits import arc, NIGHT, PEARL, OPAL, BRONZE, AMBER, AZURE, LILAC, JADE, VIOLET

# Each apparition has a distinct outer construction, mask and satellites.
OMENS={
    'wisp': (0x164437,0x409951,JADE,0xabd752,'seed',.71),
    'sprite': (0x1d3049,0x186e85,AZURE,PEARL,'seed',.82),
    'shard': (0x26193a,0x725395,LILAC,PEARL,'splinter',.71),
    'prism': (0x1d2549,0x427599,ICE,0x3a9bae,'splinter',.92),
    'watcher': (0x172934,0x2d467b,ICE,BRONZE,'eye',.95),
    'echo': (0x242655,0x795ba0,LILAC,0x91aae7,'twin',.86),
    'sylph': (0x264760,0x398298,JADE,PEARL,'feathers',.83),
    'breeze': (0x464e79,0x57a3a8,AZURE,GOLD,'gale',.74),
    'infinity': (0x17162d,0x482765,LILAC,GOLD,'star',1.21),
    'faceted': (0x2c2160,0x5c45b2,ICE,STEEL,'spectral',1.07),
    'sight': (0x2f2f5c,0x3d6795,LILAC,PEARL,'twin',1.09),
    'repeat': (0x253462,0x436d89,ICE,STEEL,'rings',1.03),
    'engine': (0x26204e,0x583d82,LILAC,STEEL,'cogs',1.19),
    'chorus': (0x342455,0x724268,AMBER,0xe5c5b5,'masks',.96),
    'witness': (0x201444,0x50337a,AMBER,GOLD,'witness',1.17),
    'censor': (0x30223c,0x75505a,SUN,BRONZE,'scroll',.91),
    'paradox': (0x2e1d3a,0x704453,ICE,GOLD,'cogs',1.07),
    'null': (0x181633,0x3b255a,JADE,OPAL,'rings',.88),
    'unheard': (0x242246,0x715594,ICE,0xd5b3cb,'masks',1.12),
    'undefined': (0x25154e,0x47136d,LILAC,0xdb4688,'gale',1.09),
    'flicker': (0x18152a,0x373b6c,JADE,0x4365b2,'feathers',.88),
    'voice': (0x241633,0x46276d,LILAC,PEARL,'witness',1.01),
    'noise': (0x461836,0x882656,FIRE,OPAL,'spectral',1.04),
    'silence': (0x1c1e40,0x27436a,ICE,BRONZE,'star',1.02),
    'scar': (0x401427,0x9c2533,FIRE,0xe9a137,'star',1.22),
}

def omen(m,kind):
    dark,hull,glow,trim,style,s=OMENS[kind]
    center=V((0,0,97))
    p=lambda x,y,z:center+V((x,y,z))*s
    def oval(b,at,size,color,tilt=0,n=18):
        m.oval(b,at,V(size)*s,color,tilt,n)
    root=m.pivot('Body',center,'Root')
    watch=m.pivot('Lens',center,root)
    eye=m.pivot('Head',p(-14,0,0),watch)
    m.pivot('Channel',p(-15,0,8),eye)
    gem=m.pivot('Gem',p(-48,-10,0),eye)
    m.pivot('Impact',p(-54,-10,0),gem)
    seed=style in ('seed','gale','feathers')
    plate=style in ('witness','masks','scroll')
    star=style in ('star','spectral','cogs')
    # Eyelids peel back on the intake and snap closed on recoil.
    oval(watch,center,(37,46,49),dark,.23,26)
    oval(eye,p(-17,0,0),(39,41,40),hull,.12,26)
    if style=='splinter':
        crystal(m,eye,p(-29,-17,-50),p(-31,-19,61),33*s,trim,glow)
    else:
        oval(eye,p(-32,-13,0),(27,35,34),NIGHT,n=26)
    oval(gem,p(-43,-20,0),(22,29,24),glow,n=24)
    oval(gem,p(-58,-34,1),(9,7,19),dark,.13,20)
    oval(gem,p(-61,-40,9),(3.8,3.6,4.1),PEARL)
    for side,tag in SIDES:
        b=m.pivot('Lid'+tag,p(0,0,9*side),eye)
        # A raised enamel lip points toward the spell focus.
        path=[p(-41,-38,side*20),p(-28,-46,side*29),p(0,-38,side*33),p(28,-22,side*22)]
        m.sweep(b,path,[3*s,10*s,14*s,1],trim,14)
        if style=='twin':
            q=p(-2,side*47,32*side)
            twin=m.pivot('Twin'+tag,q,root)
            oval(twin,q,(27,23,26),hull)
            oval(twin,q+FRONT*13,(19,21,22),dark)
            oval(twin,q+FRONT*21,(15,16,16),glow)
            oval(twin,q+FRONT*31-ACROSS*9,(4,4,11),NIGHT)
        if seed:
            a=p(7,27*side,14)
            fan=m.pivot('Leaf'+tag,a,root)
            for j in range(5):
                tip=p(89+j*7,(67-5*j)*side,98-33*j)
                bend=p(55+5*j,51*side,97-33*j)
                if style=='feathers':
                    m.sweep(fan,[a,bend,tip],[11*s,9*s,.3],trim if j%2 else glow,13)
                else:
                    m.blade(fan,a,bend,tip,16*s,hull if j%2 else trim,glow,side*ACROSS)
            for j in range(2):
                a=p(1,13*side,-32)
                end=p(52+31*j,side*(29+j*18),-105)
                tail=m.pivot('Wick'+str(j)+tag,a,root)
                m.sweep(tail,[a,p(47,side*27,-56-j*19),end],[9*s,6*s,.3],hull,13)
                oval(tail,end,(4,4,5),glow)
        if style=='scroll':
            q=p(3,44*side,51)
            b=m.pivot('Tablet'+tag,q,root)
            for j in range(6):
                t=q+V((0,0,-17*j))
                m.sweep(b,[t,t-UP*18],[(5,19),(5,19)],0xe3b667,10,1)
                m.sweep(b,[t-UP*6-ACROSS*6+FRONT*13,t-UP*6-ACROSS*6-FRONT*11],[1.5,1.5],dark,6)
            for h in (2,-96):
                u=q+UP*h
                m.sweep(b,[u-FRONT*27,u+FRONT*27],[8,8],trim,14)
    for j in range(2 if not star else 3):
        ring=m.pivot('Dial'+str(j),center,root)
        r=(53+j*21)*s
        # XZ plane gives a strong on-screen circle in profile. The turns
        # of the other two rings move in and out of that plane.
        if not seed:
            for side in (0,pi):
                arc(m,ring,center,FRONT*r,UP*r,side+.16,side+pi-.16,6*s,2*s,trim if j==0 else hull,22)
                arc(m,ring,center,FRONT*(r+3),UP*(r+3),side+.3,side+pi-.16,2*s,.4,glow,22)
            if style in ('rings','eye','cogs','twin') or star:
                for i in range(14 if style=='cogs' else 8):
                    angle=tau*i/(14 if style=='cogs' else 8)
                    d=FRONT*cos(angle)+UP*sin(angle)
                    a=center+d*r
                    if style=='cogs':
                        m.sweep(ring,[a,a+d*14*s],[(8,8),(9,7)],trim if j!=1 else PEARL,8,1)
                    else:
                        oval(ring,a,(6,7,7),glow if i%2==0 else trim,n=12)
        else:
            for i in range(5):
                angle=i*tau/5+j*.4
                a=center+(FRONT*sin(angle)+UP*cos(angle))*r
                oval(ring,a,(4,5,5),glow,n=11)
    # The witnesses carry different faces on their orbit. The First and
    # Final instead carry a ring of black glass around the fissure.
    count=8 if style=='witness' else 4 if seed else 6
    for i in range(count):
        angle=i*tau/count
        d=FRONT*sin(angle)+UP*cos(angle)
        a=center+d*s*(81 if not seed else 63)
        q=m.pivot('Satellite'+str(i),a,root)
        if plate:
            oval(q,a,(19,11,25),trim,n=18)
            oval(q,a-ACROSS*11-UP*6,(6,3,8),dark)
            for j in (-1,1):
                oval(q,a-ACROSS*10+FRONT*7*j+UP*6,(5,4,4),glow,.14*j)
            m.horn(q,a+UP*12,a+UP*25,a+UP*39+FRONT*10,7,hull)
        elif seed:
            oval(q,a,(5,6,8),glow)
            m.horn(q,a,a+UP*8,a+UP*19+FRONT*8,3,hull)
        else:
            length=57 if star and i%3==0 else 36 if i%2 else 24
            crystal(m,q,a-d*13*s,a+d*length*s,s*(17 if style=='splinter' else 11),hull,glow if i%2 else trim)
            if star:
                oval(q,a,(14,16,14),trim)
                oval(q,a-ACROSS*12,(8,11,9),dark)
                oval(q,a-ACROSS*18,(7,7,7),glow)
