"""Original Meadow and Thicket beasts. Mouths have independent lower jaws.
Back plates, hood chevrons and leaf veins highlight the action line."""
from .skin import *

GREEN,TEAL,LIME,RED,ROOT = 0x458531,0x124641,0xaac542,0xbb343c,0x603337

def jaw(m,parent,h,paint,trim,light,impact=True,snout=1,tag=''):
    h=V(h)
    upper=m.bone(tag+'Head',h,h+V((-45,0,8)),parent)
    hinge=h+V((-7,0,-7))
    lower=m.bone(tag+'Chin',hinge,h+V((-55,0,-18)),upper)
    def p(x,z,y=0):return h+V((x*snout,y,z))
    m.sweep(upper,[p(17,4),p(-5,9),p(-29,7),p(-50,4),p(-63,7)],
            [(11,16),(33,23),(31,17),(24,12),(11,6)],paint,24)
    m.sweep(lower,[hinge,p(-19,-15),p(-44,-18),p(-58,-14)],[(20,9),(24,9),(19,7),(10,3)],trim,18)
    m.sweep(lower,[hinge,p(-26,-8),p(-48,-12)],[(18,5),(19,6),(15,4)],GUM,14)
    m.oval(upper,p(-31,-5),(26*snout,26,5),GUM,.03,18)
    for s,side in SIDES:
        m.eye(upper,p(-24,12,s*27),s,light,1.09)
        m.sweep(upper,[p(-50,11,s*17),p(-30,18,s*31),p(-1,31,s*29),p(14,39,s*22)],
                [3,7,10,.45],trim,13)
        m.horn(upper,p(-50,0,s*16),p(-56,-12,s*17),p(-50,-26,s*16),5,IVORY,14)
        m.oval(upper,p(-57,10,s*13),(6,3,2.4),INK,-.4,14)
        for i in range(3):
            x=-39+i*8
            m.horn(upper,p(x,-4,s*(20+i)),p(x,-8,s*(20+i)),p(x+3,-13,s*(19+i)),2.9,IVORY)
            m.horn(lower,p(x+4,-13,s*(16+i)),p(x+3,-9,s*(16+i)),p(x+1,-6,s*(16+i)),2.6,IVORY)
    if impact:m.pivot('Impact',p(-59,-9,-16),upper)
    return upper,lower


def adder(m,kind='grass'):
    magma=kind=='magma'
    eel=kind=='eel'
    paint,shade,trim,light={
        'grass':(0x1f9777,0x12384a,0xe4bf69,SUN),
        'magma':(0x833233,0x301d33,0xf18733,FIRE),
        'eel':(0x3658a1,0x0f2447,0x51ced7,ICE)}[kind]
    body=m.bone('Body',(47,0,29),(10,0,30),'Root')
    path=[(10,0,26),(-18,5,31),(-21,12,51),(1,9,77),(14,4,101),(4,0,124),(-18,0,133),(-37,0,130)]
    if eel: path=[(10,0,41),(22,0,63),(46,0,71),(57,0,96),(40,0,114),(12,0,114),(-15,0,107),(-40,0,97)]
    radii=[29,27,24,21,22,24,22,20]
    keys=[]
    for i,(a,b) in enumerate(zip(path,path[1:])):
        keys.append(m.bone('Coil'+str(i),a,b,keys[-1] if keys else body))
        center=V(a).lerp(V(b),.5)
        tangent=(V(b)-V(a)).normalized()
        normal=tangent.cross(ACROSS).normalized()
        angle=atan(tangent)
        for s,side in SIDES:
            edge=center+ACROSS*(radii[i]-.5)*s
            m.oval(keys[-1],edge,(6,3,14),trim,angle+.33,14)
            if i in (4,5) and not eel:
                m.blade(keys[-1],center+ACROSS*14*s,center+V((39,47*s,20)),center+V((61,53*s,11)),
                        22,shade,trim,ACROSS*s)
        if magma or eel:
            m.horn(keys[-1],center-normal*14,center-normal*29+V((12,0,4)),
                   center-normal*44+V((27,1,10)),10,FIRE if magma else trim)
    m.sweep(keys+[keys[-1]],path,radii,paint,24,5)
    # Low coil doubles back across the foreground.
    tail=[path[0],(48,0,26),(83,-12,26),(107,-33,24),(89,-56,20),(43,-60,15),
          (16,-45,11),(-19,-55,11),(-36,-60,23)]
    if eel: tail=[path[0],(43,0,22),(85,0,26),(117,0,42),(142,0,48),(177,0,40)]
    tailkeys=[body]
    for i,(a,b) in enumerate(zip(tail[1:],tail[2:])):
        tailkeys.append(m.bone('Curl'+str(i),a,b,tailkeys[-1]))
        if not eel:
            m.oval(tailkeys[-1],a,(8,13,12),trim,.05)
    m.sweep(tailkeys+[tailkeys[-1]],tail,[28,25,18,13,8,4] if eel else [29,26,25,24,20,16,12,8,1],paint,22,4)
    if eel:
        for i in (-1,1):
            m.blade(tailkeys[-1],tail[-2],(175,0,42+15*i),(205,0,42+37*i),15,trim,ICE)
    else:
        for i in range(4):
            a=V(tail[-1])+V((-4*i,0,6*i))
            m.oval(tailkeys[-1],a,(7-i,9-i,6),trim if i%2 else shade)
    h=V(path[-1])
    upper,lower=jaw(m,keys[-1],h,paint,trim,light)
    tongue=m.bone("Tongue",h+V((-48,0,-10)),h+V((-77,0,-11)),lower)
    m.sweep(tongue,[h+V((-44,0,-11)),h+V((-74,0,-13)),h+V((-86,0,-10))],[3.5,2.6,1.4],RED,9)
    for s,_ in SIDES:
        m.horn(tongue,h+V((-78,0,-12)),h+V((-89,s*3,-9)),h+V((-101,s*8,-12)),1.7,RED)
        if magma or eel:
            m.horn(upper,h+V((0,18*s,20)),h+V((19,s*22,42)),h+V((50,s*19,56)),11,IVORY if magma else ICE)

