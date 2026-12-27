"""The last halls of Act I. Compasses, winding frames and the six lights
of the Loom. The Origin holds all six and winds them back to one point."""
from .skin import *
from .elders import crystal
from . import loomcraft
from .astral import iris, meridian, bezel, gleam, metal
from .gouache import hue, stroke, fluted
from .bloom import tint, satin, quill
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
        bezel(m,mount,a+ACROSS*s*16*scale,18.4*scale,15*scale,rim,dark,light,s,n=14)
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
    m.oval(gem,p+FRONT*43,(27,32,31),dark,n=27)
    loomcraft.clockface(m,head,p,dye,dark,rim,light)
    if style=='oculus':
        iris(m,gem,p+V((-61,-18,4)),27,dark,light)
    else:
        bezel(m,gem,p+FRONT*46-ACROSS*26,27,12,rim,dark,HALO if is_star else light,n=14)
        for s,tag in SIDES:
            bezel(m,head,p+ACROSS*45*s,33,18,rim,dark,light,s,n=16)
    for j in range(3):
        key=m.pivot('Orrery'+str(j),p,axle)
        r=53+j*17
        for i in range(4):
            a=pi*i*.5
            meridian(m,key,p,r,a+.064,a+1.47,10.-j*1.8,6.,
                     rim if j!=1 else dye,dark,light,27)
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
                loomcraft.point(m,key,p+t*(r-9),t,L+9,14,dye,dark,rim,light)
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
            loomcraft.point(m,part,p+d*104,d,26+8*(j%2),10.5,dye,dark,rim,light)
        if not is_star:
            normal=V((-sin(a),0,cos(a)))
            m.sweep(part,[p+d*47,p+d*61+normal*17,p+d*88],[7,6,2],rim,12)
    for s,tag in SIDES:
        for j in range(5):
            q=p+V((31,j*6*s,(j-2)*16))
            k=m.pivot('Ribbon'+tag+str(j),q,body)
            b=q+V((54,s*47,(j-2)*17))
            c=b+V((41,5*s,11*j-8))
            end=c+V((29-j*4,s*11,15.-4*j))
            stroke(m,k,q,b,end,13.4,dark,dye if j%2 else rim,ACROSS*s,bend=.8,leaf=True)
            quill(m,k,q+ACROSS*5*s,b+ACROSS*8*s,end,8.,dye,hue(light),s*ACROSS)
            m.sweep(k,[q,b,end],[1.2,2.3,.25],gleam(light,.34),10,6)


