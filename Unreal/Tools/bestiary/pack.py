"""The woodland, mountain and frozen hunting parties. Hand-placed tufts
follow the direction of the shoulder, jaw and haunch, including in a leap."""
from .skin import *
from .wild import jaw
from .pelt import hound, ruff, elbows, brush, snout, mammoth, cleats, ash_lizard
from .bloom import satin, tint, quill
from .gouache import stroke, fluted, glass_eye

# Coat, mane, ventral fur, exposed skin, eyes. Streaks are painted into
# the silhouette, without a specular overlay on the fur.
PELLS = {
    'beast':(0x57453d,0x2c1e2c,0xbc713f,0x252339,SUN),
    'fiend':(0x7e293b,0x2d1c39,0xe9ac61,0x341937,FIRE),
    'hunter':(0x723536,0x37193a,0xff8a37,0x302334,FIRE),
    'border':(0x25315f,0x171632,0x6597db,0x242347,ICE),
    'tooth':(0x493353,0x1a1634,0xd5c7c7,0x301836,FIRE),
    'herd':(0x503454,0x1b132a,0x967f99,0x321e44,(0xb277ef,.74,0,1.32)),
    'muted':(0x244368,0x111732,0x61929c,0x13243d,ICE),
    'ripple':(0x277a7a,0x25214b,0xe6d0bc,0x1a2941,ICE),
    'loom':(0x713875,0x22234c,0xf6b444,0x142034,SUN),
    'darkloom':(0x38265d,0x22182b,0x6d7fcb,0x1b1734,ICE),
    'entropy':(0x941546,0x371238,0xe9594a,0x281538,FIRE),
    'heart':(0x425179,0x281a45,0xe5a15f,0x252049,ICE),
    'wolf':(0x4b6378,0x182741,0xadbdba,0x29364a,SUN),
    'alpha':(0x283549,0x151932,0xbac6cf,0x50323e,FIRE),
    'frost':(0x8aa7bb,0x324d6b,0xe0ebe0,0x273147,ICE),
    'hound':(0x622532,0x2c192b,0xe35921,0x1a1627,FIRE),
    'jackal':(0x258497,0x1e2a56,0x85fbd3,0x1f2742,ICE),
    'lynx':(0xc56928,0x4f2630,0xffdf97,0x422233,SUN),
    'bear':(0x693935,0x321d2c,0xc89969,0x30202e,SUN),
    'ram':(0x8f6754,0x3b2a34,0xeec986,0x2b2330,SUN),
    'goat':(0xbca78a,0x584c54,0xf9edbe,0x422b32,SUN),
    'moose':(0x66352c,0x351b2a,0xd69154,0x241924,SUN),
    'mammoth':(0x513247,0x311f39,0xb66c4c,0x302139,ICE),
    'pegasus':(0xa7cadd,0x3461a3,0xfff0be,0x455885,ICE),
    'manticore':(0xac4226,0x551628,0xf99b38,0x351e31,FIRE),
    'griffin':(0xb56223,0x4a3232,0xffe29b,0x3e2744,SUN),
    'salamander':(0xbf3120,0x43202c,0xffbd43,0x35152b,FIRE),
    'ravager':(0x69334c,0x361e45,0xeb754e,0x261d35,FIRE)
}


