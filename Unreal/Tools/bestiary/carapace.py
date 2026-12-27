"""Meadow and forest arthropods. Each plate is bound to its own hinge."""
from .skin import *
from .gouache import stroke, scale, glass_eye, fluted, hue
from .bloom import tint, satin, quilt, quill

CHITIN, VELVET = 0x1c223c, 0x412144


def legs(m,count,coat,edge,flying=False,spider=False):
    for s,side in SIDES:
        for i in range(count):
            f=(i/(count-1)-.5)*2
            hip=(8+f*29,s*20,65 if spider else 56)
            knee=(14+f*(118 if spider else 76)+s*9,s*61,
                  (141-27*abs(f) if spider else 79-6*f)+s*7)
            toe=(7+f*(145 if spider else 101)+s*14,s*78,11)
            if spider:
                # Wrap the first pair around the face, leaving the eye line
                # free in profile and a gap for the downward fang strike.
                knee=((-38 if s<0 else -65,-1,54,114)[i]+s*6,s*65,(111,144,141,114)[i]+s*7)
                toe=((-87,-11,83,149)[i]-s*14,s*78,11)
            elif not flying:
                toe=(7+f*99-s*19,s*78,11)
            if flying:
                knee=(36+f*51+s*9,s*41,28)
                toe=(57+f*67+s*9,s*44,1)
            name='Leg'+str(i)+side
            a=m.bone(name,hip,knee)
            b=m.bone(name+'Shin',knee,toe,a)
            c=m.bone(name+'Foot',toe,V(toe)+V((-17,0,-10)),b)
            m.oval(a,hip,(14,12,13),CHITIN,n=12)
            fluted(m,a,[hip,V(hip).lerp(V(knee),.6),knee],[11,9,7],CHITIN,hue(coat),n=11,steps=3)
            a1=V(knee)
            a2=V(toe)
            out=ACROSS*s
            scale(m,b,a1+out*10+UP*3,a1.lerp(a2,.45)+out*9,out,10.1,coat,edge,ridge=4)
            if spider:
                for j in range(3):
                    p=a1.lerp(a2,.18+j*.155)
                    stroke(m,b,p+out*5,p+out*15+V((9,0,0)),p+out*17+V((12,0,13)),
                           5.4-j*.8,coat,edge,out,bend=.88)
                m.sweep(b,[a1.lerp(a2,u) for u in (.78,.84)],[6,5],coat,n=10,steps=1)
            m.oval(b,knee,(12,11,13),coat,n=14)
            m.sweep(b,[knee,V(knee).lerp(V(toe),.36),toe],[10,8,3.5],CHITIN,steps=2)
            m.sweep(b,[knee,V(knee).lerp(V(toe),.22),V(knee).lerp(V(toe),.41)],[12,11,8.5],coat,steps=2)
            m.sweep(b,[V(knee).lerp(V(toe),u) for u in (.31,.39)],[10,9],edge,steps=1)
            m.horn(b,knee,V(knee)+V((6,s*6,12)),V(knee)+V((13,s*7,20)),6,edge)
            fluted(m,c,[toe,V(toe)+V((-5,s*2,-7)),V(toe)+V((-23,s*2,-10))],
                   [5.8,4.17,.3],HORN,0xf3ad56,n=9,steps=3,rings=2)


def mask(m,h,coat,edge):
    m.oval('Head',h,(34,34,31),CHITIN,.13,22)
    m.sweep('Head',[h+V(a) for a in [(-44,0,-12),(-22,0,-7),(4,0,4),(24,0,4)]],
            [(10,8),(22,17),(32,27),(24,22)],coat,n=18)
    for s,side in SIDES:
        def p(x,y,z):
            return h+V((x,y*s,z))
        a=m.bone('Antenna'+side,p(0,18,21),p(-32,24,51),'Head')
        m.sweep(a,[p(0,18,21),p(-23,24,53),p(-53,29,57),p(-65,30,53)],[4,2,1.6,1],CHITIN,n=8)
        m.oval(a,p(-64,30,53),(4,3,3),edge,n=10)
        glass_eye(m,'Head',p(-20,27,2),s,SUN,1.18)
        for k in range(3):
            stroke(m,'Head',p(-12,21,1-k*5),p(4,38,-3-k*6),p(26,24,8-k*8),
                   8,CHITIN,edge,ACROSS*s,bend=.52)
        for j in range(3):
            stroke(m,a,p(-31-j*7,24,54),p(-34-j*9,27,61),p(-30-j*11,23,65-j),
                   3.3,coat,edge,ACROSS*s,bend=.58,n=6)
        m.horn('Head',p(16,27,22),p(-16,33,13),p(-38,29,4),10,coat)
        stroke(m,'Head',p(-39,26,4),p(-13,41,16),p(21,27,29),7,coat,edge,ACROSS*s,bend=.71,leaf=True)
        jaw=m.bone('Jaw'+side,p(-18,14,-16),p(-56,22,-34),'Head')
        fluted(m,jaw,[p(-17,15,-14),p(-36,22,-28),p(-56,23,-24),p(-70,16,0)],
               [12,10,6,.3],0xb56b3e,IVORY,n=15,rings=3)
        m.horn(jaw,p(-25,24,-18),p(-37,32,-15),p(-56,37,11),7,edge)


