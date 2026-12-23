"""Build editable Blender source for Sunny Fields. Coordinates are centimeters."""
import math
import random
from pathlib import Path
import bpy
from mathutils import Vector as V, noise

root = Path(__file__).resolve().parents[1]
output = root / "Saved" / "Sculpt"
output.mkdir(exist_ok=True, parents=True)
if not bpy.app.background:
    raise RuntimeError('Run in a separate Blender background process to protect open artwork.')
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
scene.render.resolution_x = 1600
scene.render.resolution_y = 990
scene.render.resolution_percentage = 100
scene.render.engine = 'BLENDER_WORKBENCH'
shade = scene.display.shading
shade.light = 'STUDIO'
shade.studio_light = 'paint.sl'
shade.color_type = 'VERTEX'
shade.show_cavity = True
shade.cavity_type = 'BOTH'
shade.show_shadows = True
shade.show_specular_highlight = False
shade.curvature_ridge_factor = 1.35
shade.curvature_valley_factor = 1.6
shade.background_type = 'WORLD'
scene.world = bpy.data.worlds.new('Meadow sculpt studio')
scene.world.color = (.035,.046,.067)
scene.view_settings.view_transform = 'Standard'
rng=random.Random(29)


def color(hexcode):
    return V([((hexcode >> i & 255)/255)**2.2 for i in (16,8,0)])


def paint(o, pigment):
    mesh=o.data
    layer=mesh.color_attributes.new(name='Dye',type='FLOAT_COLOR',domain='POINT')
    mesh.color_attributes.active_color=layer
    rgba=[]
    for v in mesh.vertices:
        tint=pigment(v.co,v.normal) if callable(pigment) else color(pigment)
        rgba.extend((*tint,1))
    layer.data.foreach_set('color',rgba)


def mesh(name, verts, faces, pigment=None):
    m=bpy.data.meshes.new(name)
    m.from_pydata(verts,[],faces)
    m.update()
    m.polygons.foreach_set('use_smooth',[True]*len(m.polygons))
    o=bpy.data.objects.new(name,m)
    group.objects.link(o)
    if pigment is not None: paint(o,pigment)
    return o


def ball(center, size, tilt=0, pigment=None, name='Mass'):
    # Broad overlapping muscle groups are fused into a single sculpt below.
    verts=[]; faces=[]
    for j in range(17):
        b=(j/16-.5)*math.pi
        for i in range(24):
            a=i*math.tau/24
            x=size[0]*math.cos(b)*math.cos(a)
            y=size[1]*math.cos(b)*math.sin(a)
            z=size[2]*math.sin(b)
            u=x*math.cos(tilt)-z*math.sin(tilt)
            w=z*math.cos(tilt)+x*math.sin(tilt)
            verts.append(V(center)+V((u,y,w)))
            if j:
                k=j*24+i; q=j*24+(i+1)%24
                faces.append((k-24,q-24,q,k))
    return mesh(name,verts,faces,pigment)


def sweep(points, widths, pigment=None, name='Crest', sides=12):
    verts=[]; faces=[]
    path=[V(p) for p in points]
    # Subdivide the guide curves for flowing tusks, ears and mane tips.
    if pigment is not None:
        def sample(values):
            result=[]
            for i in range(len(values)-1):
                a,b,c,d=values[max(0,i-1)],values[i],values[i+1],values[min(len(values)-1,i+2)]
                for j in range(4):
                    t=j*.25
                    result.append(b+(c-a)*(.5*t)+(2*a-5*b+4*c-d)*(.5*t*t)+(-a+3*b-3*c+d)*(.5*t*t*t))
            return result+[values[-1]]
        path=sample(path)
        widths=sample(widths)
    prior=V((0,1,0))
    for i,p in enumerate(path):
        tangent=(path[min(i+1,len(path)-1)]-path[max(0,i-1)]).normalized()
        side=tangent.cross(prior).normalized()
        prior=side.cross(tangent).normalized()
        width=widths[i]
        r,s=width if isinstance(width,tuple) else (width,width)
        for k in range(sides):
            a=k*math.tau/sides
            verts.append(p+prior*(r*math.cos(a))+side*(s*math.sin(a)))
            if i:
                l=i*sides+k; q=i*sides+(k+1)%sides
                faces.append((l-sides,q-sides,q,l))
    faces.extend([tuple(reversed(range(sides))),tuple(range(len(verts)-sides,len(verts)))])
    return mesh(name,verts,faces,pigment)


