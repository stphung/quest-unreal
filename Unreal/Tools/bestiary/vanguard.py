"""Crews, tombs, vanguards and the high court. A shared biped skeleton,
distinct body plans, and grippable weapons with separate contact markers."""
from .skin import *

# Skin, cloth, plate, edging, iris, headdress, weapon and build.
BONE=0xe3ce98
BRASS=(0xd18b31,.59,.4,.02)
IRON=(0x5e7183,.69,.42,.01)
SLATE=(0x313b55,.68,.37,.01)
JADE=(0x296465,.73,.21,.02)
CRIMSON=0x9d2334
FLAX=0xffd46b
RANKS={
    'bandit':(0xa26742,0x812738,0x493345,0xe79d51,SUN,'kerchief','sabre','lean'),
    'king':(0xab5837,0x86203c,SLATE,BRASS,SUN,'pirate','axe','broad'),
    'orc':(0x768436,0x52402b,0x493048,0xe9b554,SUN,'tusk','axe','broad'),
    'troll':(0x378276,0x972839,0x393851,0xf8983f,SUN,'tusk','club','giant'),
    'yeti':(0x6988a5,0xe2e3e3,0x899fac,0x4380ae,ICE,'fur','fist','giant'),
    'ice':(0x5779a8,0x30456d,IRON,0x92e4f6,ICE,'horns','club','giant'),
    'wendigo':(0x495267,0x312c43,0x404154,BONE,ICE,'stag','fist','giant'),
    'imp':(0xa53b2b,0x602135,0x381b30,0xf08723,FIRE,'devil','fork','imp'),
    'ash':(0x56313c,0x9b2e25,0x3e2333,0xe58e36,FIRE,'horns','axe','broad'),
    'infernal':(0x602238,0x902a29,0x3c2232,0xe95c25,FIRE,'devil','maul','giant'),
    'cinder':(0x8a3925,0x451935,0x45243c,0xed7225,FIRE,'crown','cleaver','giant'),
    'skeleton':(BONE,0x55416d,SLATE,0xaf8353,ICE,'skull','sabre','bones'),
    'lord':(BONE,0x632b5a,SLATE,BRASS,ICE,'boneking','cleaver','bones'),
    'mummy':(0x967455,0xc1a475,0x2b5658,BRASS,ICE,'wraps','fist','lean'),
    'revenant':(0x7f927e,0x562457,SLATE,0xc5924d,ICE,'skull','axe','guard'),
    'walker':(0x688373,0x48394e,0x5a4847,0xa7955f,SUN,'rot','fist','lean'),
    'drowned':(0x327878,0x164864,SLATE,0xc3a555,ICE,'rot','sabre','lean'),
    'admiral':(0x50918e,0x123f69,JADE,BRASS,ICE,'pirate','sabre','broad'),
    'merfolk':(0x279482,0x213b55,JADE,BRASS,ICE,'fin','fork','guard'),
    'naga':(0x328679,0x145c68,JADE,BRASS,SUN,'fin','fork','coil'),
    'siren':(0x537e98,0x4f3c84,SLATE,0x9ef4ce,ICE,'fin','focus','coil'),
    'harpy':(0xc88251,0x613342,0x45253b,0xfdb641,SUN,'crest','fist','wing'),
    'matron':(0xdba474,0x6e2140,SLATE,GOLD,SUN,'crest','fork','wing'),
    'cult':(0x513949,0x703957,SLATE,0xbe855e,FIRE,'hood','focus','mage'),
    'lich':(BONE,0x35235e,SLATE,0xceac58,ICE,'boneking','focus','mage'),
    'ferryman':(0x2b4a58,0x163448,JADE,0xbec583,ICE,'crown','fork','mage'),
    'shade':(0x201c37,0x49316d,0x28213e,0x9354bc,ICE,'hood','sabre','ghost'),
    'wraith':(0x27344c,0x4d557d,0x292b49,0x66bdc1,ICE,'hood','fist','ghost'),
    'banshee':(0x96c9c4,0x244269,0x382759,0x6ab3c6,ICE,'veil','fist','ghost'),
    'specter':(0x2d6073,0x437991,0x233a68,0x69d7e2,ICE,'helm','cleaver','ghost'),
    'knight':(0x895133,0x2b4774,SLATE,BRASS,SUN,'helm','cleaver','guard'),
    'storm':(0x5b6e87,0x203f69,IRON,BRASS,ICE,'horns','maul','broad'),
    'regent':(0x85503b,0x3e2e69,SLATE,GOLD,ICE,'crown','cleaver','guard'),
    'crucible':(0x502632,0x951e32,0x412533,BRASS,FIRE,'helm','cleaver','guard'),
    'tempest':(0x5d84a1,0x335c86,SLATE,GOLD,ICE,'crown','focus','mage'),
    'weaver':(0xab724a,0x533467,SLATE,0xe3a657,SUN,'veil','focus','mage'),
    'pattern':(0x805637,0x35626b,0x242f4b,0xd9ae60,ICE,'helm','fork','guard'),
}