def atan(tangent):
    from math import atan2
    return atan2(tangent.z,tangent.x)


def grub(m):
    m.bone('Body',(23,0,37),(-10,0,39),'Root')
    last='Body'
    for i in range(6):
        x=105-i*34
        z=29+9*sin(.7*i)+3*i
        bone=m.pivot('Ring'+str(i),(x,0,z),last)
        # The segments are supported individually by their own ventral feet.
        last='Body'
        r=(24,30,35,36,36,34)[i]
        m.oval(bone,(x,0,z),(31,r,r),0xd9b165 if i%2 else 0xeac671,-.15,22)
        m.oval(bone,(x,0,z+r*.64),(20,r*.82,r*.48),0xb35b25,-.12,17)
        for s,side in SIDES:
            m.oval(bone,(x,s*r,z),(6,3,7),0x642f22,.1,12)
            m.horn(bone,(x,13*s,z-7),(x-3,25*s,z-28),(x-14,s*33,2),9,ROOT)
    head=m.bone('Head',(-62,0,52),(-98,0,56),'Ring5')
    m.oval(head,(-80,0,58),(36,39,38),0x6b3038,.05,26)
    for s,side in SIDES:
        m.eye(head,(-99,30*s,63),s,SUN,.82)
        m.horn(head,(-100,s*24,70),(-75,34*s,86),(-58,s*26,105),8,0xdd8f38)
        m.oval(head,(-104,21*s,45),(12,12,14),INK,.1)
        b=m.pivot('Pincer'+side,(-100,22*s,44),head)
        m.horn(b,(-105,21*s,42),(-125,28*s,32),(-141,11*s,48),9,IVORY)
        if s<0:m.pivot('Impact',(-137,s*14,47),b)


