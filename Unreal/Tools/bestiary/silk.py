"""The six sources of the Loom. A walking spinner throws a threaded
needle. An unmaker pulls a knot out of its own body before snapping it
back. The later architects build whole constellations around their hands."""
from .skin import *
from .elders import crystal
from .spirits import arc, NIGHT, PEARL, OPAL, BRONZE, AMBER, AZURE, LILAC, JADE

# Thread, backing, spool and the hot edge. The resource order matches the
# original nodes Ember, Reflection, Void, Memory, Silence and Resonance.
DYES=[
    (0xd94321,0x41132f,GOLD,(0xff792c,.75,0,1.34)),
    (0x4b91ba,0x1e2149,PEARL,AZURE),
    (0x4c326f,0x17112f,OPAL,LILAC),
    (0x9d325c,0x2c163b,GOLD,(0xff8591,.82,0,1.12)),
    (0x17626a,0x101e39,STEEL,JADE),
    (0x8156be,0x292151,GOLD,AMBER),
]

SPINDLES={
    'threader':(0,'needle'),
    'spinner':(1,'harvest'),
    'weaver':(5,'harvest'),
    'bobbin':(3,'drum'),
    'shuttle':(4,'barge'),
    'master':(1,'barge'),
    'phantom':(2,'barge'),
    'eternal':(0,'spire'),
    'canyon':(0,'harvest'),
    'pool':(4,'spire'),
    'tunnel':(2,'harvest'),
    'storm':(1,'needle'),
    'primal':(4,'drum'),
    'razor':(3,'shears'),
    'seeker':(2,'needle'),
    'fate':(5,'shears'),
    'final':(5,'barge'),
    'wake':(1,'shears'),
}


def spool(m,key,base,axis,r,h,palette):
    hue,shade,rim,light=palette
    u=lambda dist:base+axis*h*dist
    m.sweep(key,[u(-.97),u(.97)],[r,r],shade,24,1,FRONT)
    for i in range(11):
        a=-.84+i*.15
        m.sweep(key,[u(a),u(a+.18)],[r*1.03,r*1.04],hue if i%4 else light,22,1,FRONT)
    for s,_ in SIDES:
        m.sweep(key,[u(s*.87),u(s*.98),u(s*1.07)],[r*1.29,r*1.31,r*1.12],rim,20,2,FRONT)
        m.sweep(key,[u(s*1.07),u(s*1.12)],[r*.84,r*.81],shade,19,1,FRONT)
        m.oval(key,u(s*1.11),(r*.55,)*3,light,n=15)
    for j in range(3):
        path=[]
        for i in range(26):
            t=i/25
            a=tau*(2*t+j/3)
            path.append(u(t*1.7-.85)+(FRONT*cos(a)+axis.cross(FRONT)*sin(a))*r*1.055)
        m.sweep(key,path,[1.6]*len(path),rim if j==0 else light,7,1)


