"""Drowned Coast and silent depths. The spine flexes in depth. A slung
pelvic fin and swept flukes keep the swimming beat legible in profile."""
from .skin import *
from .wild import jaw

TIDE={
    'shark':(0x295373,0x12344f,0x9ee2db,0x4bb3b6,SUN),
    'ray':(0x463986,0x211e4b,0x65dacd,0x8c81d7,ICE),
    'leviathan':(0x125768,0x14243b,0xb9be7c,0xd6a238,ICE),
    'calcified':(0x534359,0x261c35,0xd4bfa2,0x60d9bc,ICE),
    'pressure':(0x583653,0x281834,0x97bdbd,0xc63669,FIRE),
    'lurker':(0x214852,0x101d33,0x57986f,0x2bc5a3,ICE),
    'kraken':(0xb34244,0x491c40,0xf39865,0xe65852,SUN),
    'mother':(0x513575,0x262046,0x98d9c8,0xa766e8,ICE),
    'lake':(0x3c6598,0x283153,0x8bbcb9,0x4e9fda,ICE),
    'hydra':(0x206866,0x182d42,0xf0ad4e,0x57b99c,SUN),
}

def shoal(m,kind):
    if kind in ('kraken','lake','mother'):return cephalopod(m,kind)
    if kind=='hydra':return hydra(m)
    skin,dark,pale,accent,glow=TIDE[kind]
    ray=kind=='ray'
    levi=kind in ('leviathan','calcified')
    heavy=kind in ('pressure','lurker')
    h=V((-67,0,98))
    body=m.bone('Body',(17,0,98),(-29,0,99),'Root')
    m.bone('Keel',(-12,0,99),h)
    m.bone('Head',h,h+FRONT*60,'Keel')
    path=[(-66,0,98),(-22,0,99),(20,0,98),(64,0,94),(108,0,91),(145,3,101),(175,8,118)]
    binds=['Keel',body]
    for i,(a,b) in enumerate(zip(path[2:],path[3:])):
        binds.append(m.bone(f'Fluke{i}',a,b,binds[-1]))
    binds.append(binds[-1])
    z=.51 if ray else 1.25 if heavy else 1.
    depth=[34,48,46,37,23,14,11]
    m.sweep(binds,path,[(v*1.03,z*v) for v in depth],skin,28,5)
    m.sweep(binds,[V(a)-UP*(d*.69*z) for a,d in zip(path,depth)],
            [(d*.76,d*z*.41) for d in depth],pale,20,5)
    if not ray:
        for x,w,b in [(-8,1.,body),(96,.44,binds[3])]:
            a=V((x,0,132 if x<0 else 105))
            m.blade(b,a,a+V((22,0,62))*w,a+V((54,0,80))*w,23*w,dark,accent)
        for j in (-1,1):
            m.blade(binds[-1],path[-2],(185,2,102+22*j),(212,7,124+(93 if j>0 else -68)),
                    23 if j>0 else 19,skin,accent)
    else:
        m.horn(binds[-1],path[-2],path[-1],(236,0,123),7,glow)
    hinge=h+V((4,0,-8))
    lower=m.bone('Chin',hinge,h+V((-53,0,-27)),'Head')
    p=lambda x,y,z:h+V((x,y,z))
    m.sweep('Head',[p(27,0,4),p(0,0,7),p(-28,0,9),p(-56,0,5),p(-78,0,-1)],
            [(38,z*41),(44,z*35),(40,z*26),(27,z*15),(8,3)],skin,24,5)
    m.sweep(lower,[p(20,0,-16),p(-6,0,-29*z),p(-43,0,-31*z),p(-61,0,-23*z)],
            [(33,z*19),(37,z*13),(28,z*11),(11,3)],pale,19)
    if not ray:
        m.sweep(lower,[hinge,p(-28,0,-20),p(-58,0,-21)],[(30,17),(34,10),(10,4)],GUM,16)
        m.oval('Head',p(-28,0,-9),(39,36,7),GUM,-.12,22)
    m.pivot('Impact',p(-74,0,-6),'Head')
    for s,side in SIDES:
        m.eye('Head',p(-22,s*39,13),s,glow,1.04)
        m.horn('Head',p(-41,31*s,17),p(-19,41*s,26),p(18,39*s,37),8,accent)
        if not ray:
            for i in range(7):
                x=-60+7*i
                y=(19+2.45*i)*s
                m.horn('Head',p(x,y,-5),p(x-2,y,-13),p(x+5,y,-25 if i in (1,5) else -19),4.7,IVORY)
                m.horn(lower,p(x+3,y,-27),p(x+2,y,-21),p(x+4,y,-12),4.5,IVORY)
        start=V((-28,31*s,89))
        mid=V((25,103*s,107)) if ray else V((14,66*s,67))
        end=V((99,172*s,145)) if ray else V((68,91*s,45))
        arm=m.bone('Fin'+side,start,mid,'Keel')
        tip=m.bone('Fan'+side,mid,end,arm)
        width=52 if ray else 26
        m.sweep([arm,arm,tip,tip],[start,start.lerp(mid,.43),mid,end],[(width*.62,12),(width,9),(width*.81,6),(2,1)],
                dark,20,5,axis=FRONT)
        m.sweep([arm,arm,tip,tip],[start,start.lerp(mid,.43)+FRONT*width*.83,mid+FRONT*width*.64,end],
                [6,6,4,.25],accent,12,5)
        for j in range(3):
            x=-39+j*9
            m.sweep('Keel',[(x,42*s,115),(x+5,48*s,103),(x+9,43*s,82)],[2,4,1],dark)
        if levi:
            m.horn('Head',p(-36,27*s,18),p(-3,48*s,55),p(62,37*s,86),13,IVORY)
            m.sweep('Head',[p(-52,29*s,-3),p(-76,45*s,-27),p(-35,58*s,-64),p(14,57*s,-55)],[4,4,3,.4],accent,10,5)
        if ray:
            m.horn('Head',p(-42,28*s,5),p(-82,48*s,15),p(-99,33*s,42),13,pale)
        for j in range(6):
            a=V(path[j])+V((0,s*depth[j]*.84,z*depth[j]*.57))
            m.oval(binds[j],a,(12,5,8) if levi else (6,4,5),glow if j%2==0 else accent,.08,15)
            if levi or heavy:
                m.horn(binds[j],a,a+V((18,10*s,21)),a+V((54,11*s,28)),13,pale if levi else accent)
    if heavy:
        b=m.pivot('Lure',p(0,0,31),'Head')
        m.sweep(b,[p(0,0,32),p(-13,0,78),p(-60,0,87),p(-88,0,59)],[7,5,3,2],dark,14,7)
        m.oval(b,p(-88,0,57),(11,10,15),glow,n=18)