def toad(m):
    # Short splayed forearms, folded haunches and the collapsible throat sac.
    moss, belly, spots = 0x749d33,0xe1b449,0x194635
    m.bone('Body',(46,0,54),(-35,0,64),'Root')
    m.sweep('Body',[(97,0,40),(71,0,52),(30,0,64),(-16,0,65),(-40,0,61)],
            [(14,17),(48,37),(61,48),(56,46),(32,30)],moss,26)
    m.oval('Body',(24,0,43),(63,55,30),belly,.02,24)
    m.bone('Head',(-22,0,74),(-86,0,80))
    m.sweep('Head',[(3,0,82),(-31,0,90),(-64,0,84),(-95,0,78),(-108,0,77)],
            [(45,25),(61,36),(60,28),(42,15),(18,6)],moss,28)
    m.oval('Head',(-55,0,66),(54,60,10),GUM,.03,24)
    m.bone('Chin',(-16,0,65),(-90,0,58),'Head')
    m.oval('Chin',(-60,0,57),(48,58,13),belly,.04,24)
    m.oval('Chin',(-61,0,64),(44,53,7),RED,.04,22)
    m.pivot('Sac',(-39,0,54),'Chin')
    m.oval('Sac',(-49,0,44),(40,46,25),0xf88b28,.15,24)
    for s,side in SIDES:
        m.oval('Head',(-50,43*s,103),(30,26,27),moss,.32,22)
        m.eye("Head",(-62,s*61,107),s,SUN,1.53)
        m.horn('Head',(-63,47*s,118),(-46,49*s,130),(-23,s*43,148),14,spots)
        m.oval('Head',(-99,s*26,87),(4,4,3),INK)
        m.horn('Chin',(-87,s*38,61),(-91,s*39,71),(-89,s*39,79),5,IVORY)
        m.sweep('Head',[(-99,31*s,72),(-70,53*s,71),(-28,61*s,72),(-8,48*s,85)],[3,5,6,2],spots)
        for i in range(4):
            x=i*20+7
            m.oval('Body',(x,(54-i**2)*s,79-3*i),(9,6,6),spots,0,12)
            m.oval('Body',(x,(32-i)*s,102-4*i),(7,7,5),belly,0,12)
        for front in (True,False):
            name=('Front' if front else 'Hind')+side
            a,b,c=[(-21,s*40,66),(-4,s*64,33),(-43,s*65,12)] if front else [(56,s*36,53),(13,s*67,40),(84,s*69,12)]
            arm=m.bone(name,a,b)
            shin=m.bone(name+'Shin',b,c,arm)
            foot=m.bone(name+'Foot',c,V(c)+FRONT*27,shin)
            m.sweep(arm,[a,(V(a)+V(b))*.5+UP*6,b],[16,18,13] if front else [27,32,21],moss,20)
            m.sweep(shin,[b,(V(b)+V(c))*.5,c],[14,16,8] if front else [20,19,11],spots,16)
            m.oval(foot,V(c)+FRONT*10,(16,11,8),moss,.05)
            for i in range(-1,2):
                tip=V(c)+V((-41+abs(i)*9,i*s*19,-6))
                m.sweep(foot,[c,(V(c)+tip)*.5,tip],[6,4,2.4],belly,9)
                m.oval(foot,tip,(7,5,4),belly,n=12)
    base,mid,tip=(-56,0,67),(-77,0,68),(-94,0,69)
    m.bone('Tongue',base,mid,'Head')
    m.pivot('Lick',mid,'Tongue')
    m.pivot('Tip',tip,'Lick')
    m.sweep(['Tongue','Lick','Tip'],[base,mid,tip],[11,6,8],RED,18,8)
    m.oval('Tip',tip,(15,11,10),0xe95654,.08,18)
    m.pivot('Impact',(-108,0,68),'Tip')

