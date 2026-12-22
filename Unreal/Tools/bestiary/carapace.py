"""Meadow and forest arthropods. Each plate is bound to its own hinge."""
from .skin import *

CHITIN, VELVET = 0x253046, 0x402042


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
            m.sweep(a,[hip,knee],[11,7],CHITIN,steps=1)
            m.oval(b,knee,(12,11,13),coat,n=14)
            m.sweep(b,[knee,V(knee).lerp(V(toe),.36),toe],[10,8,3.5],CHITIN,steps=2)
            m.sweep(b,[knee,V(knee).lerp(V(toe),.22),V(knee).lerp(V(toe),.41)],[12,11,8.5],coat,steps=2)
            m.sweep(b,[V(knee).lerp(V(toe),u) for u in (.31,.39)],[10,9],edge,steps=1)
            m.horn(b,knee,V(knee)+V((6,s*6,12)),V(knee)+V((13,s*7,20)),6,edge)
            m.horn(c,toe,V(toe)+V((-5,s*2,-9)),V(toe)+V((-23,s*2,-11)),5,HORN)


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
        m.eye('Head',p(-18,26,4),s,SUN,1.05)
        m.horn('Head',p(16,27,22),p(-16,33,13),p(-38,29,4),10,coat)
        m.horn('Head',p(16,34,24),p(-12,39,16),p(-33,32,9),4,edge)
        jaw=m.bone('Jaw'+side,p(-18,14,-16),p(-56,22,-34),'Head')
        m.sweep(jaw,[p(-17,15,-14),p(-36,22,-28),p(-56,23,-24),p(-70,16,0)],
                [12,10,6,.3],IVORY,n=13)
        m.horn(jaw,p(-25,24,-18),p(-37,32,-15),p(-56,37,11),7,edge)


def mantis(m):
    leaf,pine,lime=0x7abb32,0x175541,0xd9ed67
    m.bone('Body',(10,0,55),(0,0,83),'Root')
    m.bone('Neck',(5,0,68),(-27,0,152))
    m.bone('Head',(-27,0,152),(-74,0,153),'Neck')
    m.bone('Tail',(26,0,63),(136,0,92))
    legs(m,2,pine,leaf)
    m.oval('Body',(10,0,61),(43,27,26),pine,n=20)
    m.sweep('Tail',[(15,0,66),(52,0,65),(96,0,76),(152,0,115)],
            [(22,19),(31,28),(23,22),1],pine,18,5)
    for s,side in SIDES:
        m.blade('Tail',(21,s*19,72),(89,s*41,62),(155,s*5,121),21,leaf,pine,ACROSS*s)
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
        m.sweep(fore,[b,b.lerp(c,.6)+V((5,s*12,0)),c],[3,6,5],pine)
        for i in range(4):
            p=b.lerp(c,.28+.17*i)
            m.horn(fore,p,p+V((-13,0,-3)),p+V((-22,0,-11)),6,lime)
        m.oval(sickle,c,(19,14,17),pine)
        m.oval(sickle,c+V((0,11*s,0)),(11,6,10),lime)
        m.sweep(sickle,[c,c+V((-23,0,-11)),c+V((-38,0,-54)),d],
                [(11,16),(10,15),(7,11),.15],IVORY,n=16,steps=5)
        m.horn(sickle,c,c+V((-30,0,-10)),c+V((-43,0,-69)),10,leaf)
        for j in range(3):
            p=c+V((-29-2*j,0,-23-14*j))
            m.horn(sickle,p,p+V((7,0,-7)),p+V((18,0,-10)),5,IVORY)
        if s<0: m.pivot('Impact',d,sickle)