def cuff(m,bone,a,b,width,plate,edging):
    u=lambda t:a.lerp(b,t)
    m.sweep(bone,[u(.12),u(.24),u(.53),u(.91)],[width*.91,width,width*.88,.74*width],plate,18)
    for i,r in [(.19,width),(.81,width*.84)]:
        m.sweep(bone,[u(i-.04),u(i+.05)],[r+.8,r+.9],edging,18)


def skull(m,h,skin,cloth,metal,rim,glow,style,build):
    v=lambda x,y,z:h+V((x,y,z))
    brute=style in ('fur','tusk','devil')
    skull=style in ('skull','boneking','stag')
    closed=style in ('helm','horns','crown')
    head=m.bone('Head',h,v(-19,0,31),'Chest')
    jaw=m.bone('Jaw',v(-5,0,11),v(-31,0,2),head)
    if style=='hood':
        m.sweep(head,[v(8,0,-9),v(3,0,14),v(2,0,35),v(19,0,50),v(42,0,54)],
                [(34,36),(37,35),(31,27),(18,18),1],cloth,24,5)
        m.oval(head,v(-22,0,16),(19,26,25),INK,-.28,24)
    else:
        m.oval(head,v(-4,0,21),(29 if brute else 24,26 if brute else 23,29),skin,.09,24)
        m.sweep(jaw,[v(0,0,7),v(-18,0,4),v(-33 if brute else -25,0,4)],
                [(19,13),(25 if brute else 19,13),(16,8)],skin,18)
        m.oval(head,v(-22,0,14),(10,20,6),skin,n=16)
        if not closed:
            m.horn(head,v(-19,0,25),v(-29,0,16),v(-34 if brute else -30,0,11),7,INK if skull else skin)
            m.oval(jaw,v(-25,0,8),(8,19,3),GUM,.15)
    for s,side in SIDES:
        y=20*s if brute else 17*s
        if style=='hood':
            m.eye(head,v(-34,19*s,20),s,glow,.83,False)
            m.sweep(head,[v(-42,11*s,25),v(-32,23*s,27),v(-11,30*s,35),v(17,23*s,38)],
                    [2,5,7,1],cloth,15)
        else:
            m.eye(head,v(-22,y,22),s,glow,.68 if not brute else .86,not skull and not closed)
            m.sweep(head,[v(-33,12*s,25),v(-22,22*s,29),v(0,23*s,36)],[2,6,7],metal if closed else skin,13)
        if brute or style in ('fin','crest'):
            m.horn(head,v(4,19*s,19),v(23,36*s,26),v(40,49*s,42),9,skin)
        if brute:
            m.horn(jaw,v(-25,17*s,4),v(-38,23*s,16),v(-39,22*s,32),6,IVORY,14)
            m.horn(jaw,v(-17,20*s,4),v(-27,23*s,10),v(-31,25*s,19),4,IVORY)
        if skull or style=='rot':
            for i in range(4):
                a=v(-30+2*i,5*s*i,8)
                m.sweep(jaw,[a-UP*3,a+UP*4],[2.4,2.1],BONE,8,2)
            m.horn(head,v(-25,y,16),v(-11,23*s,15),v(-9,21*s,4),6,skin)
        if style in ('veil','fin','crest','fur','rot','tusk'):
            for j in range(4):
                a=v(j*6-6,s*17,35-7*j)
                b=a+V((23,s*13,-3))
                c=a+V((54,j*5*s,8-j*7))
                if style=='veil':c.z-=51
                if style=='crest':c.z+=20
                m.blade(head,a,b,c,12,cloth if j%2 else rim,skin,ACROSS*s)
        if style in ('devil','horns','boneking'):
            m.sweep(head,[v(0,s*16,36),v(7,s*38,48),v(5,s*49,66),v(-16,s*47,84)],
                    [11,10,6,.4],rim if closed else IVORY,16,5)
        if style=='stag':
            a=v(-4,13*s,34)
            b=v(14,37*s,67)
            m.sweep(head,[a,b,v(42,55*s,109)],[11,7,.5],BONE,13)
            for j in range(3):
                p=b+V((j*8,j*4*s,j*11))
                m.horn(head,p,p+V((-26,s*12,16)),p+V((-35,s*15,39)),5,BONE)
        if style in ('helm','horns','crown','boneking'):
            m.sweep(head,[v(11,17*s,38),v(5,24*s,15),v(-7,25*s,-5)],[(14,9),(15,9),(10,7)],metal)
            m.sweep(head,[v(-12,24*s,27),v(-11,27*s,11),v(-13,26*s,-2)],[4,3,3],rim)
    if closed:
        m.sweep(head,[v(-6,0,30),v(-3,0,43),v(4,0,55),v(9,0,59)],
                [(28,32),(28,30),(21,21),5],metal,24,5)
        m.sweep(head,[v(-7,0,31),v(-6,0,36)],[(30,34),(30,34)],rim,24)
        m.sweep(head,[v(-26,0,37),v(-36,0,21),v(-34,0,5)],[7,4,5],rim,13)
        m.sweep(jaw,[v(-22,0,15),v(-25,0,3),v(-22,0,-8)],[(22,14),(22,15),(16,10)],metal,21)
        for i in range(4):
            y=i*6-9
            m.sweep(jaw,[v(-38,y,12),v(-39,y,4)],[1.2,1.4],INK,8,2)
    if style in ('boneking','crown','fin'):
        m.sweep(head,[v(-6,0,36),v(-3,0,45)],[31,31],rim,21)
        for i in range(7):
            d=V((cos(i*tau/7),sin(i*tau/7),0))
            a=v(-3,0,40)+d*26
            m.horn(head,a,a+d*4+UP*19,a+d*14+UP*(32+11*(i%2)),9,rim)
        m.oval(head,v(-35,0,36),(6,8,11),glow,n=15)
    if style in ('kerchief','pirate','wraps'):
        m.sweep(head,[v(-7,0,28),v(-5,0,40),v(-1,0,52),v(5,0,54)],
                [(25,28),(28,31),(21,21),5],cloth,21,4)
        m.sweep(head,[v(-7,0,27),v(-6,0,32)],[(25,30),(27,31)],rim if style=='pirate' else cloth,22)
        if style=='pirate':
            for s,side in SIDES:
                m.sweep(head,[v(-28,0,36),v(0,34*s,49),v(38,50*s,46)],[(9,14),(8,21),(4,12)],metal)
                m.sweep(head,[v(-29,0,48),v(0,34*s,69),v(41,50*s,57)],[3,4,2],rim)
            m.oval(head,v(-35,0,35),(7,11,11),rim)
            for i in range(7):
                a=v(-19+i*2,i*6-18,0)
                m.horn(jaw,a,a+V((-11,0,-14)),a+V((-5,0,-34+abs(i-3)*5)),8,INK)
        else:
            m.sweep(jaw,[v(-5,0,18),v(-7,0,7),v(-9,0,-9),v(-15,0,-19)],
                    [(22,27),(24,29),(21,22),10],cloth,21)
            for i in range(2):
                m.blade(head,v(16,0,33),v(48,-8,37),v(81,3,16*i-1),6,cloth,rim)
    if style in ('veil','crest','tusk','fur','rot'):
        for i in range(4):
            p=v(-16+i*10,0,37-2*i)
            m.horn(head,p,p+UP*21,p+V((36,0,46-i*6)),11,cloth)
    if style=='devil':
        m.horn(jaw,v(-16,0,2),v(-23,0,-14),v(-40,0,-32),10,INK)


