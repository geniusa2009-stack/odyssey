"""Construction tools in metres. Each module exports as one weighted skeletal mesh."""
from math import cos,sin,pi
from mathutils import Vector,Matrix
import bpy
import numpy as np
from anatomy import indices,normalize
from surface import DYE

def armature(human,collection):
    data=bpy.data.armatures.new('SKEL_Odyssey')
    rig=bpy.data.objects.new('Armature',data)
    collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for name,(head,tail,parent,roll) in human.bones.items():
        bone=data.edit_bones.new(name)
        bone.head=head
        bone.tail=tail
        bone.roll=roll
        assert bone.length>.0002,name
    for name,(_,_,parent,_) in human.bones.items():
        if parent:
            data.edit_bones[name].parent=data.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT')
    return rig

class Part:
    def __init__(self, name):
        self.name=name
        self.pos=[]
        self.faces=[]
        self.uv=[]
        self.w=[]
        self.dye=[]
        self.flat=[]
        self.mat=[]
        self.shapes={}

    def point(self, p, weights):
        self.pos.append(Vector(p))
        self.w.append({weights:1.} if isinstance(weights,str) else normalize(weights))
        assert self.w[-1],(p,self.name)
        return len(self.pos)-1

    def polygon(self, ids, finish, uvs=None, flat=False):
        self.faces.append(ids)
        self.dye.append(finish)
        self.mat.append('Suit' if finish in DYE else finish)
        self.flat.append(flat)
        if uvs is None:
            pts=[self.pos[i] for i in ids]
            normal=(pts[1]-pts[0]).cross(pts[2]-pts[0])
            axis=max(range(3),key=lambda k:abs(normal[k]))
            uvs=[(p[(axis+1)%3]*2,p[(axis+2)%3]*2) for p in pts]
        self.uv.extend(uvs)

    def surface(self, points,uv,faces,weights,finish):
        mapping={i:self.point(points[i],weights if isinstance(weights,str) else weights[i]) for i in indices(faces)}
        for face in faces:
            color=finish(face) if callable(finish) else finish
            self.polygon([mapping[i] for i,t in face],color,[uv[t] for i,t in face] if uv else None)
        return mapping

    def tube(self, path, radii, weights, finish, steps=12, ref=(1,0,0), close=True):
        # Elliptical or circular sections, parallel transverse axes along the sweep.
        prev=None
        for k,center in enumerate(path):
            d=(Vector(path[min(k+1,len(path)-1)])-Vector(path[max(k-1,0)])).normalized()
            guide=Vector(ref)
            if abs(guide.dot(d))>.974:
                guide=Vector((0,1,0))
            v=d.cross(guide).normalized()
            u=v.cross(d)
            r=radii[k] if isinstance(radii,list) else radii
            a,b=r if isinstance(r,tuple) else (r,r)
            ring=[self.point(Vector(center)+u*(a*cos(j*2*pi/steps))+v*(b*sin(j*2*pi/steps)),
                 weights[k] if isinstance(weights,list) else weights) for j in range(steps)]
            color=finish[k-1] if isinstance(finish,list) else finish
            if prev:
                for j in range(steps):
                    n=(j+1)%steps
                    self.polygon([prev[j],prev[n],ring[n],ring[j]],color)
            elif close:
                self.polygon(ring[::-1],color,flat=True)
            prev=ring
        if close:
            self.polygon(prev,color,flat=True)

    def panel(self, p, dims, w, color, bevel=.006, rotation=None):
        # Extruded rounded rectangle with a rolled rim. Front points towards -Y.
        x,y,z=(v*.5 for v in dims)
        r=min(bevel,.85*x,.85*z)
        edge=min(r*.48,y*.6)
        prev=None
        for depth,inset in [(-y,edge),(-y+edge,0),(y-edge,0),(y,edge)]:
            ring=[]
            for k,(sx,sz) in enumerate([(1,1),(-1,1),(-1,-1),(1,-1)]):
                for j in range(3):
                    t=(k+j/2)*pi*.5
                    v=Vector(((x-r)*sx+(r-inset)*cos(t),depth,(z-r)*sz+(r-inset)*sin(t)))
                    ring.append(self.point(Vector(p)+(rotation@v if rotation else v),w))
            if prev is not None:
                for j in range(12):
                    n=(j+1)%12
                    self.polygon([prev[n],prev[j],ring[j],ring[n]],color,flat=True)
            else:
                self.polygon(ring,color,flat=True)
            prev=ring
        self.polygon(prev[::-1],color,flat=True)

    def finish(self,rig,materials,collection):
        mesh=bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.pos,[],self.faces)
        mesh.update()
        ob=bpy.data.objects.new(self.name,mesh)
        collection.objects.link(ob)
        layers=mesh.uv_layers.new(name='UVMap')
        layers.data.foreach_set('uv',np.array(self.uv,dtype=np.float32).ravel())
        slots=list(dict.fromkeys(self.mat))
        for s in slots:
            mesh.materials.append(materials[s])
        colors=mesh.color_attributes.new(name='Finish',type='BYTE_COLOR',domain='CORNER')
        for i,f in enumerate(mesh.polygons):
            f.material_index=slots.index(self.mat[i])
            f.use_smooth=not self.flat[i]
            rgba=(*DYE.get(self.dye[i],(1,1,1)),.72 if self.dye[i]=='Steel' else .015)
            for j in f.loop_indices:
                colors.data[j].color=rgba
        groups={b.name:ob.vertex_groups.new(name=b.name) for b in rig.data.bones}
        for i,weights in enumerate(self.w):
            for n,v in weights.items():
                groups[n].add([i],v,'REPLACE')
        if self.shapes:
            ob.shape_key_add(name='Basis')
            for name, offsets in self.shapes.items():
                key=ob.shape_key_add(name=name,from_mix=False)
                for i,offset in offsets.items():
                    key.data[i].co+=Vector(offset)
        ob.modifiers.new('Shared deformation','ARMATURE').object=rig
        ob.parent=rig
        return ob
