"""Vortices, celestial watchers and the scar's many lost voices."""
from .skin import *
from .elders import crystal

LILAC=(0xc494ff,.68,.02,1.51)
INDIGO=(0x6057ff,.7,0,.43)
AZURE=(0x60d9ff,.65,0,1.32)
JADE=(0x6bffcb,.68,.02,1.46)
AMBER=(0xffdb56,.72,0,1.21)
ASH=(0x773833,.69,.14,.05)
NIGHT=(0x1c1432,.75,.07,.025)
PEARL=(0xd2e2ff,.66,.18,.1)
OPAL=(0xd28bbb,.63,.3,0.)
VIOLET=(0x6e4483,.62,.27,0.)
BRONZE=(0xb07643,.55,.41,0.)

TORNADOES={
    'fire':(0x822033,0xe64c16,0xffb737,FIRE,ASH),
    'wind':(0x20677d,0x5ec0b6,0xa8f9d9,JADE,PEARL),
    'prism':(0x372761,0x8156bb,0xeb8bff,LILAC,STEEL),
    'djinn':(0x183060,0x365daa,0x62ccff,AMBER,GOLD),
    'storm':(0x272046,0x4f4a9e,0x866eea,AZURE,STEEL),
    'tempest':(0x182b52,0x3165ae,0x43c4e6,ICE,GOLD),
    'pyre':(0x291830,0x5a2947,0xd85333,FIRE,BRONZE),
    'night':(0x191129,0x382253,0x62417c,LILAC,VIOLET),
    'phantom':(0x13233f,0x3e407b,0x6a9eb5,JADE,PEARL),
    'dissonant':(0x211539,0x8b335e,0xd96872,AMBER,OPAL),
    'muted':(0x141631,0x314575,0x63b0ae,AZURE,STEEL),
    'time':(0x3a2551,0x714890,0xe77899,AMBER,GOLD),
}


def arc(m,bone,center,x,y,begin,end,r0,r1,paint,n=20):
    path=[center+x*cos(begin+(end-begin)*i/n)+y*sin(begin+(end-begin)*i/n) for i in range(n+1)]
    m.sweep(bone,path,[r0+(r1-r0)*j/n for j in range(n+1)],paint,10,2)