def active(o):
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active=o


def fuse(name,density,tint,smooth=5):
    pieces=list(group.objects)
    active(pieces[0])
    for o in pieces: o.select_set(True)
    bpy.ops.object.join()
    obj=bpy.context.object
    obj.name=name
    obj.data.remesh_voxel_size=density
    print("Fusing",name, obj.data.remesh_voxel_size, flush=True)
    bpy.ops.object.voxel_remesh()
    print("Smoothing",len(obj.data.vertices),"vertices",flush=True)
    mod=obj.modifiers.new('Blend muscle planes','SMOOTH')
    mod.factor=.76
    mod.iterations=smooth
    bpy.ops.object.modifier_apply(modifier=mod.name)
    obj.data.polygons.foreach_set('use_smooth',[True]*len(obj.data.polygons))
    paint(obj,tint)
    return obj


def collection(name):
    global group
    group=bpy.data.collections.new(name)
    scene.collection.children.link(group)


def boar():
    collection('Field Boar')
    ball((-13,0,71),(65,37,38),-.16)
    ball((-38,0,82),(45,42,49),-.31)
    ball((41,0,65),(42,32,36))
    ball((-74,0,72),(41,32,34),.45)
    ball((-98,0,57),(33,21,18),.22)
    for s in (-1,1):
        # Scapula, brisket and forearm. Stagger the hind feet in profile.
        ball((-39,s*25,69),(23,19,38),-.09)
        ball((43,s*17,61),(31,19,37),.41)
        for i in (-1,1):
            x=43*i+s*(7 if i==-1 else -11)
            y=22*s
            sweep([(i*39,22*s,71),(x-7*i,y,42),(x+9,y,23),
                   (x+7,y,16),(x,y,6)],[16,11,8,7,8])
            ball((x-4,y,6),(12,9,6))
        sweep([(-67,16*s,94),(-57,25*s,106),(-42,37*s,119),(-35,40*s,122)],
              [(9,13),(10,12),(5,7),.3])
        ball((-80,24*s,88),(21,9,9),.4)
    def coat(p,n):
        streak=noise.noise(V((p.x*.046,p.y*.133,(p.z+p.x*.31)*.22)))
        warm=max(0,min(1,(p.z-30)*.013+.23*streak+.15*n.z))
        return color(0x321e26).lerp(color(0xb65c2f),warm)*(.93+streak*.31)
    fuse('Boar | shoulders, haunches and muzzle',1.64,coat,8)
    ball((-127,0,55),(7,20,14),-.24,0x553032,'Snout')
    for s in (-1,1):
        ball((-131,s*12,55),(4,5,6),.2,0x241929,'Nostril')
        ball((-89,s*29,80),(9,5,6),.32,0x271722,'Socket')
        ball((-90,s*33,81),(6,3.1,3.2),.32,0xffb72d,'Eye')
        ball((-92,s*36,81),(1.7,1,2.4),.12,0x1d1420,'Pupil')
        sweep([(-100,29*s,79),(-88,34*s,86),(-79,34*s,90),(-63,31*s,100)],
              [1,4,4,.2],0x46212a,'Brow')
        sweep([(-84,s*19,56),(-96,s*31,40),(-109,s*34,40),(-122,s*37,47),(-131,s*38,60),(-134,s*37,76)],
              [11,11,9,7,4,.12],0xf3cf86,'Ivory',20)
        sweep([(-83,s*22,57),(-94,s*33,46),(-102,s*36,52),(-106,s*36,63)],
              [6,6,4,.1],0xdca96a,'Secondary tusk')
        for i in (-1,1):
            x=43*i+s*(7 if i==-1 else -11)
            for k in (-1,1):
                ball((x-8,22*s+k*4,5),(10,5,6),.13,0x312632,'Hoof')
        for j in range(19):
            x=rng.uniform(-77,-20)
            z=78+rng.uniform(-20,10)
            y=s*(28+(x+77)*.18)
            sweep([(x,y,z),(x+9,y+s*10,z-6),(x+rng.uniform(18,30),y+s*6,z-16)],
                  [2,5,.15],rng.choice([0x713228,0x94442c,0x56262a]),'Cheek fur')
    for j in range(44):
        x=rng.uniform(-73,55)
        y=rng.uniform(-11,11)
        z=107-.22*(x+34)-.0035*(x+20)**2
        h=rng.uniform(17,37)
        sweep([(x,y,z-12),(x+9,y,z+9),(x+25,y,z+h),(x+37,y,z+h+3)],
              [11,9,3,.1],rng.choice([0x39212a,0x572828,0x753025,0x452129]),'Ruff')
    sweep([(67,0,78),(89,0,88),(96,0,105),(88,0,110),(82,0,105),(95,0,93),(104,0,81)],
          [5,4,3,3,3,2,.3],0x653426,'Tail')