def mantis(m):
    m.substrate = 'Chitin'
    leaf,pine,lime=0x55932e,0x10493c,0xd6db58
    m.bone('Body',(10,0,55),(0,0,83),'Root')
    m.bone('Neck',(5,0,68),(-27,0,152))
    m.bone('Head',(-27,0,152),(-74,0,153),'Neck')
    m.bone('Tail',(26,0,63),(136,0,92))
    legs(m,2,pine,leaf)
    m.oval('Body',(10,0,61),(43,27,26),pine,n=20)
    m.sweep('Tail',[(15,0,66),(52,0,65),(96,0,76),(152,0,115)],
            [(22,19),(31,28),(23,22),1],pine,18,5)
    for s,side in SIDES:
        quill(m,'Tail',(21,s*19,72),(89,s*47,59),(166,s*7,122),26,leaf,lime,ACROSS*s)
        for j in range(4):
            x=22+j*21
            stroke(m,'Tail',(x,s*(23-j),61+5*j),(x+27,s*39,68+2*j),
                   (x+51,s*27,79+j*8),14,pine,leaf,ACROSS*s,bend=.44,leaf=True)
        for j in range(4):
            p=V((-2-j*5,15*s,87+j*14))
            scale(m,'Neck',p+UP*4,p+V((16,7*s,23)),ACROSS*s,13,pine,lime,ridge=6)
    m.sweep(['Body','Neck','Neck','Neck'],[(10,0,53),(0,0,85),(-14,0,124),(-30,0,155)],
            [21,16,21,15],leaf,n=16)
    mask(m,V((-44,0,157)),leaf,lime)
    for s,side in SIDES:
        a=V((-15,21*s,129))
        b=V((-37,45*s,85))
        c=V((-98+14*s,57*s,145-18*s))
        d=c+V((-27,2*s,-99))
        front=m.bone('Arm'+side,a,b,'Neck')
        fore=m.bone('Elbow'+side,b,c,front)
        sickle=m.bone('Scythe'+side,c,d,fore)
        m.oval(front,a,(18,14,17),pine)
        m.sweep(front,[a,b],[13,8],pine,steps=1)
        m.oval(fore,b,(12,12,13),leaf)
        m.sweep(fore,[b,b.lerp(c,.6)+V((4,0,3)),c],[9,15,18],leaf,16)
        quill(m,fore,b,b.lerp(c,.58)+V((7,s*19,0)),c,14,pine,lime,ACROSS*s)
        for i in range(4):
            p=b.lerp(c,.28+.17*i)
            m.horn(fore,p,p+V((-13,0,-3)),p+V((-22,0,-11)),6,lime)
        m.oval(sickle,c,(19,14,17),pine)
        m.oval(sickle,c+V((0,11*s,0)),(11,6,10),lime)
        scale(m,sickle,c+ACROSS*s*15,c+V((-18,8*s,-7)),ACROSS*s,8,pine,leaf)
        fluted(m,sickle,[c,c+V((-23,0,-11)),c+V((-38,0,-54)),d],
               [(11,16),(10,15),(7,11),.15],0x9a7848,IVORY,n=18,steps=5,rings=3)
        m.horn(sickle,c,c+V((-30,0,-10)),c+V((-43,0,-69)),10,leaf)
        for j in range(3):
            p=c+V((-29-2*j,0,-23-14*j))
            m.horn(sickle,p,p+V((7,0,-7)),p+V((18,0,-10)),5,IVORY)
        if s<0: m.pivot('Impact',d,sickle)