def legs(m,body,coat,mane,trim,skin,heavy,hoof,scale=1.,squat=False,giant=False):
    for s,side in SIDES:
        for front in (True,False):
            key=('Front' if front else 'Hind')+side
            x=-47 if front else 60
            z=(97 if heavy else 88)*scale
            w=(39 if heavy else 26)*s
            if squat:w*=1.4
            a=V((x,w*.81,z))
            b=V((x+(14 if front else -23),w*(1.75 if squat else 1.08),z*.615))
            c=V((x+(3+(8 if front else -12)*s if front else 19-9*s),w*(1.72 if squat else 1.07),18 if heavy else 14))
            u=V((x+(2 if front else 24),c.y,c.z+(b.z-c.z)*.47))
            root=m.bone(key,a,b,body if front else 'Body')
            shin=m.bone(key+'Shin',b,c,root)
            foot=m.bone(key+'Foot',c,c+FRONT*24,shin)
            if giant:
                m.sweep([root,root,shin,shin,foot],[a,a.lerp(b,.55),b,b.lerp(c,.65),c],
                        [36,35,27,23,22],coat,22,6)
                for j in (-1,0,1):
                    t=a+V((-17*j,22*s,-14))
                    m.horn(root,t,t+V((0,12*s,-22)),t+V((11,5*s,-50+7*j)),14,mane)
                m.sweep(foot,[c+UP*12,c,c-UP*15],[22,27,28],mane,24,4)
                for j in (-1,0,1):
                    m.oval(foot,c+V((-22+5*abs(j),j*12,-9)),(8,8,8),0xc59d76,-.08)
                continue
            r=1.32 if heavy else .86 if hoof else 1.
            m.sweep(root,[a+UP*12,a,a.lerp(b,.59)+FRONT*6,b],
                    [14*r,23*r,22*r,14*r],coat,18,5)
            m.sweep([root,shin,shin,foot],[b+UP*10,b,u,c],
                    [14*r,16*r,12*r,9.3*r],mane,16,4)
            if not squat:
                elbows(m,root,shin,a,b,c,r,s,front,coat,mane,trim,hoof)
            if hoof:
                m.sweep(foot,[c+UP*12,c+UP*4,c+V((-2,0,-3))],[10.3,11,11.7],mane,16)
                m.sweep(foot,[c+UP*4,c-UP*2],[12.1,13.7],trim,17)
                cleats(m,foot,c,skin,coat)
            else:
                m.oval(foot,c+V((-8,0,-3)),(20*r,14*r,10*r),coat,.2,18)
                for i in (-1,0,1):
                    end=c+V((-(22-3*abs(i))*r,i*8*r,7-c.z))
                    m.oval(foot,end,(11*r,6.4*r,7*r),mane,.05,14)
                    m.horn(foot,end+UP*3,end+FRONT*10,end+FRONT*16-UP*6,3.8*r,IVORY)

def tail(m,kind,h,coat,trim,mane):
    p=[h,h+V((33,0,0)),h+V((53,0,-19)),h+V((74,0,-34)),h+V((104,0,-23)),h+V((116,0,-4))]
    r=[11,15,19,17,10,.25]
    if kind=='manticore':
        p=[h,h+V((54,0,7)),h+V((94,0,54)),h+V((85,0,109)),h+V((44,0,131)),h+V((7,0,106))]
        r=[12,15,13,11,9,6]
    if kind=='salamander':
        p=[h,h+V((32,0,-10)),h+V((59,0,-21)),h+V((113,-18,-32)),h+V((137,-37,-22)),h+V((160,-45,7))]
        r=[23,21,16,12,7,1]
    if kind in ('bear','ram','goat','lynx','moose','mammoth'):
        p=[h,h+V((18,0,-3)),h+V((29,0,-14)),h+V((34,0,-28))]
        r=[9,11,9,2]
    keys=[]
    for i,(a,b) in enumerate(zip(p,p[1:])):
        bone=m.bone('Brush'+str(i),a,b,keys[-1] if keys else 'Body')
        keys.append(bone)
        if kind in ('manticore','salamander'):
            m.oval(bone,a,(r[i]+3,)*3,mane,n=14)
            m.horn(bone,a,a+UP*r[i],a+UP*r[i]*1.75-FRONT*8,7,FIRE)
    m.sweep(keys+[keys[-1]],p,r,mane if kind!='salamander' else coat,18,5)
    if kind not in ('salamander','manticore','mammoth'):
        brush(m,keys,p,r,coat,trim,mane)
    if kind=='manticore':
        m.pivot('Stinger',p[-1],keys[-1])
        m.oval('Stinger',p[-1],(23,18,20),coat)
        m.horn('Stinger',p[-1],p[-1]+V((-30,0,-9)),p[-1]+V((-45,0,-36)),14,IVORY)
    else:
        m.horn(keys[-1],p[-2],p[-2].lerp(p[-1],.64),p[-1]+(p[-1]-p[-2])*.33,r[-2]+1,trim)