def limit(t):
    return max(0.,min(1.,t))


def bind(name,bones,weights):
    parts=list(group.objects)
    # Retain separate regions while joining. The tunic must never stick to
    # an arm just because the two happen to meet in the bind pose.
    for piece in parts:
        mask=piece.data.attributes.new('part_index', 'INT', 'POINT')
        region={'Sword arm':1,'Elbow':1,'Guard arm':2,'Palm':3,'Guard palm':4}.get(piece.name,0)
        mask.data.foreach_set('value',[region]*len(piece.data.vertices))
    active(parts[0])
    for part in parts: part.select_set(True)
    bpy.ops.object.join()
    body=bpy.context.object
    body.name=name
    data=bpy.data.armatures.new(name+' bones')
    rig=bpy.data.objects.new('Armature',data)
    group.objects.link(rig)
    rig.show_in_front=True
    data.display_type='OCTAHEDRAL'
    active(rig)
    bpy.ops.object.mode_set(mode='EDIT')
    for key,head,tail,parent in bones:
        bone=data.edit_bones.new(key)
        bone.head=head
        bone.tail=tail
        if parent: bone.parent=data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    groups={b[0]:body.vertex_groups.new(name=b[0]) for b in bones}
    for v in body.data.vertices:
        influences=weights(*v.co,body.data.attributes["part_index"].data[v.index].value)
        total=sum(influences.values())
        for bone,weight in influences.items():
            if weight>0: groups[bone].add([v.index],weight/total,'REPLACE')
    mod=body.modifiers.new('Deform','ARMATURE')
    mod.object=rig
    body.parent=rig
    m=body.data
    # Supply the same finish channels as the procedural gear in Unreal.
    for idx,title in enumerate(['Finish','Light','LocalXY','LocalZ']):
        uv=m.uv_layers.new(name=title)
        values=[]
        for loop in m.loops:
            x,y,z=m.vertices[loop.vertex_index].co
            a,b=[(.88,0),(.06,.13),(y,x),(z,.65)][idx]
            values.extend([a,1-b])
        uv.data.foreach_set('uv',values)
    active(rig)
    body.select_set(True)
    bpy.ops.export_scene.fbx(filepath=str(output/(name+'.fbx')),use_selection=True,
        object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,
        mesh_smooth_type='FACE',apply_unit_scale=True,colors_type='LINEAR',axis_forward='-Y',axis_up='Z')
    return rig,body