def storm(m,kind):
    dark,body,edge,glow,trim=TORNADOES[kind]
    regal=kind in ('djinn','wind','time','tempest','prism')
    airy=kind in ('wind','tempest')
    prism=kind=='prism'
    thunder=kind=='storm'
    shade=kind in ('night','phantom','dissonant','muted')
    p=V((4,0,99))
    chest=V((-10,0,136))
    root=m.bone('Body',p,chest,'Root')
    bow=m.bone('Vortex',chest,(-17,0,165),root)
    neck=V((-25,0,160))
    head=m.bone('Head',neck,neck+V((-4,0,36)),bow)
    # Helical bands rotate at different speeds, with a thinner trailing edge.
    for i in range(4):
        a=p+V((i*7,0,-23*i))
        spindle=m.pivot('Whirl'+str(i),a,root)
        wide=51-8*i
        if prism:
            # Thin stone teeth hang point-down, orbiting separately from the mantle.
            for j in range(5):
                u=(j+i*.43)*tau/5
                spoke=V((cos(u),sin(u),0))
                q=a+spoke*wide
                crystal(m,spindle,q+UP*11,q+spoke*9-UP*(29+j%2*13),
                        11-i,body if j%2 else dark,edge)
            arc(m,spindle,a,ACROSS*wide,FRONT*wide,0,tau,2,2,glow)
            continue
        if thunder:
            for j in range(3):
                u=(j+i*.38)*tau/3
                spoke=V((cos(u),sin(u),0))
                across=V((sin(u),-cos(u),0))
                q=a+spoke*wide
                m.sweep(spindle,[q+UP*11+across*24,q,q+across*9-UP*3,q-across*25-UP*29],
                        [3,7,5,.3],glow if j==0 else edge,7,1)
            arc(m,spindle,a,ACROSS*wide,FRONT*wide,-.8,3.7,11-i*2,.3,body)
            continue
        for j in range(1 if airy else 3):
            band=[]
            for k in range(16):
                t=k/15
                u=(j/3.+t*.74)*tau
                r=wide*(1.22 if airy else 1)-17*t
                band.append(a+V((r*cos(u),r*sin(u),14-43*t)))
            m.sweep(spindle,band,[.6+(7 if airy else 15)*(1-k/16)**.65 for k in range(16)],
                    (body,edge,dark)[(j+i)%3],11,2)
            m.sweep(spindle,[v+UP*8 for v in band],[.2+3.2*(1-k/16) for k in range(16)],glow,7,1)
        if regal and not airy:
            arc(m,spindle,a,ACROSS*wide,FRONT*wide,-1,3.9,5,1,trim)

    m.sweep([root,root,bow,bow,bow],[(10,0,67),p,chest,neck,neck+UP*14],
            [18,31,(47,33),(41,32),20],body,24)
    if regal or shade:
        m.sweep(root,[p-UP*15,p-UP*4,p+UP*5],[35,35,36],trim,22)
        for j in range(-3,4):
            a=tau*j/12
            m.oval(root,p+V((-36*cos(a),36*sin(a),-4)),(4,6,8),glow,.13*j,n=14)
    m.oval(head,neck+UP*23,(29,28,31),dark if shade else body,.36,22)
    m.oval(head,neck+V((-19,0,17)),(16,23,19),NIGHT,.2,18)
    if kind=='djinn':
        for j in range(3):
            q=neck+V((1,0,37+j*9))
            m.oval(head,q,(39-5*j,36-5*j,14),0x392c61,.19 if j!=1 else -.19,20)
            if j==1:
                arc(m,head,q,FRONT*34,ACROSS*35,0,tau,3,3,GOLD)
        m.oval(head,neck+V((-36,0,39)),(7,11,15),glow)
        m.sweep(head,[neck-FRONT*6+UP*57,neck+V((29,0,85)),neck+V((76,0,74)),neck+V((89,0,53))],
                [11,17,13,.2],dark,16)
    if kind=='dissonant':
        m.oval(head,neck+V((-29,0,8)),(10,17,25),edge,n=20)
        m.oval(head,neck+V((-34,0,8)),(11,15,22),NIGHT,n=20)
        for j in range(3):
            q=neck+V((-43-j*10,0,8))
            arc(m,head,q,ACROSS*(6+j*4),UP*(11+j*4),0,tau,1.4,1.4,glow)
    else:
        m.sweep(head,[neck+V((-23,0,12)),neck+V((-38,0,-9)),neck+V((-17,0,-44))],
                [17,11,.2],dark,17)
    if kind in ('night','pyre'):
        m.sweep(head,[neck-UP*10,neck+UP*18,neck+UP*53,neck+V((57,0,61))],
                [29,39,29,1],dark,21)
    for s,side in SIDES:
        a=neck+V((-24,s*16,24))
        m.eye(head,a,s,glow,.91,False)
        m.sweep(head,[a+V((-12,-6*s,2)),a+V((0,7*s,9)),a+V((24,10*s,17))],[4,8,4],trim,11)
        if airy:
            # Streamers join at a single narrow brow. Leave open sky above the head.
            for j in range(2):
                base=neck+V((-17,17*s,37-11*j))
                m.sweep(head,[base,base+V((31,9*s,14)),base+V((72,7*s,4)),
                              base+V((127+j*17,13*s,37-j*15))],[8,14,9,.15],edge if j else trim,16,6)
        elif thunder:
            # Broken lightning diadem. Each fork has a gap at the metal ferrule.
            for j in range(2):
                base=neck+V((j*31-16,16*s,42-8*j))
                t=base+V((21*j-7,19*s,27))
                m.sweep(head,[base,t],[13,9],trim,8,1)
                m.sweep(head,[t+UP*7,t+V((21,s*8,26)),t+V((4,s*11,21)),
                              t+V((36*j-11,s*19,59))],[7,9,6,.3],glow,7,1)
        elif kind!='djinn':
            for j in range(3):
                base=neck+V((j*12-17,17*s,41-j*6))
                end=base+V((18+j*13,s*13,46-j*4))
                if kind=='prism':
                    crystal(m,head,base,end,12,edge,glow)
                else:
                    m.sweep(head,[base,base+V((3,7*s,19)),end, end+V((-3,s*6,16))],
                            [13,10,6,.2],body if j==1 else trim,12)
        for j in range(1 if airy else 3):
            a=neck+V((-22+9*j,s*18,15))
            m.horn(head,a,a+V((16,9*s,-11)),a+V((4,s*7,-35-j*4)),6,body if j%2 else edge)
        # The two open hands shape a bolt as the vortex leans into the cast.
        a=chest+V((0,s*44,7))
        b=a+V((11,s*19,-41))
        c=b+V((-63,s*5,6))
        arm=m.bone('Gust'+side,a,b,bow)
        elbow=m.bone('Brace'+side,b,c,arm)
        hand=m.bone('Palm'+side,c,c+FRONT*32,elbow)
        m.sweep([arm,arm,elbow,elbow],[a,a.lerp(b,.67),b,c],[23,18,18,15],body,18)
        m.sweep(elbow,[b,b.lerp(c,.46),c],[18,23,21],trim,18)
        for j in (.16,.74,.91):
            m.sweep(elbow,[b.lerp(c,j-.04),b.lerp(c,j+.06)],[24,24],glow if j<.9 else edge,18)
        m.oval(arm,a,(27,25,23),dark,n=18)
        for j in range(0 if airy or thunder else 5):
            q=a+V((8*j-19,s*(17-j),10))
            r=q+V((36+j*4,s*7,39-j*9))
            if kind=='prism':
                crystal(m,arm,q,r,11,edge,glow)
            else:
                m.sweep(arm,[q,q+V((14,s*4,21)),r,r+V((24,0,31-j*9))],
                        [13,9,5,.2],(body,edge,glow,dark,body)[j],13)
        m.oval(hand,c+V((-8,0,0)),(23,19,17),body,n=18)
        for j in range(-1,3):
            q=c+V((-11,(j-.5)*9,7 if j<1 else -4))
            r=q+V((-22,j*5,-2))
            digit=m.pivot('Claw'+str(j+1)+side,q,hand)
            m.sweep(digit,[q,r,r+V((-14,j,11))],[7.5,6,.5],body if j%2 else edge,12)
            m.horn(digit,r,r+V((-11,j*2,8)),r+V((-17,j,21)),5,trim)
        if s<0:
            m.pivot('Channel',c,hand)
            gem=m.pivot('Gem',c+V((-24,0,25)),hand)
            m.oval(gem,c+V((-24,0,25)),(13,14,13),glow,n=18)
            m.pivot('Impact',c+V((-24,0,25)),gem)
        for j in range(4):
            q=chest+V((7-j*4,s*24,j*3))
            r=q+V((91+j*7,s*37,-19+j*17))
            brush=m.pivot('Smoke'+str(j)+side,q,bow)
            if prism:
                crystal(m,brush,q,q+V((112-j*13,46*s,-50+52*j)),19-j,body if j%2 else dark,edge)
                continue
            if airy:
                m.sweep(brush,[q,q+V((45,17*s,9)),r+V((15,s*4,-18)),r+V((79-j*8,s*9,j*16-57))],
                        [6,11,6,.1],(body,edge,trim,glow)[j],14,5)
                continue
            if thunder:
                t=q+V((65,29*s,-48+j*31))
                m.sweep(brush,[q,t,t+V((-16,s*3,19)),t+V((59,s*18,-6+j*21))],
                        [6,13,8,.1],edge if j%2 else glow,9,1)
                continue
            m.sweep(brush,[q,q+V((34,s*17,j*7)),r,r+V((26,s*4,j*11-9))],
                    [15,14,8,.1],(dark,body,edge,glow)[j],13)