def spinner(m,kind):
    index,style=SPINDLES[kind]
    hue,dark,rim,light=colors=DYES[index]
    ship=style=='barge'
    wheel=style in ('drum','spire')
    blade=style=='shears'
    height=91 if ship else 76
    center=V((0,0,height))
    root=m.bone('Body',center,center+UP*41,'Root')
    head=center+V((-51,0,24 if not ship else 7))
    bow=m.bone('Head',head,head+FRONT*47,root)
    m.pivot('Heddle',center+UP*6,root)
    if wheel:
        m.pivot('Axle',center,root)
    reel=m.pivot('Spool',center+UP*12,root)
    spool(m,reel,center+UP*12,ACROSS if wheel else UP,44 if wheel else 37,34 if wheel else 46,colors)
    if style=='spire':
        for i in range(3):
            p=center+V((i*31-31,0,103+21*(i%2)))
            tower=m.pivot('Tower'+str(i),p,root)
            spool(m,tower,p,UP,15,32,DYES[(index+i)%6])
            m.horn(tower,p+UP*25,p+UP*53,p+UP*79+FRONT*13,9,rim)
    if ship:
        m.pivot('Skiff',center,root)
        m.sweep(root,[center+FRONT*97,center+FRONT*46,center,center-FRONT*67,center-FRONT*131],
                [(8,4),(49,19),(57,23),(39,17),1],dark,24,4)
        for s,tag in SIDES:
            a=center+ACROSS*s*36
            m.sweep(root,[center+FRONT*102,a+FRONT*67,a+ACROSS*s*19,a-FRONT*76,center-FRONT*130],
                    [(2,1),(4,13),(8,23),(5,16),(2,3)],rim,12)
            for j in range(4):
                b=a+V((j*23,s*8,0))
                end=b+V((84-j*10,53*s,63-j*29))
                fin=m.bone('Sail'+str(j)+tag,b,end)
                m.blade(fin,b,b+V((51,s*21,24)),end,22,hue if j%2 else rim,light,ACROSS*s)
    else:
        for s,side in SIDES:
            for j in range(2):
                a=center+V((j*65-33,s*32,-2))
                b=center+V((j*113-53,s*68,1+9*j))
                c=V((j*92+s*13-40,73*s,11))
                name='Beam'+str(j)+side
                thigh=m.bone(name,a,b,root)
                shin=m.bone(name+'Shin',b,c,thigh)
                foot=m.bone(name+'Foot',c,c+FRONT*21,shin)
                m.sweep(thigh,[a,a.lerp(b,.6),b],[14,19,12],dark,14)
                m.oval(shin,b,(17,17,19),rim,n=18)
                m.oval(shin,b+ACROSS*s*11,(14,12,14),hue)
                m.oval(shin,b+ACROSS*s*18,(8,7,8),light,n=14)
                m.sweep(shin,[b,b.lerp(c,.44)+FRONT*13,c],[(9,12),(15,23),(7,9)],hue,16)
                m.sweep(shin,[b+ACROSS*s*13,b.lerp(c,.44)+V((-14,15*s,0)),c+ACROSS*7*s],
                        [6,9,5],rim,12)
                m.horn(shin,b,b+V((11,19*s,17)),b+V((31,14*s,44)),12,rim)
                m.sweep(foot,[c+UP*4,c+V((-11,0,2)),c+V((-26,0,-9))],[8,12,3],dark,13)
                m.horn(foot,c,c+V((-16,s*6,1)),c+V((-31,s*6,-8)),6,rim)
    # A bird-beaked helm, the eye of the needle, and its guide.
    m.sweep(bow,[head-FRONT*24,head,head+FRONT*26,head+FRONT*43],
            [(21,17),(38,37),(28,22),(10,3)],dark,23,4)
    m.oval(bow,head+UP*12,(34,36,26),hue,.52,22)
    yarn=m.pivot('Reed',head+V((-12,0,-6)),bow)
    a=head+V((-15,0,-8))
    b=head+V((-56,0,-8))
    c=head+V((-94,0,-11))
    m.sweep(yarn,[a,b,c],[(8,17),(6,13),(1,.6)],rim,14,5)
    m.sweep(yarn,[a,b,c],[(9,6),(7,4),(.6,.5)],light,11,4)
    m.pivot('Impact',c,yarn)
    for s,side in SIDES:
        m.eye(bow,head+V((-21,s*28,8)),s,light,.91,False)
        m.sweep(bow,[head+V((-39,16*s,9)),head+V((-7,35*s,23)),head+V((16,s*20,52))],
                [5,8,1],rim,14)
        d=head+V((9,s*23,21))
        m.horn(bow,d,d+V((14,16*s,31)),d+V((-17,31*s,54)),11,rim)
        if blade:
            claw=m.pivot('Shear'+side,b+V((22,s*14,7)),yarn)
            m.sweep(claw,[a+ACROSS*s*16,b+V((0,s*37,4)),c+ACROSS*6*s],
                    [(12,7),(6,22),.6],PEARL,15,5)
            m.sweep(claw,[a+ACROSS*s*23,b+V((0,s*41,3)),c+ACROSS*6*s],[4,6,.4],hue,10,4)
        if style=='harvest':
            scroll=m.pivot('Fork'+side,center+V((0,s*28,33)),root)
            arc(m,scroll,center+V((7,s*33,57)),FRONT*51,UP*56,.49,5.8,11,3,rim,24)
            for j in range(3):
                b2=center+V((j*22-22,s*35,118))
                crystal(m,scroll,b2-UP*9,b2+UP*(28-j*8),8,rim,light)
        # Warp stripes flex against the weft during recoil.
        for j in range(4):
            a2=center+V((12,s*(28+4*j),35-12*j))
            b2=a2+V((56,19*s,48-j*12))
            c2=b2+V((55,s*4,14-j*9))
            d2=c2+V((34,s*3,-18-j*3))
            link=m.bone('Tail'+str(j)+side,a2,b2,root)
            tip=m.bone('Tassel'+str(j)+side,b2,c2,link)
            m.sweep([link,link,tip,tip],[a2,b2,c2,d2],[(4,7),(4,9),(3,5),.4],hue if j%2 else light,11,6)
            m.sweep([link,link,tip,tip],[a2+UP*6,b2+UP*9,c2+UP*5,d2],[2,2,1,.2],rim,7,5)