def beast_rig(name,is_hare=False):
    neck_z=110 if is_hare else 71
    bones=[
        ('Root',(0,0,0),(0,0,30),None),
        ('Forward',(-100,0,0),(-115,0,0),'Root'),
        ('Body',(40,0,65),(-9,0,66),'Root'),
        ('Spine',(8,0,68),(-44,0,81),'Body'),
        ('Head',(-50,0,neck_z),(-103,0,neck_z-11),'Spine'),
        ('Tail',(62,0,78),(90,0,94),'Body'),
        ('Impact',(-112,0,103) if is_hare else (-134,-37,76),(-123,0,110) if is_hare else (-144,-37,82),'Head')]
    if is_hare:
        bones.append(('Cottontail',(72,0,80),(83,0,82),'Tail'))
    for s,suffix in [(-1,'Near'),(1,'Far')]:
        bones.append(('Ear'+suffix,(-63,16*s,neck_z+18),(-40,28*s,neck_z+(79 if is_hare else 52)),'Head'))
        for k,limb in [(-1,'Front'),(1,'Hind')]:
            segment=limb+suffix
            x=43*k+s*(7 if k==-1 else -11)
            hip=(39*k,22*s,69)
            knee=(x-7*k,22*s,40)
            ankle=(x+9,22*s,19)
            bones.extend([(segment,hip,knee,'Spine' if k<0 else 'Body'),(segment+'Shin',knee,ankle,segment),
                          (segment+'Foot',ankle,(x-9,22*s,4),segment+'Shin')])
    def weights(x,y,z,part):
        side='Near' if y<0 else 'Far'
        head=limit((-x-45)/22)
        # The far ear bends past x=0. Blend by height across the base,
        # then keep the outer skin, painted inner ear and tip on one bone.
        if is_hare:
            u=limit((z-124)/23)
            ear=u*u*(3-2*u)
        else:
            ear=limit((z-neck_z-16)/25)*limit((-x-19)/23)
        tail=limit((x-70)/14)*limit((z-60)/15)
        leg=limit((64-z)/31)*limit((abs(x)-12)/18)*limit((96-abs(x))/18)
        # The inside toes sit near the body's centreline. Attach them fully
        # to the ankle, then blend over the shin. A hard cutoff here pinches
        # the haunch when a tucked foot passes under the breast.
        sole=limit((39-z)/12)
        centre=limit((abs(x)-2)/6)
        leg=max(leg,sole*sole*(3-2*sole)*centre)
        # Fade opposite knee weights into the belly along the midline.
        # The hare's inner hocks are closer together than the boar's.
        width=6 if is_hare else 12
        leg*=limit(abs(y)/(width+(16-width)*limit((z-25)/16)))
        if not is_hare and x<-66:
            # Leave clearance for the front hoof below the muzzle.
            leg*=limit((x+76)/(10-3*sole))
        front=limit((30-x)/50)
        if leg>0:
            key=('Front' if x<0 else 'Hind')+side
            shin=limit((50-z)/19)
            paw=limit((27-z)/12)
            return {'Spine':front*(1-leg),'Body':(1-front)*(1-leg),key:leg*(1-shin),key+'Shin':leg*(shin-paw),key+'Foot':leg*paw}
        torso=(1-tail)*(1-head)*(1-ear)
        return {('Cottontail' if is_hare else 'Tail'):tail,'Body':(1-front)*torso,
                'Spine':front*torso,'Head':head*(1-ear),'Ear'+side:ear}
    return bind(name,bones,weights)