def sovereign(m,colors,style):
    dye,dark,rim,light=colors
    source=style=='source'
    architect=style in ('compass','great','forge','shadow')
    large=source or style in ('great','world','shorn')
    unmaker=style in ('shadow','shorn')
    if source:
        dye,dark,rim,light=0x363668,0x100f29,GOLD,HALO
        m.substrate = 'Iron'
        m.materials.update({dye:'Steel', dark:'Iron', rim:'Gold', light:'Rune'})
    if style=='great':
        dye,dark,rim,light=0x166980,0x112137,(0xe5bc76,.56,.48,0.),AZURE
    if style=='shorn':
        dye,dark,rim,light=0x99304f,0x270f2e,(0xd39960,.57,.39,0.),(0xff5d61,.7,0,1.37)
    if not source:
        m.materials.update({dye:'Steel', dark:'Iron', rim:m.material(rim, 'Bronze'), light:'Rune'})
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
        loomcraft.mantle(m,k,q,b,c,c+V((31,0,-11+9*sin(i*3))),
                         d,dye,dark,rim,light,i%2)
    # The luminous brow is visible between the outer edges of the mask.
    m.oval(head,h+UP*23,(29,31,38),dark,.13,24)
    m.sweep(head,[h+UP*20,h+V((9,0,43)),h+V((27,0,55)),h+V((59,0,47))],
            [(35,32),(33,35),(31,31),1],dye,23,4)
    m.oval(head,h+V((-19,0,19)),(17,23,28),NIGHT,.07,20)
    for s,tag in SIDES:
        v=lambda x,y,z:h+V((x,s*y,z))
        loomcraft.face(m,head,h,s,dye,dark,rim,light,source,unmaker)
        if style=='great':
            for j in range(3):
                a=v(17*j-16,19,24)
                loomcraft.point(m,head,a,V((9,9*s,44)),44+24*(j%2),13.,dye,dark,rim,light)
        elif architect:
            a=v(-3,21,42)
            fluted(m,head,[a,v(-17,31,69),v(-28,17,93)],[10,7,.19],dye,rim,n=18)
        if unmaker:
            m.sweep(head,[v(0,21,26),v(24,39,13),v(42,41,48),v(28,49,88)],
                    [14,12,8,.1],rim,16,5)
    if source:
        fluted(m,head,[h+V((-29,0,14)),h+V((-34,0,41)),h+V((-25,0,70)),h+V((-9,0,107))],
               [6.,10.,8.,.21],tint(hue(rim),0x6f1d2b,.54),0xffe7aa,n=20,steps=6,rings=5)
        bezel(m,head,h+V((-36,-6,41)),9.5,11.,rim,dark,light,n=10,aspect=1.3)
        for j in range(-2,3):
            q=h+V((-26,8*j,5))
            stroke(m,head,q,q+V((-12,j*3,-22)),q+V((4,0,-49+9*abs(j))),
                   6.3,0x7d383b,0xffdd8e,FRONT,bend=1.32,leaf=True)
    # Frames stand behind the head. The three pairs of spindle lights
    # correspond to the original paired choices in the Loom.
    if large or architect:
        origin=p+V((54 if source else 45,44,29 if source else 21))
        ring=m.pivot('Halo',origin,sternum)
        if style=='great':
            # The architect draws a square with a golden pair of compasses.
            m.pivot('Draft',origin,ring)
            for j in range(2):
                radius=119-31*j
                corners=[origin+(FRONT*cos(k*tau/4)+UP*sin(k*tau/4))*radius for k in range(4)]
                for i,u in enumerate(corners):
                    end=corners[(i+1)%4]
                    m.sweep(ring,[u,end],[9,9],rim if j==0 else dye,8,1)
                    m.sweep(ring,[u-ACROSS*8,end-ACROSS*8],[3,3],light if j else dark,7,1)
                    m.oval(ring,u,(12,10,12),rim,n=18)
            for s,_ in SIDES:
                tip=origin+FRONT*(101*s)-UP*61
                m.sweep(ring,[origin+UP*107,tip],[13,5],rim,9,1)
                crystal(m,ring,tip,tip-UP*34,9,dark,light)
            orb(m,origin+UP*104,ring,colors,'Star0',.8)
        else:
            size=122 if source else 107 if style=='shorn' else 87 if large else 69
            for j in range(6):
                if unmaker and j in (1,5):
                    continue
                a=j*tau/6
                r=size+(14 if unmaker and j%2 else 0)
                start=a+(.27 if unmaker else .034)
                sign=DYES[j][3] if source else light
                meridian(m,ring,origin,r,start,a+.989,10 if source else 8,
                         7.7 if source else 5.2,rim,dark,sign,48 if source else 34)
                arc(m,ring,origin,FRONT*(r-11),UP*(r-11),start,a+.964,2,1.,gleam(sign,.52),21)
                t=FRONT*cos(a)+UP*sin(a)
                q=origin+t*r
                orb(m,q,ring,DYES[j] if source or style=='world' else colors,'Star'+str(j),.69)
                if source:
                    for n in range(1,5):
                        u=a+n*tau/30
                        ray=FRONT*cos(u)+UP*sin(u)
                        at=origin+ray*r
                        end=at+ray*(31 if n==2 else 17)
                        stroke(m,ring,at,at.lerp(end,.48),end,7.1 if n==2 else 4.7,
                               rim,sign if n==2 else 0xffdfa1,-ACROSS,bend=.87,n=6)
                        if n==2:
                            bezel(m,ring,at+ray*13-ACROSS*4,4.,3.,rim,dark,sign,n=8)
                elif unmaker:
                    crystal(m,ring,q-t*15,q+t*17-FRONT*17,13,dye,light)
                else:
                    loomcraft.point(m,ring,q+t*4,t,42 if j%2 else 24,9,dye,dark,rim,light)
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
        if style=='great':
            for j in range(3):
                k=a+UP*(31-j*12)
                m.sweep(shoulder,[k+FRONT*32,k,k-FRONT*48],[(26,5),(34,13),(25,13)],
                        rim if j==1 else dye,8,1)
        for j in range(0 if style=='great' else 3):
            q=a+V((j*9,15*s,-j*9))
            m.sweep(shoulder,[q+FRONT*21,q+UP*19,q+V((27,7*s,16)),q+V((45,8*s,36))],
                    [(5,5),(13,15),(12,11),1],rim if j==1 else dye,13)
        loomcraft.bracer(m,shoulder,fore,hand,a,b,c,s,dye,dark,rim,light)
        for i in range(4):
            q=c+V((-19,s*(i-1.5)*9,-3))
            finger=m.pivot('Digit'+tag+str(i),q,hand)
            joint=q+V((-13,2*i,2))
            m.sweep(finger,[q,joint,q+V((-21,3*i,12)),q+V((-24,i*3,24))],
                    [6.5,6,4,.2],metal(rim),13,5)
            m.sweep(finger,[joint-FRONT*3,joint,joint+FRONT*3+UP],
                    [6.4,7.4,6.8],metal(rim,.5),13,2)
        if s<0:
            m.pivot('Channel',c,hand)
            ball=c+V((-19,0,29))
            focus=m.pivot('Gem',ball,hand)
            m.oval(focus,ball,(14,13,14),gleam(light,.9),n=26)
            bezel(m,focus,ball-ACROSS*8,14.7,10,rim,dark,light,n=14)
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
            if source:
                b=q+V((21,11*s,24-35*t))
                c=b+V((31,7*s,18-37*t))
                d=c+V((27,6*s,21-41*t))
            if style=='great':
                b=q+V((33,14*s,33-47*t))
                c=b+V((47,6*s,0))
                d=c+V((6,8*s,57-125*t))
            if style=='shorn':
                b=q+V((44,17*s,45-38*t))
                c=b+V((38+15*(s<0),19*s,-25-18*t))
                d=c+V((39-21*t,21*s,61-132*t+(27 if s>0 else -18)))
            hinge=m.bone('Quill'+tag+str(i),q,b,sternum)
            outer=m.bone('Nib'+tag+str(i),b,c,hinge)
            shade=dark if i%2 else dye
            strand=DYES[i][3] if source else light
            m.sweep(hinge,[q,b],[11,7],rim,14)
            m.oval(outer,b,(10,11,11),shade)
            m.oval(outer,b+aw*7,(6,6,6),strand)
            if style=='shorn':
                for k in range(3):
                    shift=UP*(11*k-11)
                    m.sweep(outer,[b,c+shift,d+shift*2-UP*(i%2*17)+FRONT*(15*k)],
                            [8,6,.17],(rim,light,dye)[k],11,5)
                continue
            if style=='great':
                m.sweep(outer,[b,c,d],[12,13,4],metal(rim,.8),10,1)
                m.sweep(outer,[b+aw*11,c+aw*13,d+aw*5],[4,6,.1],light,7,1)
                loomcraft.point(m,outer,c,d-c,(d-c).length,13.,dye,dark,rim,light)
                bezel(m,outer,c+aw*13,9.,5.,rim,dark,light,s,n=10)
                continue
            loomcraft.pinion(m,outer,b,c,d,s,shade,dark,rim,strand)
            if architect:
                m.horn(outer,c+V((-8,0,7)),d+UP*21,d+V((19,0,36)),7,rim)
    if style in ('world','robe'):
        spool(m,sternum,p+V((45,0,33)),UP,29,66,colors)


def builder(m,kind):
    m.substrate = 'Bronze'
    for enamel, ink, trim, stone in DYES:
        m.materials.update({enamel:'Steel', ink:'Iron', trim:m.material(trim, 'Crystal'), stone:'Rune'})
    index,style=ARCH[kind]
    if style in ('clock','heart','torn','oculus','star','north'):
        orrery(m,DYES[index],style)
    else:
        sovereign(m,DYES[index],style)