def wasp(m,moth=False):
    m.substrate = 'Chitin'
    if moth: m.pivot("Silk",(10,0,87),"Root")
    coat,edge=(0x684997,0xffa08d) if moth else (0xdd8527,0xffdb66)
    m.bone('Body',(13,0,64),(-20,0,78),'Root')
    m.bone('Head',(-39,0,75),(-95,0,74))
    m.bone('Tail',(31,0,69),(99,0,73))
    m.bone('Sting',(99,0,73),(144,0,39),'Tail')
    legs(m,3,coat,edge,True)
    mask(m,V((-54,0,78)),coat,edge)
    m.oval('Body',(-6,0,73),(49,40,37),CHITIN,n=22)
    m.oval('Body',(-14,0,83),(33,39,32),coat,n=22)
    m.sweep('Tail',[(21,0,72),(51,0,71),(73,0,77),(100,0,77)],[14,19,31,34],coat,n=18)
    m.sweep('Sting',[(93,0,77),(120,0,71),(141,0,53),(142,0,42)],[34,28,15,7],coat,n=18)
    for b,p in [('Tail',(69,0,76)),('Sting',(109,0,74))]:
        m.oval(b,p,(15,35,35),CHITIN,.18,20)
    fluted(m,'Sting',[(140,0,54),(144,0,25),(126,0,4)],[14,9,.34],INK,0xb23d53,n=16)
    for s,_ in SIDES:
        out=ACROSS*s
        for j in range(5):
            stroke(m,'Body',(-42,21*s,98-j*7),(-27,49*s,109-j*8),
                   (8,36*s,116-j*10),10,CHITIN if j>2 else coat,edge,out,bend=.74)
        for b,p in [('Tail',(66,0,74)),('Sting',(101,0,73))]:
            for j in (-1,0,1):
                q=V(p)+V((0,s*(32-4*abs(j)),14*j))
                scale(m,b,q-FRONT*2,q+V((22,-3*s,-4)),out,10,coat,edge,ridge=6)
    m.pivot('Impact',(-119,0,61),'Head')
    for s,side in SIDES:
        for i in range(2):
            root=V((4,s*14,91))
            tip=V((95+52*i+s*21,s*73,216-60*i+s*9))
            wing=m.bone(('Hindwing' if i else 'Wing')+side,root,tip)
            stained_glass(m,wing,root,tip,s,i,moth)


def widow(m,royal=False):
    m.substrate = 'Chitin'
    shell=0x4c2959 if not royal else 0x373056
    edge=0xb454a7 if not royal else 0xea3b49
    m.bone('Body',(7,0,68),(-26,0,80),'Root')
    m.bone('Head',(-33,0,73),(-80,0,75))
    m.bone('Tail',(7,0,77),(97,0,107))
    legs(m,4,shell,edge,spider=True)
    m.oval('Tail',(64,0,104),(74,60,56),shell,.34,26)
    m.oval('Body',(-21,0,77),(55,38,45),CHITIN,.11,22)
    m.oval('Head',(-58,0,73),(34,35,32),VELVET,n=20)
    # The abdomen is combed into nested arrowheads. The clutch carried by
    # the royal spider remains clear of this drawing on the dorsal side.
    for s,side in SIDES:
        out=ACROSS*s
        for i in range(4):
            a=V((32+i*18,0,149+6*i-i*i))
            stroke(m,'Tail',a,a+V((-22,58*s,-6)),a+V((-17,54*s,-46)),
                   11,edge,0xf6a47b if royal else 0xfa95ce,UP*.61+out,bend=.59)
            if royal:
                fluted(m,'Tail',[a,a+V((3,s*12,28)),a+V((33,s*20,46))],
                       [14,8,.35],0x352038,0xe6b25a,n=12,rings=3)
            if i<3:
                p=V((34+26*i,s*(52+6*(i==1)),101+7*i))
                scale(m,'Tail',p-UP*3,p+V((28,1*s,18)),out,12,shell,edge,ridge=6)
        for j in range(6):
            p=V((-47+j*9,s*(24+7*sin(j*.5)),92+13*sin(j*.45)))
            stroke(m,'Body',p-UP*5,p+V((1,17*s,8)),p+V((17,s*21,18)),
                   8,shell,edge,out,bend=.69)
        # Distinct sockets, rim, luminous core and corneal glint. The inner
        # pair point slightly across the muzzle so the gaze reads in profile.
        for i in range(4):
            p=V(((-88,-79,-66,-76)[i],(16,27,34,23)[i]*s,(80,87,90,97)[i]))
            r=(9.2,8.3,7.5,5.3)[i]
            f=(out+FRONT*(.84-.19*i)+UP*.23).normalized()
            m.oval('Head',p,(r+2.1,r+2,r+2.1),0x160f28,n=16)
            first = len(m.coords)
            m.oval('Head',p+f*3,(r,r,r),satin(0xd62e32,.44),n=16)
            m.oval('Head',p+f*5,(r*.83,r*.76,r*.83),FIRE,n=15)
            m.oval('Head',p+f*(r+2.2)+V((-r*.27,0,r*.45)),(r*.32,r*.29,r*.3),
                   (0xffebb8,.39,.02,1.47),n=11)
            m.coat_since(first, 'Crystal')
        for j in range(3):
            stroke(m,'Head',(-91+j*7,(12+j*8)*s,98),(-76+j*6,(24+9*j)*s,110-j*3),
                   (-59+j*9,(30+6*j)*s,109+j*5),6.8,shell,edge,out,bend=.69,leaf=True)
            stroke(m,'Head',(-75,26*s,72-6*j),(-62,44*s,65-6*j),(-61+j*5,39*s,56-7*j),
                   7.7,shell,edge,out,bend=.61)
        a=V((-77,s*17,67))
        b=m.bone('Jaw'+side,a,a+V((-24,2*s,-45)),'Head')
        m.oval(b,a,(17,16,14),0x572443,.22,16)
        fluted(m,b,[a,a+V((-15,10*s,-8)),a+V((-24,10*s,-21)),a+V((-18,4*s,-51))],
               [13,10,6.7,.21],0xa45141,IVORY,n=16,rings=3)
        for i in (0,1):
            p=a+V((-21,12*s,-13-7*i))
            m.horn(b,p,p+V((6,3*s,-4)),p+V((12,4*s,-10)),4,IVORY)
        if s<0: m.pivot('Impact',a+V((-21,0,-28)),b)