def hare():
    collection('Grass Hare')
    ball((5,0,68),(60,32,28),-.13)
    ball((-31,0,82),(35,31,38),.20)
    ball((39,0,71),(39,33,37))
    ball((-51,0,102),(33,26,34),.66)
    ball((-69,0,114),(30,25,26))
    ball((-89,0,103),(22,19,14),.37)
    for s in (-1,1):
        ball((-40,19*s,64),(16,14,29),-.36)
        ball((35,18*s,58),(30,22,39),-.34)
        for k in (-1,1):
            x=43*k+s*(7 if k==-1 else -11)
            y=22*s
            sweep([(k*38,22*s,67),(x-k*9,y,42),(x+10,y,20),(x+8,y,8),(x-4,y,6)],
                  [15,11,7,7,7])
            ball((x-5,y,6),(19,9,6))
        a=26+22*s
        sweep([(-60,12*s,121),(-56+a*.22,15*s,156),(-48+a*.64,19*s,191),(-42+a,23*s,215-s*8)],
              [(6,9),(9,17),(7,13),1])
    def coat(p,n):
        streak=noise.noise(V((p.x*.043,p.y*.143,(p.z+p.x*.38)*.18)))
        gold=limit(.5+streak*.39+.31*n.z)
        tone=color(0x52343b).lerp(color(0xcd8650),gold)
        pale=max(limit((42-p.z)/26),limit((-.43-n.z)*2),limit((-p.x-77)/23))
        if p.z>176: return tone.lerp(color(0x34202d),limit((p.z-179)/23))
        return tone.lerp(color(0xe2b978),pale*.85)
    fuse('Hare | breast, spine and legs',1.45,coat,7)
    ball((-109,0,103),(4,8,4),.13,0x2b1b23,'Nose')
    ball((75,0,83),(15,14,15),.27,0xe8cca4,'Cottontail')
    for s in (-1,1):
        a=26+22*s
        sweep([(-63,18*s,133),(-55+a*.22,22*s,157),(-48+a*.64,24*s,190),(-42+a,24*s,210-s*8)],
              [2,6,4,.15],0x813f32,'Inner ear')
        ball((-81,23*s,119),(9,4,6),.28,0x311720,'Socket')
        ball((-82,26*s,119),(6,3,3.5),.24,0xef9922,'Eye')
        ball((-84,29*s,119),(2,1,3),.2,0x191723,'Pupil')
        sweep([(-91,17*s,119),(-81,26*s,124),(-67,24*s,129),(-55,24*s,134)],
              [1,3,4,.2],0x45222a,'Brow')
        for j in range(6):
            z=111-j*5
            sweep([(-79,20*s,z),(-65,28*s,z),(-44,26*s,z+6)], [2,5,.1],
                  (0xd79051,0x8a4935,0xad6840)[j%3],'Cheek')
        for j in range(3):
            sweep([(-99,s*13,102),(-94,s*26,103-j*3),(-76,s*47,113-j*10)],
                  [1,.8,.1],0xdcb582,'Whisker')


