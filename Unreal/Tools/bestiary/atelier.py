"""The last halls of Act I. Compasses, winding frames and the six lights
of the Loom. The Origin holds all six and winds them back to one point."""
from .skin import *
from .elders import crystal
from .silk import DYES,spool
from .spirits import arc, AMBER, LILAC, PEARL, NIGHT, AZURE

HALO=(0xffe8af,.56,.1,1.4)
ARCH={
    'engine':(0,'clock'), 'frontier':(4,'heart'), 'break':(3,'torn'),
    'witness':(1,'oculus'), 'north':(5,'north'), 'watch':(4,'star'),
    'architect':(1,'compass'), 'origin':(5,'source'), 'master':(1,'great'),
    'shadow':(2,'shadow'), 'core':(0,'forge'), 'unmake':(3,'shorn'),
    'reality':(4,'hood'), 'weaver':(5,'robe'), 'world':(2,'world')
}


def orb(m,position,parent,colors,label,scale):
    dye,dark,rim,light=colors
    a=position
    mount=m.pivot(label,a,parent)
    m.oval(mount,a,V((18,19,20))*scale,dark,n=19)
    for s,tag in SIDES:
        m.oval(mount,a+ACROSS*s*13*scale,V((17,11,17))*scale,rim,n=16)
        m.oval(mount,a+ACROSS*s*20*scale,V((13,9,13))*scale,light,n=16)
    return mount


def orrery(m,colors,style):
    dye,dark,rim,light=colors
    p=V((0,0,117))
    body=m.bone('Body',p,p+UP*48,'Root')
    axle=m.pivot('Axle',p,body)
    head=m.pivot('Head',p+FRONT*19,axle)
    m.pivot('Channel',p+FRONT*38,head)
    gem=m.pivot('Gem',p+FRONT*56,head)
    m.pivot('Impact',p+FRONT*63,gem)
    is_star=style in ('north','star')
    broken=style=='torn'
    if is_star:
        m.pivot('Pole',p,axle)
    if broken:
        m.pivot('Sunder',p,axle)
    m.oval(head,p,(57,48,52),dark,n=30)
    m.oval(head,p+FRONT*19,(39,50,49),dye,n=24)
    m.oval(gem,p+FRONT*43,(27,32,31),light,n=24)
    m.oval(gem,p+FRONT*56,(20,27,22),HALO if is_star else NIGHT,n=21)
    if style=='oculus':
        m.oval(gem,p+V((-69,-14,4)),(11,15,17),light,n=20)
        m.oval(gem,p+V((-74,-21,4)),(6,7,13),dark,n=16)
    for j in range(3):
        key=m.pivot('Orrery'+str(j),p,axle)
        r=53+j*17
        for i in range(4):
            a=pi*i*.5
            arc(m,key,p,FRONT*r,UP*r,a+.064,a+1.47,9-j*2,4,rim if j!=1 else dye,14)
            arc(m,key,p,FRONT*(r+6),UP*(r+6),a+.11,a+1.47,2,1,light,14)
            d=FRONT*cos(a)+UP*sin(a)
            m.oval(key,p+d*r,(9,11,9),rim,n=13)
            if style=='clock':
                for k in range(3):
                    u=a+.22+.36*k
                    t=FRONT*cos(u)+UP*sin(u)
                    m.sweep(key,[p+t*r,p+t*(r+14)],[(8,8),(9,7)],rim,8,1)
        if j==2 and is_star:
            for i in range(8):
                u=tau*i/8
                t=FRONT*cos(u)+UP*sin(u)
                L=57 if i%2 else 30
                crystal(m,key,p+t*(r-15),p+t*(r+L),17,rim,light)
    for j in range(6):
        a=tau*j/6
        d=V((cos(a)*.89,.34*sin(2*a),sin(a)))
        part=orb(m,p+d*99,axle,DYES[j] if style=='heart' else colors,'Source'+str(j),.85)
        if style=='clock':
            spool(m,part,p+d*99,UP,18,25,colors)
        elif broken:
            for i in range(4):
                b=p+d*105+ACROSS*(i*6-9)
                m.sweep(part,[b,b+d*15+UP*7,b+d*(28+12*sin(i))],[4,3,.2],dye if i%2 else light)
        else:
            crystal(m,part,p+d*96,p+d*(124+9*(j%2)),12,dye,light)
        if not is_star:
            normal=V((-sin(a),0,cos(a)))
            m.sweep(part,[p+d*47,p+d*61+normal*17,p+d*88],[7,6,2],rim,12)
    for s,tag in SIDES:
        for j in range(5):
            q=p+V((31,j*6*s,(j-2)*16))
            k=m.pivot('Ribbon'+tag+str(j),q,body)
            b=q+V((54,s*47,(j-2)*17))
            c=b+V((41,5*s,11*j-8))
            m.sweep(k,[q,b,c,c+V((24,s*11,-11))],[5,7,4,.3],dye if j%2 else light)