def thicket(m,kind='sprout'):
    queen=kind=='queen'
    thorn=kind=='thorn'
    bark,wood,leaf,edge,petal,light={
        'sprout':(0x634233,0xc68b41,0x2f8248,0xccdc54,0xe77427,SUN),
        'queen':(0x633642,0xe0ac72,0x733471,0xffb769,0xb03149,SUN),
        'thorn':(0x412839,0xa13b42,0x225650,0x6dc968,0x9e2849,FIRE)}[kind]
    m.bone('Body',(20,0,39),(-22,0,46),'Root')
    m.oval('Body',(20,0,49),(48,39,42),bark,0,24)
    for i in range(7):
        angle=tau*i/7
        d=V((cos(angle),sin(angle),0))
        stem=V((19,0,48))+d*26
        m.sweep('Body',[stem-UP*25,stem+d*9,stem+UP*32-d*12],[6,9,5],wood,10)
        m.blade('Body',stem,stem+UP*42+d*46,stem+UP*17+d*79,17,leaf,edge,d.cross(UP))
    p=[(9,0,53),(29,0,86),(17,0,120),(-14,0,135),(-41,0,126)]
    if not (queen or thorn):
        p=[(9,0,43),(25,0,61),(11,0,80),(-9,0,87),(-35,0,85)]
    keys=[]
    for i,(a,b) in enumerate(zip(p,p[1:])):
        keys.append(m.bone('Stem'+str(i),a,b,keys[-1] if keys else 'Body'))
    m.sweep(keys+[keys[-1]],p,[24,19,19,22,23],wood,22,6)
    h=V(p[-1])
    v=lambda x,y,z:h+V((x,y,z))
    if thorn:
        head,chin=jaw(m,keys[-1],h,petal,edge,light,snout=1.24)
        for i in range(10):
            a=tau*i/10
            d=V((.1,cos(a),sin(a)))
            m.blade(head,h+d*10,h+d*68+FRONT*30,h+d*88-FRONT*20,23,leaf,edge,d.cross(FRONT))
            m.horn(head,h+d*23,h+d*41+FRONT*16,h+d*50+FRONT*57,9,IVORY)
    else:
        head=m.pivot('Head',h,keys[-1])
        m.oval(head,v(-8,0,7),(48,44,39),wood,.03,28)
        for s,side in SIDES:
            m.eye(head,v(-37,31*s,8),s,light,1.2)
            m.sweep(head,[v(-54,18*s,18),v(-35,32*s,23),v(-6,43*s,27)],[3,7,9],bark)
            m.horn(head,v(-46,21*s,1),v(-56,22*s,-7),v(-53,23*s,-19),6,IVORY)
        m.oval(head,v(-45,0,-5),(8,27,6),INK,-.17)
        if queen:
            m.pivot('Cap',v(-7,0,16),head)
            m.sweep('Cap',[v(-4,0,14),v(-2,0,29),v(0,0,53),v(6,0,79),v(19,0,94)],
                    [31,80,65,37,5],petal,40,6)
            for i in range(16):
                a=tau*i/16
                d=V((cos(a),sin(a),0))
                m.sweep('Cap',[v(-4,0,12)+d*26,v(-3,0,21)+d*54,v(-2,0,29)+d*80],[4,6,4],IVORY)
                m.oval('Cap',v(0,0,56+i%3*7)+d*(60-i%3*7),(10,10,8),edge,.0,14)
                if i%2:
                    m.horn('Cap',v(2,0,64)+d*36,v(8,0,83)+d*39,v(6,0,103)+d*45,9,GOLD)
        else:
            m.pivot('Bud',v(-6,0,30),head)
            for i in range(6):
                a=tau*i/6
                d=V((cos(a),sin(a),0))
                m.blade('Bud',v(-7,0,28),v(-3,0,95)+d*37,v(0,0,71)+d*69,21,leaf,edge,d.cross(UP))
            m.oval('Bud',v(-6,0,63),(22,21,32),petal,-.11,24)
    for s,side in SIDES:
        # A woody, bowed vine carries a sharpened claw or spore pod.
        root,elbow,tip=(12,33*s,64),(34,74*s,98),(-44,77*s,87)
        name=m.bone('Vine'+side,root,elbow)
        end=m.bone('Hook'+side,elbow,tip,name)
        m.sweep([name,name,end,end],[root,(31,55*s,78),elbow,tip],[15,12,11,9],leaf,18,5)
        m.oval(end,tip,(20,18,15),petal,.0,18)
        m.horn(end,tip,(-70,74*s,104),(-97,65*s,96),12,IVORY if not queen else edge)
        m.horn(end,tip,(-63,73*s,66),(-84,64*s,74),9,IVORY)
        if not thorn and s<0:m.pivot('Impact',(-95,65*s,96),end)
        for i in range(2):
            name=f'Root{i}'+side
            x=4+43*i
            a,b,c=(x,20*s,45),(x+(-27+55*i),42*s,38),(x+(-38+79*i),45*s,10)
            m.bone(name,a,b)
            m.bone(name+'Shin',b,c,name)
            m.bone(name+'Foot',c,V(c)+FRONT*25,name+'Shin')
            m.sweep([name,name+'Shin',name+'Foot'],[a,b,c],[16,14,9],bark,16,5)
            for j in range(-1,2):
                m.horn(name+'Foot',c,V(c)+V((-20,j*6,0)),V(c)+V((-37+6*abs(j),j*16,-7)),8,wood)