def headpiece(m,kind,h,coat,mane,trim,skin,light):
    head='Head'
    if kind=='mammoth':
        m.pivot(head,h,'Neck')
        m.oval(head,h+V((-18,0,2)),(52,49,58),coat,.07,28)
        for s,side in SIDES:
            glass_eye(m,head,h+V((-42,s*39,3)),s,light,.97,slit=False)
            m.sweep(head,[h+V((-59,33*s,5)),h+V((-42,42*s,13)),h+V((-21,43*s,21))],
                    [3,9,12],mane,16)
            m.horn(head,h+V((-27,s*24,43)),h+V((-49,30*s,41)),h+V((-64,31*s,13)),18,mane)
            b=m.pivot('Ear'+side,h+V((0,s*29,24)),head)
            m.oval(b,h+V((4,50*s,-2)),(36,18,46),mane,-.47,22)
            m.oval(b,h+V((-4,63*s,2)),(22,9,33),trim,-.36,18)
            fluted(m,head,[h+V(p) for p in [(-43,s*28,-21),(-54,s*37,-49),(-84,47*s,-70),
                    (-126,s*55,-59),(-143,s*54,-37),(-146,s*49,-9)]],[14,14,12,9,5,.3],0xc48d5e,IVORY,n=21,steps=6,rings=4)
            m.sweep(head,[h+V((-48,s*31,-28)),h+V((-52,s*36,-42))],[16,17],GOLD)
        trunk=[h+V(p) for p in [(-46,0,7),(-67,0,-13),(-79,0,-53),(-89,0,-102),(-118,0,-134),(-154,0,-131),(-165,0,-106)]]
        chain=[]
        for i,(a,b) in enumerate(zip(trunk,trunk[1:])):
            bone=m.bone(f'Trunk{i}',a,b,chain[-1] if chain else head)
            chain.append(bone)
            m.oval(bone,a,(24-i*2,25-i*2,10),mane if i%2 else trim,.0,17)
            for k in range(2):
                root=V(a).lerp(V(b),(k+1)/3)
                scale=23-i*2-k*.7
                m.sweep(bone,[root,root.lerp(b,.12)],[scale+.4,scale],0x995451 if i%2 else 0x86434b,19,1)
        m.sweep(chain+[chain[-1]],trunk,[24,23,19,16,14,11,10],0x76394a,20,6)
        m.pivot('Impact',h+V((-143,-54,-37)),head)
        mammoth(m,h,mane,trim,coat)
        return
    hoof=kind in ('goat','ram','moose','pegasus')
    if hoof:
        m.pivot(head,h,'Neck')
        m.sweep(head,[h+V(p) for p in [(19,0,-5),(-10,0,3),(-32,0,-5),(-53,0,-23),(-66,0,-32)]],
                [(15,18),(28,34),(26,28),(21,16),(18,14)],coat,20,5)
        m.oval(head,h+V((-64,0,-31)),(18,23,16),skin,.48,20)
        m.horn(head,h+V((-13,0,-13)),h+V((0,0,-47)),h+V((17,0,-66)),17,mane)
        for s,side in SIDES:
            snout(m,h,s,skin,mane,coat,trim)
            glass_eye(m,head,h+V((-31,23*s,5)),s,light,.85,slit=False)
            m.sweep(head,[h+V((-47,s*16,3)),h+V((-28,s*25,14)),h+V((3,s*17,28))],[2,7,13],mane)
            e=m.pivot("Ear"+side,h+V((4,17*s,17)),head)
            m.horn(e,h+V((0,s*14,14)),h+V((15,s*31,29)),h+V((24,s*42,44)),10,coat)
            if kind=='ram':
                points=[h+V(v) for v in [(-22,16*s,18),(-20,29*s,43),(15,39*s,57),(43,41*s,35),
                        (39,44*s,-8),(5,46*s,-18),(-10,46*s,4),(6,47*s,22)]]
                fluted(m,head,points,[15,18,18,16,13,10,6,.4],0x844733,IVORY,n=21,steps=11,rings=16)
            elif kind=='goat':
                fluted(m,head,[h+V((-11,16*s,24)),h+V((4,26*s,65)),h+V((51,28*s,87))],
                       [13,8,.35],0x684042,IVORY,n=17,steps=15,rings=8)
            elif kind=='moose':
                a=h+V((0,15*s,19))
                b=a+V((37,38*s,43))
                fluted(m,head,[a,b,a+V((100,74*s,57))],[12,18,5],0x814036,0xf4b75d,
                       n=17,steps=9,rings=5)
                for i in range(5):
                    x=-26+i*25
                    base=b+V((x*.77,x*s*.39,x*.21))
                    fluted(m,head,[base-UP*6,base+V((x*.76-21,16*s,29)),base+V((x*.71-36,25*s,45))],
                           [12,7,.4],0xb96e44,IVORY,n=14,steps=5,rings=3)
            else:
                for i in range(5):
                    m.horn(head,h+V((-22+i*9,6*s,20)),h+V((5+i*13,s*13,49-i*5)),
                           h+V((39+i*16,s*18,38-i*8)),11,mane)
        m.pivot('Impact',h+V((-65,0,-22)),head)
        return
    short=kind in ('lynx','bear','manticore')
    if kind=='salamander':
        head,chin=jaw(m,'Neck',h,coat,trim,light,snout=1.17)
    else:
        head,chin=hound(m,h,coat,mane,trim,skin,light,short,kind=='bear')
        for s,side in SIDES:
            a=h+V((1,s*19,19))
            e=m.pivot('Ear'+side,a,head)
            if kind=='bear':
                m.oval(e,a+V((9,s*6,14)),(13,10,13),mane,n=18)
                m.oval(e,a+V((7,s*12,14)),(8,7,8),trim)
            else:
                p=a+V((12,s*6,24))
                end=a+V((13 if kind=='lynx' else 26,11*s,47))
                m.sweep(e,[a,p,end],[(13,20),(10,14),.4],mane,18,5)
                stroke(m,e,a+V((-11,s*11,1)),p+V((-7,s*13,4)),end+V((-2,s,-5)),10,
                       tint(mane,0xaa5345,.66),trim,ACROSS*s,bend=.72)
                stroke(m,e,a+V((-14,s*7,3)),p+V((-14,s*8,4)),end,6,coat,trim,
                       ACROSS*s,bend=.58)
                if kind=='lynx':m.horn(e,end-UP*11,end,end+V((8,4*s,20)),4,INK)
            for i in range(3):
                a=h+V((-17,23*s,10-10*i))
                stroke(m,head,a,a+V((16,19*s,-6)),a+V((38-4*i,11*s,9-i*10)),
                       13,trim if i>0 else mane,tint(trim,IVORY,.25),ACROSS*s,bend=.8,n=8)
            if kind in ('hound','jackal','manticore','ravager'):
                fluted(m,head,[h+V((0,s*27,12)),h+V((24,s*48,34)),h+V((80,s*32,56))],
                       [13,9,.39],skin,light if kind=='jackal' else IVORY,n=16,steps=6,rings=8)
            if kind=='griffin':
                m.horn(head,h+V((-51,0,6)),h+V((-75,0,6)),h+V((-85,0,-19)),19,0xfda535,16)