def traveler():
    # The rest pose shares grip and armor pivots with the Unreal attachments.
    collection('Rowan')
    ball((2,0,149),(24,26,35))
    ball((9,0,174),(25,36,27))
    ball((13,0,190),(16,15,24))
    for s in (-1,1):
        knee=36 if s>0 else -14
        ankle=28 if s>0 else -34
        ball((1,s*13,109),(20,19,23))
        sweep([(0,13*s,115),(.51*knee,16*s,93),(knee,17*s,62),
               (knee*.64+ankle*.36,20*s,46),(ankle,21*s,13)],[19,20,14,15,9])
        ball((knee,17*s,62),(16,15,16))
    def dye(p,n):
        folds=math.sin(.59*p.z+.13*p.x+math.sin(.18*p.x))
        return color(0x2c4560).lerp(color(0x60899a),limit(.38+.29*n.z+.16*folds))
    fuse('Rowan | tunic, chest and trousers',1.38,dye)
    # The sword arm bends between a leather cuff and the pauldron.
    sweep([(-3,-29,178),(-3,-29,155),(-3,-29,142),(-3,-29,132)],
          [15,15,12,11],0x254164,'Sword arm',24)
    ball((45,-29,132),(6,6,6),0,0x764326,'Palm')
    ball((58,14,165),(6,6,6),0,0x764326,'Guard palm')
    ball((-3,-29,132),(13,13,13),0,0x24364f,'Elbow')
    sweep([(10,25,175),(20,24,153),(37,22,131),(44,20,142),(58,14,165)],
          [15,15,12,11,9],0x2c4861,'Guard arm',24)
    # A sculpted brow, jaw and swept locks sit within the cowl.
    ball((22,0,215),(16,15,21),-.06,0xc68451,'Face')
    ball((30,0,207),(11,13,12),.15,0xbd7347,'Jaw')
    for s in (-1,1):
        ball((30,s*12,214),(7,3,3),-.32,0x391c18,'Socket')
        ball((32,s*14,214),(4,2,1.65),-.25,0xffe2ad,'Eye')
        ball((33,s*16,214),(1.4,.9,1.6),0,0x141b20,'Iris')
        sweep([(20,s*13,220),(29,s*15,218),(37,s*11,216)],
              [1,2.4,1],0x412025,'Brow')
        for i in range(6):
            y=s*(14-i*2.6)
            sweep([(23+i*3,y,211-i),(26+i*2.7,y,202-i*.6),(35+i*1.6,y*.8,194-i*1.1)],
                  [4,5,.15],(0x582424,0x8b4025,0x6d2d1e)[i%3],'Beard')
        sweep([(39,s*1,207),(37,s*8,205),(33,s*15,201)],[2.6,3,.12],0x542322,'Mustache')
    sweep([(36,0,220),(39,0,214),(44,0,209),(39,0,208)],[2.3,3,3,2],0xd5915c,'Nose')
    bones=[('Root',(0,0,0),(0,0,28),None),
           ('Pelvis',(0,0,116),(0,0,134),'Root'),
           ('Spine',(0,0,134),(9,0,185),'Pelvis'),
           ('Head',(9,0,185),(16,0,235),'Spine'),
           ('SwordArm',(-3,-29,178),(-3,-29,132),'Spine'),
           ('Forearm',(-3,-29,132),(45,-29,132),'SwordArm'),
           ('Grip',(45,-29,132),(58,-29,145),'Forearm'),
           ('GuardArm',(10,25,175),(37,22,131),'Spine'),
           ('GuardForearm',(37,22,131),(58,14,165),'GuardArm'),
           ('GuardGrip',(58,14,165),(69,14,173),'GuardForearm')]
    for s,key in [(-1,'Rear'),(1,'Lead')]:
        knee=36 if s>0 else -14
        ankle=28 if s>0 else -34
        bones.extend([(key+'Thigh',(0,s*13,116),(knee,s*17,62),'Pelvis'),
                      (key+'Calf',(knee,s*17,62),(ankle,s*21,13),key+'Thigh'),
                      (key+'Foot',(ankle,s*21,13),(ankle+24,s*21,6),key+'Calf')])
    def weights(x,y,z,part):
        if z>195: return {'Head':1}
        if part==1: return {'SwordArm':1}
        if part==3: return {'Grip':1}
        if part==4: return {'GuardGrip':1}
        if part==2:
            t=limit((x-31)/13)
            return {'GuardArm':1-t,'GuardForearm':t}
        if z<134:
            # The knees cross in the side view. Bind to the nearer leg in
            # the original 3D sculpt. Blend the inseam only above the knee.
            t=limit((116-z)/54)
            a=limit((62-z)/49)
            lead=36*t-8*a
            rear=-14*t-20*a
            side=13+4*t+4*a
            delta=(x-rear)**2+(y+side)**2-(x-lead)**2-(y-side)**2
            near=limit(.5+.5*delta/(1+limit((z-75)/30)*620))
            torso=limit((z-100)/30)
            calf=limit((76-z)/27)
            foot=limit((26-z)/14)
            result={'Pelvis':torso}
            for key,w in (('Rear',1-near),('Lead',near)):
                result[key+'Thigh']=w*(1-torso-calf)
                result[key+'Calf']=w*(calf-foot)
                result[key+'Foot']=w*foot
            return result
        chest=limit((z-134)/13)
        return {'Pelvis':1-chest,'Spine':chest}
    return bind('Rowan',bones,weights)


boar()
boar_rig,boar_body=beast_rig('FieldBoar')
boar_rig.location.x=330
boar_rig.name='Boar Rig'
hare()
hare_rig,hare_body=beast_rig('GrassHare',True)
hare_rig.location.x=630
hare_rig.name='Hare Rig'
hero,body=traveler()
hero.name='Rowan Rig'
active(hero)
bpy.ops.wm.save_as_mainfile(filepath=str(output/'Meadow.blend'),compress=True)