def cephalopod(m,kind):
    skin,dark,pale,accent,glow=TIDE[kind]
    m.bone("Body",(18,0,84),(3,0,124),'Root')
    m.bone("Head",(3,0,104),(-46,0,107))
    m.bone("Hood",(3,0,114),(58,0,188),'Head')
    m.sweep(['Body','Head','Hood','Hood','Hood'],[(0,0,60),(-15,0,102),(18,0,145),(58,0,169),(103,0,201)],
            [(39,44),(59,68),(75,68),(45,47),3],skin,32,7)
    m.oval('Head',(-43,0,81),(34,47,33),dark,.15,26)
    for s,side in SIDES:
        m.eye('Head',(-52,s*48,112),s,glow,1.7)
        m.sweep('Head',[(-67,21*s,117),(-51,52*s,129),(1,68*s,152),(21,63*s,169)],
                [4,13,12,.5],dark,15)
        m.horn('Head',(-59,22*s,94),(-85,18*s,84),(-91,11*s,55),14,IVORY)
        m.blade('Hood',(16,27*s,156),(33,65*s,215),(114,67*s,242),18,accent,pale,ACROSS*s)
        for i in range(4):
            p=V((i*17,s*(63-i**2*2),154+11*i))
            m.oval('Hood',p,(10-i,6,12-i),glow if i%2==0 else pale,.16)
            if kind=='mother':
                m.horn('Hood',p,p+V((9,16*s,36)),p+V((1,21*s,68)),12,GOLD)
        for arm in range(4):
            x=arm*27-46
            y=s*(44+7*(3-arm))
            path=[
                [(x,s*24,91),(-65,y,68),(-98,y,53),(-137,y,64),(-145,y,95),(-127,y,117),(-108,y,109)],
                [(x,s*32,79),(-47,y,54),(-65,y,24),(-51,y,14),(-23,y,12),(4,y,18),(14,y,42)],
                [(x,s*34,81),(33,y,59),(61,y,32),(88,y,13),(116,y,15),(132,y,38),(118,y,54)],
                [(x,s*24,101),(71,y,64),(103,y,53),(140,y,75),(149,y,119),(136,y,142),(116,y,137)],
            ][arm]
            keys=[]
            for i,(a,b) in enumerate(zip(path,path[1:])):
                key=m.bone(f'Arm{arm}_{i}'+side,a,b,keys[-1] if keys else 'Body')
                keys.append(key)
                c=V(a).lerp(V(b),.42)
                r=16-i*1.8
                o=c+V((1,r*s,-2))
                m.oval(key,o,(7-i*.75,4,8-i*.84),pale,.07,12)
                m.oval(key,o+ACROSS*s*3,(4-i*.43,3,4-i*.48),dark,.17,10)
            m.sweep(keys+[keys[-1]],path,[22,19,16,14,11,7,1],skin if arm%2==0 else accent,20,5)
            if s<0 and arm==0:m.pivot('Impact',path[-2],keys[-1])


def hydra(m):
    skin,dark,pale,accent,glow=TIDE['hydra']
    m.bone('Body',(41,0,42),(-3,0,64),'Root')
    m.oval('Body',(31,0,47),(85,56,44),skin,.05,28)
    for s,_ in SIDES:
        m.sweep('Body',[(74,s*16,55),(101,47*s,34),(67,68*s,22),(1,70*s,20),(-34,53*s,41)],
                [22,26,22,14,2],dark,20,6)
        for i in range(5):
            a=V((96-23*i,s*53,43))
            m.horn('Body',a,a+V((17,s*16,24)),a+V((31,s*14,34)),10,pale)
    for idx,(tag,points) in enumerate([
        ('',[(12,0,42),(6,0,85),(19,0,130),(-16,0,157),(-65,0,147)]),
        ('Reef',[(25,-25,34),(32,-54,60),(-4,-71,86),(-31,-74,79),(-54,-70,68)]),
        ('Foam',[(53,16,55),(89,36,108),(93,45,169),(69,48,212),(32,48,222)])]):
        keys=[]
        for i,(a,b) in enumerate(zip(points,points[1:])):
            key=m.bone(f'{tag}Sway{i}',a,b,keys[-1] if keys else 'Body')
            keys.append(key)
            m.horn(key,a,V(a)+V((38,0,13)),V(a)+V((58,0,32)),13,pale)
        m.sweep(keys+[keys[-1]],points,[34,31,27,23,21],skin if idx==0 else accent,24,5)
        key,chin=jaw(m,keys[-1],points[-1],skin,pale,glow,idx==0,.95,tag)
        for s,_ in SIDES:
            a=V(points[-1])+V((0,s*19,24))
            m.horn(key,a,a+V((16,s*16,26)),a+V((46,s*8,40)),8,IVORY)
