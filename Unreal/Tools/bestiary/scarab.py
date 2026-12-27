"""Sun Beetle and Field Guardian. Shared claw anchors and wing-case hinges."""
from .skin import *
from .bloom import tint, satin, quilt, quill
from .gouache import fluted, glass_eye, scale, stroke

DARK = 0x141c33
OIL = satin(0x263552,.68)
RUSSET = satin(0x633b28,.79)
TALON = satin(0xd0b178,.54)


def joints(m, shell, rim, royal):
    for s, side in SIDES:
        for i in range(3):
            f=i-1
            hip=V((8+f*29,s*20,56))
            knee=V((14+f*76+s*9,s*61,79-6*f+s*7))
            toe=V((7+f*99-s*19,s*78,11))
            name='Leg'+str(i)+side
            a=m.bone(name,hip,knee)
            b=m.bone(name+'Shin',knee,toe,a)
            c=m.bone(name+'Foot',toe,toe+V((-17,0,-10)),b)
            # Sweep the near guard back under the eye. The crease toward
            # the claw and the fixed pivot stay on the original skeleton.
            if i==0 and s<0:
                knee += V((9,0,-6))
            # The wide shoulder is recessed into the thorax. The tibia
            # opens out toward the foot and carries a serrated keel.
            m.oval(a,hip,(13,13,12),OIL,n=16)
            m.sweep(a,[hip,hip.lerp(knee,.41)-UP*4,hip.lerp(knee,.8),knee],
                    [9,10,6,5],OIL,n=14,steps=4)
            m.oval(b,knee,(9.4,8.4,9.1),DARK,n=18)
            curve=[knee.lerp(toe,q)+V((sin(pi*q)*(4+3*f),s*sin(pi*q)*3,0)) for q in [0,.18,.42,.66,.89,1]]
            m.sweep(b,curve,[7.,8.5,6.5,5.2,3.6,3.7],OIL,n=14)
            m.sweep(b,[knee+UP*3,curve[1],curve[2],curve[3]],[10.,11.4,9.,5.4],shell,17,4)
            m.sweep(b,[curve[1],curve[1].lerp(curve[2],.16)],[11.66,11.25],rim,n=17,steps=1)
            m.horn(b,knee+V((0,4*s,1)),knee+V((5,s*7,8)),knee+V((14,9*s,15 if royal else 11)),6.,rim,13)
            for j in range(3):
                q=curve[1+j]+V((6-j,0,0))
                m.horn(b,q,q+V((6,2*s,-3)),q+V((12-2*j,2*s,-9)),3.9-j*.55,OIL,10)
            m.sweep(b,[knee+V((0,8*s,0)),curve[1]+V((0,11*s,0)),curve[2]+V((0,9*s,0)),curve[3]+V((0,5*s,0))],
                    [1,1.8,1.4,.18],rim,8,4)
            m.oval(c,toe,(6.2,6.2,6.5),OIL,n=14)
            foot=toe+V((-8,0,-7))
            m.sweep(c,[toe,toe+V((-2,0,-6)),foot,foot+V((-7,0,-1))],
                    [(5,5),(6,4),(6,4),(3,2)],DARK,n=14)
            for sign in (-1,1):
                m.horn(c,foot+V((2,2*sign,1)),foot+V((-7,4*sign,2)),
                       foot+V((-16,3*sign,-3.9)),3.3,TALON,12)