def sovereign(m,colors,style):
    dye,dark,rim,light=colors
    source=style=='source'
    architect=style in ('compass','great','forge','shadow')
    large=source or style in ('great','world','shorn')
    unmaker=style in ('shadow','shorn')
    if source:
        dye,dark,rim,light=0x363668,0x100f29,GOLD,HALO
    foot=V((17,0,81))
    p=V((-5,0,135))
    h=p+V((-26,0,18))
    body=m.bone('Body',foot,p,'Root')
    sternum=m.bone('Mantle',p,h,body)
    head=m.bone('Head',h,h+UP*40,sternum)
    if source:m.pivot('Origin',p,sternum)
    if unmaker:m.pivot('Sever',p,sternum)
    if architect:m.pivot('Planner',p,sternum)
    # A segmented hanging stole opens as the figure rises.
    m.sweep([body,body,sternum,sternum],[foot-UP*23,foot,p,h+UP*11],
            [(21,18),(26,25),(53,33),(28,28)],dark,24,5)
    m.sweep(sternum,[p-UP*27,p,p+UP*11],[(23,23),(47,35),(42,32)],dye,24)
    for j in range(3):
        q=foot+UP*14*j
        m.sweep(body,[q,q+UP*(4 if j else 8)],[(34+j*3,32),(35+j*3,32)],rim,20)
    orb(m,p+V((-32,0,-5)),sternum,colors,'Seal',.59)
    for i in range(10):
        a=tau*i/10
        d=V((cos(a),sin(a),0))
        q=foot+d*23
        b=q+d*9+V((11,0,-31))
        c=b+d*16+V((26,0,-29+8*sin(a)))
        k=m.bone('Fold'+str(i),q,c,body)
        m.sweep(k,[q,b,c,c+V((31,0,-11+9*sin(i*3)))],[(9,21),(13,23),(9,14),1],
                dark if i%2 else dye,16,4,d)
        m.sweep(k,[q+d*10,b+d*14,c+d*9,c+V((30,0,-10))],[3,4,3,.3],rim if i%2 else light,8)
    # The luminous brow is visible between the outer edges of the mask.
    m.oval(head,h+UP*23,(29,31,38),dark,.13,24)
    m.sweep(head,[h+UP*20,h+V((9,0,43)),h+V((27,0,55)),h+V((59,0,47))],
            [(35,32),(33,35),(31,31),1],dye,23,4)
    m.oval(head,h+V((-19,0,19)),(17,23,28),NIGHT,.07,20)
    for s,tag in SIDES:
        v=lambda x,y,z:h+V((x,s*y,z))
        m.eye(head,v(-29,18,20),s,light,.86,False)
        m.sweep(head,[v(-41,12,22),v(-23,27,28),v(2,33,41),v(42,41,69)],
                [3,9,12,.4],rim,14,4)
        m.sweep(head,[v(-29,23,13),v(-11,29,13),v(16,32,26),v(53,47,41)],
                [4,7,11,.4],rim if source else dye,14)
        m.horn(head,v(-11,26,12),v(-9,29,-7),v(-24,17,-36),8,rim if unmaker else dye)
        if architect:
            a=v(-3,21,42)
            m.sweep(head,[a,v(-17,31,69),v(-28,17,93)],[10,7,1],rim,13,4)
        if unmaker:
            m.sweep(head,[v(0,21,26),v(24,39,13),v(42,41,48),v(28,49,88)],
                    [14,12,8,.1],rim,16,5)
    if source:
        m.sweep(head,[h+V((-29,0,14)),h+V((-34,0,41)),h+V((-25,0,70)),h+V((-9,0,107))],
                [(8,7),(11,10),(9,5),.2],rim,14,4)
        m.oval(head,h+V((-36,0,41)),(9,14,12),light,n=16)
        for j in range(-2,3):
            q=h+V((-26,8*j,5))
            m.horn(head,q,q+V((-9,j*2,-17)),q+V((0,0,-46+11*abs(j))),7,rim)
    # Frames stand behind the head. The three pairs of spindle lights
    # correspond to the original paired choices in the Loom.
    if large or architect:
        origin=p+V((33,38,16))
        ring=m.pivot('Halo',origin,sternum)
        size=97 if large else 73
        for j in range(6):
            a=j*tau/6
            arc(m,ring,origin,FRONT*size,UP*size,a+.05,a+.974,5.5,4,rim,17)
            arc(m,ring,origin,FRONT*(size-9),UP*(size-9),a+.09,a+.95,2,2,light,14)
            t=FRONT*cos(a)+UP*sin(a)
            q=origin+t*size
            orb(m,q,ring,DYES[j] if source or style=='world' else colors,'Star'+str(j),.7)
            crystal(m,ring,q+t*6,q+t*(42 if j%2 else 23),9,rim,DYES[j][3] if source else light)
    for s,tag in SIDES:
        a=p+V((3,43*s,6))
        b=a+V((6,13*s,-56))
        c=b+V((-57,2*s,19))
        shoulder=m.bone('Raise'+tag,a,b,sternum)
        fore=m.bone('Sleeve'+tag,b,c,shoulder)
        hand=m.bone('Grasp'+tag,c,c+FRONT*24,fore)
        m.sweep([shoulder,shoulder,fore,fore],[a,a.lerp(b,.69),b,c],
                [27,17,14,15],dark,18,5)
        m.oval(shoulder,a,(29,26,26),dye,n=18)
        aw=ACROSS*s
        for j in range(3):
            q=a+V((j*9,15*s,-j*9))
            m.sweep(shoulder,[q+FRONT*21,q+UP*19,q+V((27,7*s,16)),q+V((45,8*s,36))],
                    [(5,5),(13,15),(12,11),1],rim if j==1 else dye,13)
        m.oval(shoulder,a+aw*26,(17,8,17),rim,n=19)
        m.oval(shoulder,a+aw*31,(12,8,12),dark,n=19)
        m.oval(shoulder,a+aw*36,(6,6,9),light,n=16)
        m.sweep(fore,[b,b.lerp(c,.44),c],[13,18,21],dye,16)
        for t in (.27,.78,.93):
            m.sweep(fore,[b.lerp(c,t-.063),b.lerp(c,t+.033)],[22,23],rim,16,1)
        m.oval(hand,c+V((-9,0,-2)),(23,18,14),rim,n=17)
        for i in range(4):
            q=c+V((-19,s*(i-1.5)*9,-3))
            finger=m.pivot('Digit'+tag+str(i),q,hand)
            m.sweep(finger,[q,q+V((-13,2*i,2)),q+V((-21,3*i,12)),q+V((-24,i*3,24))],
                    [6.5,6,4,.2],rim,12,4)
        if s<0:
            m.pivot('Channel',c,hand)
            ball=c+V((-19,0,29))
            focus=m.pivot('Gem',ball,hand)
            m.oval(focus,ball,(15,13,16),light,n=20)
            m.pivot('Impact',ball,focus)
            for j in range(3):
                arc(m,focus,ball,FRONT*21,UP*21,j*tau/3,j*tau/3+1.64,3,1,rim,15)
        # Articulated metal quills, carrying thread from the six sources.
        for i in range(3 if not source else 6):
            t=i/(5 if source else 2)
            q=p+V((24,27*s,26-i*6))
            b=q+V((39,14*s,33-47*t))
            c=b+V((48,9*s,29-43*t))
            d=c+V((59-15*t,11*s,26-63*t))
            hinge=m.bone('Quill'+tag+str(i),q,b,sternum)
            outer=m.bone('Nib'+tag+str(i),b,c,hinge)
            shade=dark if i%2 else dye
            strand=DYES[i][3] if source else light
            m.sweep(hinge,[q,b],[11,7],rim,14)
            m.oval(outer,b,(10,11,11),shade)
            m.oval(outer,b+aw*7,(6,6,6),strand)
            m.sweep(outer,[b,c,d],[(6,11),(8,16),(2,1)],shade,14,5)
            m.sweep(outer,[b+aw*8,c+aw*9,d+aw*4],[3,4,.5],strand,10,4)
            m.sweep(outer,[b+UP*7,c+UP*16,d],[3,4,1],rim,10,4)
            if architect:
                m.horn(outer,c+V((-8,0,7)),d+UP*21,d+V((19,0,36)),7,rim)
    if style in ('world','robe'):
        spool(m,sternum,p+V((45,0,33)),UP,29,66,colors)


def builder(m,kind):
    index,style=ARCH[kind]
    if style in ('clock','heart','torn','oculus','star','north'):
        orrery(m,DYES[index],style)
    else:
        sovereign(m,DYES[index],style)