def weapons(m,palm,base,style,metal,rim,glow):
    v=lambda x,z,y=0:base+V((x,y,z))
    if style=='fist':
        m.pivot('Impact',v(-20,1),palm)
        return
    if style in ('focus','fork'):
        m.pivot('Channel' if style=='focus' else 'Pike',v(0,4),palm)
        m.sweep(palm,[v(0,-81),v(0,8),v(0,89),v(0,113)],[4,5,6,8],0x512c32)
        for i in (-76,48,74,90):
            m.sweep(palm,[v(0,i),v(0,i+8)],[7,8],rim,13,1)
        if style=='focus':
            orb=m.pivot('Gem',v(0,119),palm)
            m.oval(orb,v(0,119),(16,15,21),glow,n=20)
            for s,_ in SIDES:
                m.sweep(palm,[v(0,87),v(23*s,107),v(24*s,133),v(10*s,148)],[9,7,5,.2],rim,13)
            m.pivot('Impact',v(0,119),orb)
        else:
            for i in (-1,0,1):
                m.sweep(palm,[v(0,81),v(15*i,96),v(17*i,120),v(17*i,149-19*abs(i))],[7,6,5,.4],
                        rim if i else STEEL,13)
                m.horn(palm,v(i*17,120),v(i*23,120),v(i*27,103),4,STEEL)
            m.pivot('Impact',v(0,146),palm)
    elif style in ('cleaver','sabre'):
        m.pivot('Cutlass',v(0,21),palm)
        m.sweep(palm,[v(0,-26),v(0,21)],[4,5],0x632d28)
        m.oval(palm,v(0,-25),(8,8,9),rim,n=15)
        m.sweep(palm,[v(-26,29),v(-15,22),v(0,21),v(16,23),v(26,34)],[1,6,9,6,1],rim,15)
        m.oval(palm,v(0,22,-8),(7,5,8),glow)
        for s,_ in SIDES:
            if style=='sabre':
                m.blade(palm,v(0,18),v(-16,103),v(16,132),14,STEEL,IVORY,s*ACROSS)
            else:
                m.sweep(palm,[v(0,27),v(0,56),v(0,114),v(0,137)],
                        [(6,15),(5,13),(6,19),(1,1)],STEEL,9,3)
                m.sweep(palm,[v(0,28,5*s),v(0,75,5*s),v(0,123,5*s)],[4,3,.2],metal,10,3)
                for j in range(3):
                    m.oval(palm,v(0,49+j*17,7*s),(3,2,6),glow,.48,12)
        m.pivot('Impact',v(-9,113),palm)
    else:
        m.pivot('Maul',v(0,81),palm)
        m.sweep(palm,[v(0,-34),v(0,68),v(0,106)],[5,6,9],0x6a3432,15)
        if style=='axe':
            m.sweep(palm,[v(14,92),v(-6,93),v(-35,96),v(-47,94)],
                    [(6,7),(13,14),(10,25),(4,34)],metal,13,3)
            m.sweep(palm,[v(-47,128),v(-53,99),v(-48,74),v(-39,55)],[1,6,6,1],IVORY,11)
            m.horn(palm,v(4,90),v(22,97),v(36,111),10,rim)
        else:
            w=32 if style=='maul' else 21
            m.sweep(palm,[v(0,59),v(0,77),v(0,112),v(0,123)],[12,w,w,15],metal if w==32 else 0x643c28,12)
            for z in (77,106):
                m.sweep(palm,[v(0,z),v(0,z+7)],[w+2,w+2],rim,12)
            for i in range(7):
                d=V((cos(tau*i/7),sin(tau*i/7),0))
                m.horn(palm,v(0,90)+d*18,v(0,92)+d*34,v(0,99)+d*49,10,STEEL if style=='club' else glow)
        m.oval(palm,v(0,115),(11,11,14),rim)
        m.pivot('Impact',v(-39,97),palm)