def beetle(m,royal=False):
    m.substrate = 'Chitin'
    shadow,low,high,accent,trim=(
        (0x132622,0x135047,0x3a9072,0xb47229,0xf7c765) if royal else
        (0x151d43,0x213966,0x42679c,0x357b93,0x86dac9))
    shell=satin(low,.61)
    metal=(trim,.56,.39,.015) if royal else satin(trim,.64)
    bronze=(accent,.6,.33,.008) if royal else satin(accent,.63)
    if royal:
        m.materials.update({metal:'Gold', bronze:'Bronze'})
    thorax=m.bone('Body',(10,0,51),(-14,0,83),'Root')
    head=m.bone('Head',(-39,0,74),(-104,0,84))
    joints(m,shell,bronze,royal)
    # Subdivide the dark support mass, then sculpt a pair of independently
    # hinged shells over it. The lip exposes the folded wing in the jump.
    m.sweep(thorax,[(-50,0,67),(-24,0,60),(16,0,60),(69,0,62),(98,0,62),(119,0,67)],
            [(29,13),(49,28),(53,28),(45,26),(29,18),(4,6)],OIL,n=32,steps=4)
    for i in range(6):
        x=18+16*i
        m.oval(thorax,(x,0,61+.66*i),(15,54-1.12*i*i,29-1.22*i),satin(shadow),-.12,22)
    m.sweep(thorax,[(-58,0,83),(-36,0,88),(-12,0,95),(7,0,95),(20,0,90)],
            [(26,21),(49,34),(55,37),(48,32),(23,24)],satin(low,.69),n=36,steps=4)
    for s,side in SIDES:
        wing=m.bone('Shell'+side,(7,7*s,113),(105,29*s,84))
        def back(u,v,h=0):
            # A bell-shaped, cambered wing case with a small flare over
            # its tip. The seam line meets its twin along the high spine.
            a=.027+v*1.737
            w=(sin(pi*(u*.79+.179))**.53)*(.96+.13*u)
            arch=cos(a)
            rib=.97*cos(v*6*pi+.44*u)*sin(pi*u)**.54
            r=w*(61.+h+rib)
            x=-7+132*u+12*sin(a)*u**3-4*sin(2*a)*(1-u)
            return V((x,s*(r*sin(a)+.61),81.-14*u+arch*r*1.06+7*sin(pi*u)))
        def plate(u,v):
            ease=.5+.5*sin(v*pi*6+.44*u)
            dye=tint(low,high,.31+.28*ease+.36*(1-v))
            dye=tint(dye,shadow,.62*v**3)
            dye=tint(dye,accent,.42*max(0,1-23*abs(u-.141-.036*sin(v*pi))))
            bright=.69+.42*(1-v)+.13*sin(7*u+v*4)+.087*sin(12*v+2*u)
            return back(u,v),satin(dye,.59+.13*v),wing,bright
        quilt(m,38,33,plate,s>0)
        # Chased arc at the root, indigo chased channel and narrow lower hem.
        for d,width,mat in [(.11,5.9,satin(shadow)),(.13,3.85,bronze),(.155,1.16,metal),(.19,.72,metal)]:
            m.sweep(wing,[back(d+.063*sin(pi*j/14),j/14,1.2) for j in range(15)],
                    [width*(.43+.67*sin(pi*j/14)**.41) for j in range(15)],mat,n=11,steps=2,axis=FRONT)
        for d,width,mat in [(.013,2.7,bronze),(.3,.81,satin(high)),(.65,.79,satin(high)),(.96,2.9,bronze),(.98,1.22,metal)]:
            m.sweep(wing,[back(j/13,d,.66) for j in range(14)],[width]*14,mat,n=9,steps=2)
        # Tapered forked scrolls follow the projected form, rather than
        # floating in space as the elytron twists.
        for j in range(3):
            def flute(u,v):
                lift=sin(pi*u)**.66
                rise=(.22+.54*u, .5+.038*(1-u)+.076*sin(pi*u)+(j-1)*(.082+.237*u))
                d=.056*lift*(.12+.88*(1-u))+.0008
                point=back(rise[0],rise[1]+(v*2-1)*d,1+.71*lift*(1-abs(v*2-1)))
                return point,metal if j==1 else bronze,wing,.67+.51*sin(pi*v)+.17*u
            quilt(m,16,4,flute,s>0)
        for j in range(6):
            at=back(.225+.121*j,.861,1.)
            m.oval(wing,at,(2.7,2.2,2.2),bronze,-.12,12)
        for j in range(10):
            q=.24+.061*j
            top=back(q,.649+.057*sin(.61*j),1.6)
            scale(m,wing,top,back(q+.073,.802,1.),V((.26,s,.25)),3.5,
                  low,high,ridge=1.01,rows=4,arc=.15)
        for j in range(3 if royal else 2):
            anchor=back(.29+.196*j,.16,.1)
            rise=42.-9*j if royal else 14.-4*j
            m.horn(wing,anchor,anchor+V((10,s*4,rise*.59)),anchor+V((29+j*6,s*5,rise)),9.8-j*1.4,shell,15)
            m.horn(wing,anchor+V((4,s*7,2)),anchor+V((13,s*10,rise*.57)),
                   anchor+V((29+j*6,s*5,rise)),2.4,bronze,10)
        # Side shield scallops run under the cap of the thorax.
        for k in range(3):
            m.sweep(thorax,[(-46+k*5,28*s,96+k*4),(-23+k*7,46*s,84+k*10),
                            (-6+k*7,s*53,80+k*9),(13+k*6,48*s,69+k*11)],
                    [4,(9,13),(7,10),.41],satin(tint(low,high,.27*k)),n=16,steps=4)
        m.sweep(thorax,[(-39,30*s,105),(-23,45*s,115),(-8,s*45,120),(9,29*s,132)],
                [1.9,4.,3.,.4],bronze,n=13)
    # The plate conceals a small recessed ocellus above each tusk.
    m.sweep(head,[(-28,0,85),(-51,0,81),(-75,0,77),(-94,0,71),(-103,0,69)],
            [(15,19),(38,33),(35,24),(24,11),(11,5)],satin(shadow,.68),n=36,steps=5)
    for s,side in SIDES:
        def p(x,y,z):return V((x,y*s,z))
        feel=m.bone('Antenna'+side,p(-63,18,94),p(-95,24,124),head)
        m.sweep(feel,[p(-59,20,92),p(-67,31,114),p(-93,36,129),p(-118,41,129)],
                [3.8,2.8,1.66,1.05],OIL,n=13,steps=5)
        for j in range(3):
            m.horn(feel,p(-112+j*4,40-j,129),p(-116+j*3,41,135+j),
                   p(-124+j*2,43,138+2*j),2.3,bronze,10)
        glass_eye(m,head,p(-81,33,75),s,0xf0951b,1.04,slit=False)
        m.sweep(head,[p(-101,18,75),p(-88,32,84),p(-69,37,93),p(-44,30,108),p(-34,26,121)],
                [(4,5),(7.,7),(9,10),(8,10),1.24],satin(high,.62),n=18,steps=5)
        m.sweep(head,[p(-99,25,75),p(-88,38,82),p(-71,44,90),p(-48,40,103),p(-35,26,120)],
                [.45,1.6,2.8,2.4,.4],metal,n=12,steps=5)
        m.sweep(head,[p(-95,26,67),p(-79,34,65),p(-57,39,74),p(-42,38,88)],
                [2.3,(3.,4.4),(6.,7.),1.2],bronze,n=14)
        jaw=m.bone('Jaw'+side,p(-81,14,57),p(-119,22,39),head)
        fluted(m,jaw,[p(-71,18,62),p(-87,25,50),p(-106,26,44),p(-124,22,49),p(-135,12,64)],
                [10.,10.2,8.,5.4,.22],0x916844,0xffebba,n=20,steps=5,rings=4)
        m.sweep(jaw,[p(-71,19,61),p(-87,25,50),p(-96,27,46)],
                [11,12,9.4],OIL,n=17)
        m.horn(jaw,p(-86,27,49),p(-92,39,50),p(-103,38,63),6,metal,12)
    # A thickened chisel point is key to the ram reading at road scale.
    m.sweep(head,[(-53,0,99),(-84,0,95),(-110,0,100),(-128,0,121),(-137,0,154)],
            [(25,21),(19,15),(15,12),(10,8),.42],satin(low,.55),n=25,steps=5)
    for s,side in SIDES:
        m.sweep(head,[(-59,s*17,112),(-91,16*s,100),(-113,12*s,103),(-132,7*s,127),(-137,0,154)],
                [1.,2.25,2.9,2.3,.17],metal,n=12,steps=5)
    m.horn(head,(-115,0,103),(-117,0,121),(-115,0,133),6.6,bronze,n=14)
    m.pivot('Impact',(-132,0,134),head)
    if royal: crown(m,head,thorax,shell,bronze,metal)