def animal(m,kind):
    coat,mane,trim,skin,light=PELLS[kind]
    heavy=kind in ('bear','mammoth','ravager','beast','tooth','herd','darkloom','heart','entropy')
    hoof=kind in ('goat','ram','moose','pegasus')
    squat=kind=='salamander'
    m.substrate = 'Skin' if squat else 'Fur'
    m.materials.update({skin:'Skin', light:'Rune'})
    giant=kind=='mammoth'
    long=kind in ('moose','pegasus')
    scale=1.28 if giant else 1.22 if long else .56 if squat else .94 if kind=='lynx' else 1.
    height=(97 if heavy else 88)*scale
    root=V((54,0,height))
    spine=V((5,0,height+1))
    neck=V((-45,0,height+(-2 if squat else 16)))
    head=V((-79,0,height+(43 if giant else 62 if long else 32 if hoof else -3 if squat else 18)))
    m.bone('Body',root,spine,'Root')
    m.bone('Spine',spine,neck)
    m.bone('Neck',neck,head,'Spine')
    # Name markers are independent of camera scale and are also useful
    # attachment anchors while posing the animal in Blender.
    marker='Matriarch' if giant else 'Grazer' if hoof else 'Prowler' if kind=='lynx' else 'Lizard' if squat else 'Bruin' if heavy else 'Pack'
    m.pivot(marker,root+V((0,0,31)))
    f=1.4 if heavy else .82 if squat else 1.03 if hoof else 1.
    r=[(13*f,16*f),(36*f,40*f),(28*f,32*f),(39*f,47*f),(38*f,40*f),(27*f,26*f)]
    m.sweep(['Body','Body','Spine','Spine','Neck','Neck'],
            [root-FRONT*37,root,spine,neck-UP*12,neck.lerp(head,.39),head],r,coat,28,6)
    m.sweep(['Body','Spine','Spine','Neck'],[root-UP*24*f,spine-UP*26*f,neck-UP*38*f,head-UP*12*f],
            [13*f,(16*f,11*f),(23*f,19*f),14*f],trim,17)
    legs(m,'Spine',coat,mane,trim,skin,heavy,hoof,scale,squat,giant)
    headpiece(m,kind,head,coat,mane,trim,skin,light)
    tail(m,kind,root-FRONT*24+UP*14,coat,trim,mane)
    if squat:
        ash_lizard(m,coat,mane,trim)
    else:
        ruff(m,'Neck',neck+FRONT*16,34*f,26*f,trim if kind in ('ram','griffin') else mane,coat,f)
        # Silhouette follows the shoulder ridge. Offset the central locks
        # and overlap two short ranks to avoid a continuous straight crest.
        for i in range(9):
            x=-11+i*10
            z=33*f-i*.65-max(0,i-3)*3
            rise=(13,20,27,22,24,15,17,11,6)[i]
            if heavy or hoof:rise*=.54
            for s,_ in SIDES:
                a=neck+V((x+s*2,s*(6+4*(i%2)),z))
                b=a+V((9,s*(3+i%3),rise*.61))
                c=a+V((26+(i%3)*5,s*(6+i%2),rise-3*s))
                stroke(m,'Spine',a-UP*9,b+UP*6,c,14*f,coat if (i+s)%3==0 else mane,
                       tint(coat,trim,.31),ACROSS*s+UP*.37,bend=.85,n=7)
    if giant:
        for i in range(7):
            for s,_ in SIDES:
                p=V((i*18-46,s*(46-5*sin(i)),height-5))
                m.horn('Body' if i>3 else 'Spine',p,p+V((6,s*5,-29)),p+V((18,3*s,-63)),15,trim if i%2 else mane)
        m.sweep('Neck',[neck,neck.lerp(head,.32),neck.lerp(head,.66)],[59,60,51],0x27274b,28)
        m.sweep('Neck',[neck,neck.lerp(head,.18)],[60,61],GOLD,28)
    if kind in ('alpha','ravager','hound','jackal','salamander','frost','lynx','manticore'):
        for i in range(6):
            x=i*20-42
            for s,_ in SIDES:
                base=V((x,(32 if i<2 else 24)*s*f,height+16))
                b='Body' if i>2 else 'Spine'
                if kind=='lynx':
                    m.oval(b,base,(8,5,10),mane,.43)
                    m.oval(b,base+V((9,0,-14)),(4,6,5),mane,.2)
                else:
                    fluted(m,b,[base,base+V((9,s*6,25)),base+V((38,9*s,47-i*3))],[12,9,.36],
                           mane,trim if i%2 else light if kind in ('hound','jackal','salamander') else coat,
                           n=12,steps=4,rings=3)
                    m.sweep(b,[base,base+V((10,5*s,-12)),base+V((18,3*s,-28))],[3,5,1],light if i%2 else trim,9)
    if kind in ('pegasus','griffin','manticore'):
        from .flight import wings
        wings(m,'Spine',neck,kind=='manticore',mane,trim,coat,1.03)

    if kind in ('beast','fiend','hunter','border','tooth','herd','muted','ripple','loom','darkloom','entropy','heart'):
        # The pack shares a hunting gait but its armor is built from each
        # region's own material, from bone and cinder to bound threads.
        from .elders import crystal
        silk=kind in ('ripple','loom','darkloom','entropy','heart')
        if kind=='fiend':
            from .flight import wings
            wings(m,'Spine',neck,True,0x461932,0xf39746,0x24182c,.81)
        if kind in ('hunter','border','ripple','muted'):
            m.pivot('Stalk',spine)
        for s,side in SIDES:
            p=head+V((-17,24*s,19))
            if kind in ('beast','fiend','tooth','herd'):
                if kind in ('tooth','beast'):
                    a=head+V((-49,21*s,-15))
                    m.sweep('Chin',[a,a+V((-16,10*s,3)),a+V((-28,s*12,36)),a+V((-16,s*11,56))],
                            [10,9,5,.2],IVORY,13,4)
                if kind=='fiend':
                    for j in range(2):
                        a=p+V((12*j,0,-8*j))
                        m.sweep('Head',[a,a+V((4,12*s,42)),a+V((-28-21*j,14*s,61+6*j)),a+V((-31-j*25,16*s,85-j*8))],
                                [14,9,6,.1],mane if j else trim,15,5)
                        m.sweep('Head',[a+V((0,13*s,16)),a+V((1,21*s,42)),a+V((-34-18*j,20*s,62))],
                                [2,4,.2],light,11)
                elif kind=='beast':
                    for j in range(4):
                        a=p+V((25*j,4*s,j*2))
                        m.oval('Head',a,(21,18,20),STEEL,.31,20)
                        m.horn('Head',a,a+V((9,16*s,19)),a+V((37,19*s,38-j*5)),10,trim)
                else:
                    branch=[p,p+V((18,23*s,28)),p+V((58,19*s,69)),p+V((79,-1*s,93))]
                    m.sweep('Head',branch,[15,14,8,.2],trim if kind=='tooth' else 0x733f51,16)
                    if kind=='herd':
                        m.sweep('Head',[v+V((-5,s*3,4)) for v in branch],[11,9,5,.2],IVORY,14)
                if kind=='herd':
                    for j in range(3):
                        q=p+V((18+j*14,(23-j*2)*s,22+j*14))
                        m.horn('Head',q,q+V((-17,11*s,21)),q+V((-16,9*s,43)),8,0x733f51)
                        q+=V((-2,s*3,1))
                        m.horn('Head',q,q+V((-17,11*s,21)),q+V((-16,9*s,43)),5,IVORY)
            elif silk:
                m.sweep('Head',[p+V((-26,0,-2)),p,p+V((19,11*s,26)),p+V((56,s*11,51))],
                        [4,9,11,1],GOLD,13)
                m.oval('Head',p+V((9,s*11,24)),(7,5,11),light)
            else:
                for i in range(3):
                    b=p+V((7*i,7*s,-i*8))
                    crystal(m,'Head',b,b+V((39+12*i,s*11,48-i*14)),10,mane,light)
            for i in range(6):
                b='Body' if i>=3 else 'Spine'
                q=V((-46+i*21,(38-i*2)*s*f,height+19-2*i))
                if silk:
                    t=m.pivot('Filament'+str(i)+side,q,b)
                    m.sweep(t,[q,q+UP*31,q+V((29,9*s,53)),q+V((95+7*i,14*s,27-i*9))],
                            [5,4,2,.1],trim if i%2 else light,10,5)
                    m.oval(b,q,(11,7,19),GOLD,.3,14)
                elif kind in ('hunter','border','muted'):
                    crystal(m,b,q,q+V((31+i*3,s*6,42-i*4)),12,coat,light)
                else:
                    m.horn(b,q,q+V((12,16*s,18)),q+V((39,13*s,24-i*3)),11,IVORY if i%2 else trim)
                m.sweep(b,[q+UP*7,q+V((-8,s*6,-5)),q+V((2,s*2,-28)),q+V((17,-8*s,-41))],
                        [2,4,4,.2],trim if i%2 else light,10)
            for j in range(2):
                q=V((-57+24*j,44*s*f,height-7))
                m.oval('Spine',q,(23,11,25),GOLD if silk else mane,.04,18)
                m.horn('Spine',q,q+V((-8,s*11,21)),q+V((11,s*19,49)),9,trim)
                m.oval('Spine',q+V((0,12*s,0)),(6,3,11),light,.33)
            if silk:
                for j in range(3):
                    a=head+V((-2,18*s,18-j*11))
                    m.blade('Head',a,a+V((19,19*s,4-j*9)),a+V((63,23*s,26-j*17)),13,trim,light,s*ACROSS)
        for t in range(3):
            p=neck+V((t*19,0,13-t*5))
            m.sweep('Spine',[p,p-FRONT*6],[(43*f,46*f),(44*f,46*f)],GOLD if silk else trim,24,1,ACROSS)