def stained_glass(m,bone,root,tip,s,hind,moth):
    """Scalloped double-curved wing with a fine network of raised veins."""
    normal=ACROSS*s
    axis=(tip-root).normalized()
    across=axis.cross(ACROSS).normalized()
    width=((51 if moth else 26)-hind*5)
    dark=0x241833 if moth else 0x274057
    bright=0xc06597 if moth else 0xa9e6de
    mid=(0x713876 if hind else 0x504188) if moth else (0x51a1b8 if s>0 else 0x83c1c6)
    trim=0xffb67c if moth else 0xe5ffdf
    def point(t,v,lift=0):
        w=width*(.026+sin(t*pi)**(.68 if moth else .91))*(.7+.75*t)
        arc=(1-v*v)*w*.16+.8*cos(v*9)*sin(t*pi)
        p=root.lerp(tip,t)+UP*(19*sin(t*pi))
        indent=1-.17*sin(17*t+2)**2*(.08+.92*t)*abs(v)**4
        return p+normal*(arc+lift)+across*(v*w*indent)
    def pane(t,w):
        v=w*2-1.
        rim=abs(v)**7
        d=((t-.638)*4.33)**2+((v+.067)*1.62)**2
        col=tint(mid,bright,.23+.48*t+.19*cos(14*t+v+v)*v)
        col=tint(col,trim,.39*max(0,1-10*abs(t-.86)))
        col=tint(col,dark,max(rim,1.66-2.1*t))
        if moth:
            col=tint(col,trim,.84*max(0,1-8*abs(t-.833+v*v*.11)))
            if 1.16>d:
                col=dark if d>.88 or d<.36 else 0xfbb672 if d>.69 else 0xe44963
            if d<.22:
                col=tint(0x2c537a,0x95fcf2,1-d*6.)
        else:
            col=tint(col,trim,max(0,1-abs(v+.37)*1.73)*.49)
        fade=(.74+.42*t+.15*cos(v*8+t*6)+.065*cos(v*22+3*t))
        return point(t,v),satin(col,.54),bone,fade
    first = len(m.coords)
    quilt(m,33 if moth else 21,21 if moth else 15,pane,reverse=s<0)
    m.coat_since(first, 'Velvet' if moth else 'Crystal')
    # Use the same surface for every rib, preventing straight veins
    # cutting across a concave wing as it catches the key light.
    def vein(t0,v0,t1,v1,arc,r,base,n):
        path=[]
        radii=[]
        for j in range(n+1):
            u=j/n
            p=point(t0+(t1-t0)*u,v0+(v1-v0)*u+sin(pi*u)*arc,.2)
            path.append(p)
            radii.append(r*(1.-.713*u))
        m.sweep(bone,path,radii,base,n=7,steps=1)
    for side in (-1,1):
        vein(.004,side,.995,side,0,3.18,dark,31)
        vein(.04,side*.15,.98,side*.1,side*(.68 if moth else .17),1.87,dark,23)
        for i in range(5):
            p=.21+i*.132
            start=(.2+.59*sin(p*pi)) if moth else (.1+.17*sin(p*pi))
            vein(p,side*start,p+.151,side,side*.08,1.23,dark,9)
            if moth:
                q=point(p+.102,side*.87,.31)
                m.oval(bone,q,(2.6,1.8,2.8),satin(trim),n=9)