def crown(m,head,thorax,shell,bronze,metal):
    """An antlered branch with ivory forks and a stamped band at each base."""
    for s,side in SIDES:
        root=V((-31,s*23,109))
        a=V((-46+s*12,s*52,156))
        b=V((-11+s*31,s*63,196-s*9))
        c=V((59+s*45,s*74,228-s*16))
        fork=c-V((17,5*s,10))
        stem=[root,root.lerp(a,.54)+FRONT*4,a,b,b.lerp(fork,.69)+V((3,0,4)),fork,c]
        fluted(m,head,stem,[19,17,15,11,9,7.8,4.8],0x542e25,0xad6c3a,n=28,steps=5,rings=9)
        for k in range(5):
            q=.21+k*.143
            start=a.lerp(b,q)+ACROSS*s*(13.-3*q)
            stroke(m,head,start+UP*3,start+V((-4,3*s,7)),start+V((-13,3*s,12)),
                   2.85,0x7e472a,0xcf8b49,ACROSS*s,n=6)
        for j in range(3):
            points=[v+ACROSS*r*s+UP*(4-j*4) for v,r in zip(stem,[13,16,14,10,7.8,6.4,0])]
            m.sweep(head,points,[2.7,2.,1.7,1.45,1.,.89,.29],0xb47b45 if j==0 else 0x874124,10,4)
        for j,point in enumerate((a,b,c)):
            k=point+V((-19+j*4,2*s,51+j*2))
            if j==2:
                base=point-V((7,0,7))
                m.sweep(head,[base,point,point+V((-1,s*2,9))],[7.3,8.5,6.1],RUSSET,18,4)
                point+=UP*6
            fluted(m,head,[point,point.lerp(k,.31)-V((4,3*s,1)),
                            point.lerp(k,.64)-V((7,2*s,4)),k],
                   [13.-2*j,10.7-1.6*j,5.8-.9*j,.28],0x8f522b,0xffedbb,n=22,steps=6,rings=6)
        m.horn(head,a,a+V((-25,4*s,8)),a+V((-44,s*4,37)),9,RUSSET,15)
        m.sweep(head,[root.lerp(a,i) for i in (.19,.27,.42,.49)],
                [21,23,22,20],bronze,25)
        for d in (.21,.45):
            m.sweep(head,[root.lerp(a,i) for i in (d,d+.062)],[23,23],metal,24,steps=2)
        for j in range(3):
            start=b.lerp(c,.17+.26*j)
            quill(m,head,start,start+V((6,12*s,4)),start+V((29,14*s,-8+j*7)),6.7,
                  0x277453,0xc09e46,ACROSS*s)
        m.oval(thorax,(-23,54*s,83),(15,6,21),bronze,-.3,23)
        m.oval(thorax,(-23,58*s,83),(12,5,18),DARK,-.3,22)
        m.oval(thorax,(-23,61*s,83),(8,5,13),(0xff9632,.35,.04,.44),-.3,20)
        m.oval(thorax,(-23,65*s,86),(3,1.9,7),(0xffcc47,.33,.06,.59),-.3,16)
        for j in range(7):
            t=(j-3)*pi/9
            root=V((-23+12*cos(t),s*57,83+16.5*sin(t)))
            d=V((cos(t),0,sin(t)))
            scale(m,thorax,root,root+d*(14-(j-3)**2*.71),
                  ACROSS*s,4.,0x785021,0xf4bc5c,ridge=1.4,rows=5)
        for j in range(4):
            p=a.lerp(b,.16+j*.18)
            m.horn(head,p,p+V((-1,9*s,9)),p+V((6,16*s,17)),4.2,bronze,12)