def fighter(m,kind):
    skin,cloth,plate,rim,eye,style,weapon,build=RANKS[kind]
    brute=build in ('broad','giant')
    big=build=='giant'
    thin=build=='bones'
    floating=build in ('ghost','mage','wing')
    snake=build=='coil'
    f=1.4 if big else 1.23 if brute else .85 if thin else 1.
    low=build=='imp'
    level=63 if low else 86 if snake else 94 if big else 90
    spine=V((9,0,level))
    sternum=V((-2,0,level+33))
    h=V((-28 if brute else -17,0,level+(84 if big else 73 if not low else 47)))
    m.bone('Body',spine,sternum,'Root')
    m.bone('Chest',sternum,h)
    own='Chest'
    skull(m,h,skin,cloth,plate,rim,eye,style,build)
    if build=='wing':
        from .flight import wings
        wings(m,own,sternum+UP*19,False,cloth,0xffdd94,plate,.84)
    if build=='ghost':m.pivot('Spectral',spine+UP*15)
    if low or style=='devil':
        from .flight import wings
        wings(m,own,sternum,True,cloth,rim,plate,.61 if low else .75)
    waist=spine+UP*7
    chest=sternum+UP*(22 if big else 15)
    if thin:
        m.sweep(['Body','Chest','Chest'],[spine,sternum,h],[11,8,10],skin,14)
        for s,_ in SIDES:
            for i in range(5):
                j=i-2
                x,y,z=sternum
                m.sweep(own,[(x+7,0,z+i*7),(x+16,s*(25+j),z+7*i+2),
                              (x-9,s*(32+j),z+7*i),(x-27,s*7,z-4+i*7)],
                        [3,4,4,2],BONE,12)
        m.sweep(own,[sternum+V((-25,0,-4)),sternum+V((-26,0,27))],[6,8],skin)
    else:
        chestcoat=skin if style in ('tusk','fur','stag','fin','rot','devil') else plate if closed_armour(build) else cloth
        m.sweep(['Body','Body','Chest','Chest','Chest','Chest'],
                [spine-UP*7,waist,sternum,chest,h+UP*2,h+UP*14],
                [(24*f,23*f),(25*f,21*f),(36*f,27*f),(47*f,30*f),(27*f,20*f),(10,10)],
                chestcoat,26,5)
        if brute or style=='rot':
            for s,_ in SIDES:
                p=chest+V((-16*f,18*f*s,2))
                m.oval(own,p,(18*f,24*f,15*f),chestcoat,-.11,21)
            m.sweep(own,[waist+V((-19,-20*f,7)),chest+V((-38,0,1)),chest+V((-18,35*f,19))],
                    [7,8,10],0x53303a)
        if closed_armour(build):
            for i in range(3):
                a=sternum+V((-5-i*3,0,8*i-7))
                m.sweep(own,[a,a+V((-1,0,9))],[(37*f+i*3,30*f),(38*f+i*3,31*f)],plate,18)
                m.sweep(own,[a,a+UP*2],[(37*f+i*3+.6,30*f+.7),(37*f+i*3+.7,30*f+1)],rim,18)
    # Belt buckle, skirt panels and scarf. The coat-tails follow the waist.
    m.oval('Body',spine,(26*f,28*f,21),cloth,.03,22)
    for i in range(3):
        a=waist+UP*(i*6-3)
        m.sweep('Body',[a,a+UP*6],[(31*f,28*f),(30*f,28*f)],rim if i==1 else 0x35212a,21)
    m.oval('Body',waist+V((-27*f,0,5)),(6,12,12),rim,n=14)
    for s,side in SIDES:
        b=m.bone('Coat'+side,waist+V((14,s*20,6)),waist+V((39,s*28,-47)))
        if not thin:
            a=waist+V((16,19*s,5))
            m.blade(b,a,a+V((18,17*s,-31)),a+V((44,s*9,-78 if floating else -54)),24,cloth,rim,ACROSS*s)
        if style in ('hood','veil','crown','helm','pirate','boneking','horns','kerchief'):
            a=chest+V((12,27*s,11))
            b=m.bone('Cape'+side,a,a+V((31,4*s,-58)),own)
            m.sweep(b,[a,a+V((27,9*s,-39)),a+V((39,s*7,-86)),a+V((69,5*s,-127 if not low else -87))],
                    [(21,8),(24,6),(32,6),(17,2)],cloth,14,5)
            m.sweep(b,[a+V((0,19*s,3)),a+V((21,29*s,-39)),a+V((36,34*s,-86)),a+V((67,21*s,-122))],
                    [4,3,2,.3],rim,9,5)
            m.oval(own,a+V((-26,5*s,0)),(7,10,9),rim,n=16)
    if floating and build!='wing':
        m.pivot('Robe',spine-UP*6)
        m.sweep('Robe',[spine,spine+V((5,0,-37)),spine+V((19,0,-64)),spine+V((41,0,-83))],
                [(25,21),(31,27),(42,32),(45,34)],cloth,22,5)
        for i in range(9):
            d=V((cos(tau*i/9),sin(tau*i/9),0))
            a=spine+d*17-UP*3
            b=spine+V((21,0,-54))+d*33
            c=spine+V((66,0,-91+9*sin(i)))+d*44
            m.blade('Robe',a,b,c,17,plate if i%2 else cloth,rim,UP.cross(d))
    elif snake:
        path=[spine,(18,0,66),(45,-8,31),(81,-26,25),(105,-57,19),(79,-77,16),(28,-85,16),(-13,-83,31)]
        chain=[]
        for i,(a,b) in enumerate(zip(path,path[1:])):
            part=m.bone('Snake'+str(i),a,b,chain[-1] if chain else 'Body')
            chain.append(part)
            if i>1:m.oval(part,a,(36-i*4,32-i*4,31-i*4),plate,n=18)
        m.sweep(chain+[chain[-1]],path,[28,32,29,24,22,17,11,2],skin,22,5)
        m.blade(chain[-1],path[-2],(-9,-83,38),(-35,-74,63),11,plate,eye)
    else:
        trousers=skin if thin or low or style in ('tusk','rot','wraps','fur') else 0x302333
        for s,side in SIDES:
            a=spine+V((s*4,s*16*f,0))
            knee=V((-25+s*29,s*22*f,51 if not low else 36))
            ankle=V((3+s*35,s*25*f,17))
            name=m.bone('Leg'+side,a,knee)
            shin=m.bone(name+'Shin',knee,ankle,name)
            foot=m.bone(name+'Foot',ankle,ankle+FRONT*31,shin)
            w=7 if thin else 18*f
            m.sweep(name,[a+UP*5,a,a.lerp(knee,.55)+FRONT*4,knee],[w*.82,w*1.12,w,w*.68],trousers,18)
            m.oval(name,knee,(w*.83,w*.92,w*.95),trousers,.14,17)
            m.sweep(shin,[knee,knee.lerp(ankle,.36),ankle],[w*.79,w*.86,w*.59],trousers,17)
            if not low and not thin:
                cuff(m,shin,knee,ankle,17*f,plate,rim)
                m.oval(shin,knee+FRONT*11,(10*f,16*f,13*f),plate,-.12,17)
            m.oval(foot,ankle+V((-11,0,-7)),(26*f,14*f,11),plate if not thin else skin,.1,20)
            m.oval(foot,ankle+V((-12,0,-13)),(26*f,14*f,5),INK,n=18)
            if style=='wraps':
                wraps(m,name,a,knee,cloth,w)
                wraps(m,shin,knee,ankle,cloth,w*.9)
    for s,side in SIDES:
        arm(m,s,side,chest,(skin,cloth,plate,rim,eye,style,weapon,build),f,thin,low)


