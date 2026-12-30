"""Blender skin authoring helpers. Centimeters, -X forward, -Y toward camera."""
from math import cos, sin, pi, tau
from collections import defaultdict
from functools import lru_cache
from fabrics import Fabric, TEXTILES
import bpy
from mathutils import Vector as V

SIDES = [(-1, 'Near'), (1, 'Far')]
UP, ACROSS, FRONT = V((0,0,1)), V((0,1,0)), V((-1,0,0))
IVORY, HORN, INK, GUM = 0xffdfa2, 0x614133, 0x1d192e, 0x4a1429
GOLD, STEEL = (0xf0ae44,.53,.52,0.), (0x7492aa,.61,.49,0.)
SUN, ICE, FIRE = (0xffb420,.64,0.,1.6), (0x7cf5e7,.68,0.,1.14), (0xff5428,.67,0.,1.64)


@lru_cache(None)
def pigment(paint):
    code, rough, metal, glow = paint if isinstance(paint, tuple) else (paint,.87,0.,0.)
    rgb = V([((code >> shift & 255)/255.)**2.2 for shift in (16,8,0)])
    return rgb, (rough,metal,glow,.12+.23*metal)


def blend(a,b,t):
    return {a:1-t,b:t}


class Coat(tuple):
    """An authored finish that survives tinting, still a four-component paint."""
    def __new__(cls, role, paint):
        value = super().__new__(cls, paint if isinstance(paint, tuple) else (paint,.87,0.,0.))
        value.role = role
        return value


class Textile(Coat):
    """Declare the surface where the cloth is cut. Hair or armour can share its dye."""
    def __new__(cls, role, paint):
        cut = role if isinstance(role, Fabric) else None
        if cut:
            role = cut.name
        if role not in TEXTILES:
            raise ValueError(f'Expected a textile finish, got {role!r}')
        value = super().__new__(cls, role, paint)
        value.cut = cut
        value.dye = paint  # A crest, lock of hair or shield can borrow the unfabricated colour.
        return value