def beetle(m,royal=False):
    shell,edge=(0x157769,GOLD) if royal else (0x34539e,0x81d6c8)
    m.bone('Body',(10,0,51),(-14,0,83),'Root')
    m.bone('Head',(-39,0,74),(-104,0,84))
    legs(m,3,shell,edge)
    m.oval('Body',(36,0,70),(84,48,37),CHITIN,n=24)
    m.oval('Body',(-22,0,80),(42,55,51),shell,.09,24)
    for s,side in SIDES:
        b=m.bone('Shell'+side,(7,7*s,113),(105,29*s,84))
        m.oval(b,(52,23*s,87),(71,35,47),shell,-.21,28)
        m.oval(b,(13,26*s,90),(11,35,48),edge,.04,20)
        for i in range(-1,2):
            m.blade(b,(37,56*s,93),(53,64*s,90+12*i),(83,49*s,88+28*i),7,edge,shell,ACROSS*s)
        if royal:
            for j in range(2):
                a=V((36+j*44,23*s,122-10*j))
                m.horn(b,a,a+V((13,s*9,24)),a+V((56,s*10,43-11*j)),15,shell)
    mask(m,V((-63,0,73)),shell,edge)
    m.sweep('Head',[(-57,0,77),(-89,0,95),(-119,0,117),(-137,0,154)],
            [18,15,10,.2],shell,n=16)
    m.horn('Head',(-103,0,100),(-128,0,123),(-137,0,154),7,IVORY)
    m.pivot('Impact',(-132,0,134),'Head')
    if royal:
        for s,side in SIDES:
            root=V((-31,s*23,109))
            a=V((-46+s*12,s*52,156))
            b=V((-11+s*31,s*63,196-s*9))
            c=V((59+s*45,s*74,228-s*16))
            m.sweep('Head',[root,a,b,c],[22,16,11,2],0x8f4c29,n=18,steps=5)
            for p in (a,b,c):
                m.horn('Head',p,p+V((-13,s*3,24)),p+V((-19,s*2,52)),10,IVORY)
            m.horn('Head',a,a+V((-31,s*4,11)),a+V((-45,s*4,47)),11,HORN)
            m.sweep('Head',[root.lerp(a,.27),root.lerp(a,.45)],[24,22],GOLD)
            m.oval('Body',(-23,s*54,78),(13,7,20),GOLD)
            m.oval('Body',(-23,s*60,78),(7,5,13),SUN)


def wasp(m,moth=False):
    if moth: m.pivot("Silk",(10,0,87),"Root")
    coat,edge=(0x6853a8,0xffabbd) if moth else (0xf5a829,0xffdf71)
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
    m.horn('Sting',(140,0,54),(144,0,25),(126,0,4),14,INK)
    m.pivot('Impact',(-119,0,61),'Head')
    for s,side in SIDES:
        for i in range(2):
            root=V((4,s*14,91))
            tip=V((95+52*i+s*21,s*73,216-60*i+s*9))
            wing=m.bone(('Hindwing' if i else 'Wing')+side,root,tip)
            normal=ACROSS*s
            width=(47 if moth else 24)-i*6
            m.blade(wing,root,(root+tip)*.5+UP*23,tip,width,
                    (edge if i else coat) if moth else (0x6fbacf if s>0 else 0xb5ecdf),CHITIN,normal)
            sidevec=(tip-root).normalized().cross(normal)
            for j in (-1,1):
                m.sweep(wing,[root,root.lerp(tip,.53)+UP*12+sidevec*(j*width),tip],[2.8,1.5,.55],CHITIN)
            if moth:
                p=root.lerp(tip,.68)+UP*10+normal*10
                m.oval(wing,p,(19,4,25),INK,-.45)
                m.oval(wing,p+normal*4,(11,2,15),edge,-.45)


def widow(m,royal=False):
    shell=0x4c2959 if not royal else 0x373056
    edge=0xb454a7 if not royal else 0xea3b49
    m.bone('Body',(7,0,68),(-26,0,80),'Root')
    m.bone('Head',(-33,0,73),(-80,0,75))
    m.bone('Tail',(7,0,77),(97,0,107))
    legs(m,4,shell,edge,spider=True)
    m.oval('Tail',(64,0,104),(74,60,56),shell,.34,26)
    m.oval('Body',(-21,0,77),(55,38,45),CHITIN,.11,22)
    m.oval('Head',(-58,0,73),(34,35,32),VELVET,n=20)
    for s,side in SIDES:
        for i in range(4):
            a=V((32+i*18,0,149+6*i-i*i))
            m.horn('Tail',a,a+V((-15,38*s,-4)),a+V((-17,57*s,-41)),9,edge)
            if royal: m.horn('Tail',a,a+V((3,s*12,29)),a+V((33,s*20,49)),12,HORN)
        for i in range(3):
            m.oval('Head',(-83+i*9,(22+i*6)*s,84+i*4),(9-i,7,8-i),FIRE,n=14)
        a=V((-77,s*17,67))
        b=m.bone('Jaw'+side,a,a+V((-24,2*s,-45)),'Head')
        m.horn(b,a,a+V((-25,7*s,-18)),a+V((-18,4*s,-51)),14,IVORY)
        if s<0: m.pivot('Impact',a+V((-21,0,-28)),b)