def wraps(m,bone,a,b,paint,r):
    for i in range(4):
        u=.15+.2*i
        m.sweep(bone,[a.lerp(b,u),a.lerp(b,u+.14)],[r*(1.2-u*.29),r*(1.19-u*.29)],paint,15,1)


def closed_armour(build):
    return build in ('guard','broad','mage')

def arm(m,s,side,chest,palette,f,thin,low):
    skin,cloth,plate,rim,eye,style,weapon,build=palette
    guard=closed_armour(build) or style in ('skull','boneking','pirate','helm')
    shoulder=chest+V((-4,38*s*f,1))
    elbow=shoulder+V((6 if s<0 else -4,s*11,-45 if not low else -34))
    hand=elbow+V((-49 if not low else -37,3*s,14 if s<0 else 23))
    name=m.bone('Bicep'+side,shoulder,elbow,'Chest')
    fore=m.bone('Elbow'+side,elbow,hand,name)
    palm=m.bone('Hand'+side,hand,hand+FRONT*20,fore)
    bicep=plate if guard and not thin else skin
    size=7 if thin else (16 if low else 19)*f
    m.sweep(name,[shoulder,shoulder.lerp(elbow,.42)+FRONT*5,elbow],
            [size*.96,size,size*.61],bicep,18,5)
    m.oval(name,elbow,(size*.75,)*3,bicep,n=16)
    m.sweep(fore,[elbow,elbow.lerp(hand,.42),hand],[size*.64,size*.84,size*.55],skin,18,4)
    if guard or (s<0 and style not in ('wraps','rot')):
        radius=24*f
        m.oval(name,shoulder,(radius,radius*.97,radius*.89),plate,-.04,22)
        m.oval(name,shoulder+V((0,s*radius*.88,0)),(radius*.72,7,radius*.7),rim,-.12,18)
        m.oval(name,shoulder+V((0,s*radius*.98,0)),(radius*.56,6,radius*.54),plate,.1,18)
        for i in range(-1,2):
            a=shoulder+V((i*12,s*radius,3))
            if build in ('giant','broad') or style=='devil':
                m.horn(name,a,a+V((i*6,s*12,14)),a+V((i*14,s*17,31)),7,IVORY)
            else:
                m.oval(name,a+V((0,5*s,-4*i*i)),(3,3,4),eye if i==0 else rim,n=11)
    if style=='wraps':
        wraps(m,name,shoulder,elbow,cloth,size)
        wraps(m,fore,elbow,hand,cloth,size)
    elif not thin or guard:
        cuff(m,fore,elbow,hand,17*f,plate if not thin else cloth,rim)
    glove=skin if thin or not guard else plate
    w=f*(1.29 if weapon=='fist' else 1.)
    m.oval(palm,hand,(14*w,12*w,15*w),glove,.1,18)
    for i in range(4):
        at=hand+V((-8,s*5,i*6-9))*w
        m.oval(palm,at,(9*w,9*w,4.2*w),glove,-.08,14)
        if weapon=='fist':
            m.horn(palm,at,at+FRONT*15*w,at+V((-20,0,-7))*w,3*w,IVORY)
    m.oval(palm,hand+V((5,-7*s,7))*w,(7*w,8*w,10*w),glove,.38,14)
    if s<0:
        weapons(m,palm,hand,weapon,plate,rim,eye)
    elif build in ('guard','broad') or style in ('skull','kerchief'):
        center=hand+V((-12,15,0))
        shield=m.pivot('Guard',center,palm)
        for i,(r,paint) in enumerate([(40,rim),(36,plate),(25,cloth),(13,rim),(8,STEEL)]):
            m.oval(shield,center+FRONT*i*5,(10,r,1.17*r),paint,.12,22)
        for i in range(7):
            a=center+V((-13,30*cos(tau*i/7),34*sin(tau*i/7)))
            m.oval(shield,a,(4,4,4),rim,n=10)