class Skin:
    def __init__(self,name):
        self.name = name
        self.substrate = 'Skin'
        self.materials = {IVORY:'Bone', HORN:'Horn', GUM:'Skin', GOLD:'Gold', STEEL:'Steel',
                          SUN:'Rune', ICE:'Rune', FIRE:'Rune'}
        self.roles = []
        self.cuts = {}
        self.coords, self.faces, self.colors, self.finish = [], [], [], []
        self.influences = defaultdict(list)
        self.bones = {}
        self.bone('Root',(0,0,0),(0,0,24),None)
        # Fixed reference for FBX size and axis conversion, independent of posture.
        self.bone('Forward',(-100,0,0),(-117,0,0),'Root')

    def bone(self, name, start, end, parent='Body'):
        assert name not in self.bones and (not parent or parent in self.bones), (name,parent)
        assert (V(start)-V(end)).length>.1
        self.bones[name]=(V(start),V(end),parent)
        return name

    def pivot(self,name,start,parent='Body'):
        return self.bone(name,start,V(start)+UP*9,parent)

    def material(self, paint, fallback=None):
        if isinstance(paint, Coat):
            return paint.role
        return self.materials.get(paint, fallback or self.substrate)

    def vertex(self,pos,paint,binding,light=1.):
        idx=len(self.coords)
        self.coords.append(pos)
        rgb,finish=pigment(paint)
        tint=rgb*light
        self.colors.extend((*tint,1.))
        self.finish.append(finish)
        self.roles.append(self.material(paint))
        if isinstance(paint, Textile) and paint.cut:
            self.cuts[idx] = paint.cut
        if isinstance(binding,str):
            self.influences[(binding,1.)].append(idx)
        else:
            assert abs(sum(binding.values())-1)<.0001
            for key,w in binding.items():
                if w>0:
                    self.influences[(key,round(w,4))].append(idx)
        return idx

    def coat_since(self, start, role):
        self.roles[start:] = [role] * (len(self.roles)-start)

    def band(self,start,count):
        for i in range(count):
            a=start+i
            b=start+(i+1)%count
            self.faces.append((a,b,b+count,a+count))

    def oval(self,binding,center,size,paint,angle=0.,n=16):
        # Single pole vertices avoid slivers when the silhouette is backlit.
        origin=V(center)
        x=V((cos(angle),0,sin(angle)))*size[0]
        y=ACROSS*size[1]
        z=V((-sin(angle),0,cos(angle)))*size[2]
        pole=self.vertex(origin-z,paint,binding,.59)
        h=n//2+1
        for j in range(1,h):
            t=pi*(j/h-.5)
            start=len(self.coords)
            for k in range(n):
                a=tau*k/n
                v=origin+z*sin(t)+(x*cos(a)+y*sin(a))*cos(t)
                self.vertex(v,paint,binding,.93+.27*sin(t)+.045*cos(a*4+t*2))
            if j>1:
                self.band(start-n,n)
        top=self.vertex(origin+z,paint,binding,1.24)
        for i in range(n):
            k=(i+1)%n
            self.faces.append((pole,pole+1+k,pole+1+i))
            self.faces.append((top,top-n+i,top-n+k))

    def sweep(self,binding,points,radii,paint,n=12,steps=3,axis=ACROSS):
        """Parallel-transport rings. A bone list blends adjacent control rows."""
        p=[V(a) for a in points]
        r=[V(a if isinstance(a,tuple) else (a,a)) for a in radii]
        assert len(p)==len(r)
        if isinstance(binding,list):
            assert len(binding)==len(p)
        def sample(a,i,t):
            x,y,z,w=a[max(0,i-1)],a[i],a[i+1],a[min(i+2,len(a)-1)]
            return y+.5*t*((z-x)+t*((2*x-5*y+4*z-w)+t*(-x+3*y-3*z+w)))
        guide=[]
        for i in range(len(p)-1):
            for j in range(steps):
                u=j/steps
                bones=binding
                if isinstance(binding,list):
                    bones=binding[i] if binding[i]==binding[i+1] else blend(binding[i],binding[i+1],u)
                guide.append((sample(p,i,u),sample(r,i,u),bones))
        guide.append((p[-1],r[-1],binding[-1] if isinstance(binding,list) else binding))
        first=len(self.coords)
        a=axis.copy()
        for i,(v,radius,weight) in enumerate(guide):
            d=(guide[min(i+1,len(guide)-1)][0]-guide[max(0,i-1)][0]).normalized()
            if abs(a.dot(d))>.998:
                a=UP if abs(d.z)<.89 else FRONT
            b=d.cross(a).normalized()
            a=b.cross(d).normalized()
            start=len(self.coords)
            for k in range(n):
                t=k*tau/n
                off=a*(max(.18,radius.x)*cos(t))+b*(max(.18,radius.y)*sin(t))
                self.vertex(v+off,paint,weight,.94+.23*off.normalized().z+.046*sin(t*3+i*.36))
            if i: self.band(start-n,n)
        self.faces.append(tuple(reversed(range(first,first+n))))
        self.faces.append(tuple(range(start,start+n)))

    def horn(self,bone,root,bow,tip,width,paint=IVORY,n=10):
        first = len(self.roles)
        self.sweep(bone,[root,bow,tip],[width,.63*width,.22],paint,n=n,steps=4)
        self.coat_since(first, self.material(paint, 'Horn'))

    def eye(self,bone,center,s,paint=SUN,size=1.,pupil=True):
        first = len(self.roles)
        o=V(center)
        def mass(delta,r,col):
            self.oval(bone,o+V(delta)*size,V(r)*size,col,.23,16)
        mass((0,0,0),(14,6,9),INK)
        mass((-1,3*s,.2),(11.5,5,5.6),paint)
        if pupil:
            mass((-4,8*s,.1),(2.3,1.4,4.8),INK)
            mass((-6,9*s,2.3),(1.45,1,1.3),IVORY)

        self.coat_since(first, 'Crystal')

    def blade(self,bone,root,mid,tip,width,paint,edge,normal=ACROSS):
        # Curved tapered membrane with a raised painted midrib.
        a,b,c=map(V,(root,mid,tip))
        for i in range(17):
            u=i/16
            p=a*(1-u)**2+b*2*u*(1-u)+c*u*u
            d=((b-a)*(1-u)+(c-b)*u).normalized()
            side=d.cross(normal).normalized()
            w=width*(.012+sin(pi*u)**.84)
            idx=len(self.coords)
            for j in range(-2,3):
                self.vertex(p+side*(w*j/2)+normal*(w*.22*(1-abs(j/2))),paint,bone,.74+.28*u+.13*j)
            if i:
                for j in range(4):
                    v=idx+j
                    self.faces.append((v-5,v-4,v+1,v))
        self.sweep(bone,[a,(a+2*b+c)*.25+normal*width*.2,c],[width*.17,width*.08,.26],edge,n=7,steps=6)

    def coat(self, data, color):
        from .varnish import coat_mesh
        coat_mesh(data, color, self.colors, self.finish, self.roles, self.cuts)

    def export(self,folder,index):
        scene=bpy.context.scene
        collection=bpy.data.collections.new(self.name)
        scene.collection.children.link(collection)
        data=bpy.data.meshes.new(self.name)
        data.from_pydata(self.coords,[],self.faces)
        data.update()
        assert not data.validate(), self.name
        data.polygons.foreach_set('use_smooth',[True]*len(data.polygons))
        mesh=bpy.data.objects.new(self.name,data)
        collection.objects.link(mesh)
        color=data.color_attributes.new(name='Dye',type='FLOAT_COLOR',domain='CORNER')
        data.color_attributes.active_color=color
        self.coat(data, color)
        skeleton=bpy.data.armatures.new(self.name+' bones')
        rig=bpy.data.objects.new('Armature',skeleton)
        collection.objects.link(rig)
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active=rig
        rig.select_set(True)
        rig.show_in_front=True
        skeleton.display_type='OCTAHEDRAL'
        bpy.ops.object.mode_set(mode='EDIT')
        for key,(a,b,parent) in self.bones.items():
            bone=skeleton.edit_bones.new(key)
            bone.head=a
            bone.tail=b
            if parent: bone.parent=skeleton.edit_bones[parent]
        bpy.ops.object.mode_set(mode='OBJECT')
        groups={key:mesh.vertex_groups.new(name=key) for key in self.bones}
        for (key,strength),vertices in self.influences.items():
            groups[key].add(vertices,strength,'REPLACE')
        mesh.parent=rig
        mesh.modifiers.new('Skin','ARMATURE').object=rig
        mesh.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(folder/(self.name+'.fbx')),use_selection=True,
            # The tiny cap polygons on the Mouth's overlapping plates fail
            # FBX SDK tessellation. Keep the editable quads and send Blender's
            # exact triangles to Unreal for this mesh.
            use_triangles=self.name=='MouthUnending',
            object_types={'ARMATURE','MESH'},add_leaf_bones=False,bake_anim=False,
            mesh_smooth_type='FACE',apply_unit_scale=True,colors_type='LINEAR',axis_forward='-Y',axis_up='Z')
        rig.name=self.name+' rig'
        rig.location=(420*(index%5),0,-400*(index//5))
        print(self.name,len(self.coords),'vertices,',len(self.bones),'bones',flush=True)
