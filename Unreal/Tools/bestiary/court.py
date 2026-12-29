"""Heralds and ruling figures for the three later regions. The duellists
share an armature with the vanguard. Their rank and home are in the regalia."""
from .skin import *
from .vanguard import fighter, RANKS, IRON, BRASS, SLATE, JADE
from .elders import crystal
from .spirits import arc, NIGHT, PEARL, OPAL, BRONZE, AMBER, AZURE, LILAC

RANKS.update({
    'scar':(0x8f342f,0x6b1f34,0x442330,0xce6734,FIRE,'horns','maul','giant'),
    'rupture':(0x7d3b31,0x18414b,0x51202b,GOLD,FIRE,'crown','cleaver','broad'),
    'doubled':(0x3f3454,0x52328b,IRON,GOLD,LILAC,'crown','cleaver','guard'),
    'herald':(0x668bb1,0x255a83,SLATE,PEARL,ICE,'helm','fork','guard'),
    'night':(0x4c3941,0x261831,0x40304a,0xc78475,FIRE,'skull','maul','broad'),
    'archivist':(0xc39263,0x762248,SLATE,BRASS,SUN,'hood','focus','mage'),
    'echo':(0x764859,0x392249,IRON,GOLD,LILAC,'helm','axe','broad'),
    'dust':(0x865851,0x471e40,0x312439,0xd39965,SUN,'boneking','focus','mage'),
    'hollow':(0x511c47,0x321642,0x1a192d,GOLD,LILAC,'crown','cleaver','ghost'),
    'wanderer':(0x618396,0x374173,0x202959,0x6cbed1,ICE,'veil','fork','ghost'),
    'slain':(0x987670,0x502946,0x593545,0xdb8769,FIRE,'skull','sabre','bones'),
    'fade':(0x6d7084,0x242341,0x394562,0x9189ad,ICE,'helm','axe','ghost'),
    'weft':(0x784261,0x553477,0x3f2855,GOLD,SUN,'crown','fork','broad'),
    'patternlord':(0x74452f,0x124b62,SLATE,BRASS,ICE,'crown','cleaver','guard'),
    'threadguard':(0x45606a,0x42617d,JADE,0xe6904d,SUN,'helm','sabre','guard'),
    'fabricant':(0x998067,0x63557e,SLATE,OPAL,LILAC,'hood','axe','broad'),
    'tangler':(0x754857,0x7f3558,0x333769,GOLD,LILAC,'veil','focus','ghost'),
    'executor':(0x987b67,0x195970,IRON,GOLD,SUN,'helm','maul','giant'),
    'designer':(0xc3926e,0x6f3a7a,SLATE,PEARL,ICE,'veil','focus','mage'),
    'keeper':(0x6c65ab,0x353372,SLATE,PEARL,LILAC,'horns','fork','guard'),
    'stitch':(0xca957f,0x53254b,0x513763,OPAL,FIRE,'hood','fork','ghost'),
    'alpha':(0x86726c,0x61519b,0x2c3269,GOLD,SUN,'helm','cleaver','broad'),
    'omega':(0x6a477b,0x263560,0x22415a,PEARL,ICE,'horns','maul','broad'),
})

def knight(m,kind):
    fighter(m,kind)
    skin,cloth,plate,rim,glow,style,weapon,build=RANKS[kind]
    h=m.bones['Head'][0]
    chest=m.bones['Chest'][0]
    shell=kind in ('scar','rupture','night','slain','fade')
    mirror=kind in ('doubled','echo','hollow','herald')
    scribe=kind in ('archivist','dust','designer')
    if mirror:
        # The king has a second face bound into a mantle of mirror shards.
        p=h+V((51,0,6))
        other=m.pivot('Other',p,'Chest')
        m.oval(other,p,(21,21,28),plate,n=21)
        m.oval(other,p+V((11,0,0)),(16,19,14),NIGHT)
        for j in range(-2,3):
            crystal(m,other,p+UP*18+ACROSS*9*j,p+V((19,j*19,65-j*j*5)),7,rim,glow)
        for s,side in SIDES:
            m.oval(other,p+V((21,13*s,5)),(9,7,5),glow,-.32)
            m.horn(other,p+V((17,s*11,-5)),p+V((27,s*9,-17)),p+V((23,7*s,-35)),8,rim)
    if scribe:
        # A brass frame holds a rack of seals and rolled parchment.
        for j in range(-2,3):
            a=chest+V((37,14*j,-22))
            t=a+V((29,j*7,87+21*sin(j*5)))
            m.sweep('Chest',[a,t],[9,9],0xd3ac74,15)
            m.sweep('Chest',[t,t+UP*5],[9,10],rim,16)
            m.sweep('Chest',[t+UP*4,t+UP*7],[6,5],NIGHT,16)
            m.sweep('Chest',[a.lerp(t,.51),a.lerp(t,.59)],[10,10],Textile('Braid', cloth),14)
        a=chest+V((45,0,23))
        m.sweep('Chest',[a-ACROSS*47,a+ACROSS*47],[11,11],plate,14,1,UP)

    for s,side in SIDES:
        mantle=chest+V((9,s*31,19))
        if shell:
            for i in range(4):
                a=mantle+V((5*i,s*8,17-i*12))
                b=a+V((27,23*s,0))
                m.sweep('Chest',[a,b,b+V((35+5*i,4*s,21-6*i))],[(21,18),(16,10),1],plate,14)
                m.sweep('Chest',[a+UP*12,b+UP*11,b+V((33+5*i,5*s,22-6*i))],[4,4,.1],glow if i==0 else rim,11)
            m.sweep('Head',[h+V((13,14*s,37)),h+V((36,17*s,68)),h+V((69,21*s,53)),h+V((78,17*s,24))],
                    [10,15,10,1],cloth,14,6)
        elif mirror:
            for j in range(4):
                a=mantle+V((j*5,10*s,13-j*7))
                crystal(m,'Chest',a,a+V((17+10*j,21*s,41-j*11)),9,plate,rim)
        elif scribe:
            a=chest+V((0,29*s,29))
            b=chest+V((58,s*42,-47))
            m.sweep('Chest',[a,a+V((28,11*s,8)),b],[(8,15),(11,22),(7,13)],plate,14)
            m.oval('Chest',b,(14,13,19),rim,n=20)
            m.oval('Chest',b+ACROSS*s*9,(11,9,14),cloth)
            m.oval('Chest',b+ACROSS*s*17,(4,4,9),glow)
        elif kind=='wanderer':
            for j in range(4):
                p=mantle+V((4*j,10*s,8-j*11))
                m.blade('Chest',p,p+V((18,s*14,19)),p+V((69,21*s,39-j*16)),13,cloth,glow,s*ACROSS)
        else:
            # Warp threads bind a crest over the rear shoulder.
            a=chest+V((21,s*27,11))
            b=a+V((39,s*14,90))
            m.sweep('Chest',[a,b],[7,3],rim)
            crystal(m,'Chest',b-UP*18,b+UP*21,9,plate,glow)
            for j in range(4):
                p=b-V((8,0,j*19+12))
                link=m.pivot('Silk'+str(j)+side,p,'Chest')
                q=p+V((68+j*7,14*s,7-11*j))
                t=q+V((37,-17*s,-44+j*9))
                m.sweep(link,[p,p+V((22,13*s,14)),q,t],[(3,9),(6,8),(4,7),.5],
                        Textile('Satin',cloth) if j%2 else plate,13)
                m.sweep(link,[p+UP*7,p+V((22,17*s,21)),q+UP*6,t],[2,2,2,.2],glow if j%2 else rim,9)
            m.sweep('Chest',[a+V((-33,6*s,1)),a+V((0,19*s,23)),a+V((30,17*s,38))],
                    [9,17,6],rim,13)
    if kind in ('alpha','omega','keeper','executor','weft','patternlord'):
        center=chest+V((21,0,62))
        disk=m.pivot('Circlet',center,'Chest')
        arc(m,disk,center,FRONT*81,UP*81,-1.8,2.17,6,4,rim,33)
        for j in range(9):
            angle=.28*j-.74
            d=FRONT*sin(angle)+UP*cos(angle)
            q=center+d*81
            m.oval(disk,q,(9,8,10),rim)
            m.oval(disk,q-ACROSS*6,(6,6,7),glow)
