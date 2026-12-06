"""Small dimensioned mesh primitives for the Explorer. All coordinates are Blender metres."""
import math
from itertools import product

import bpy
import bmesh
from mathutils import Vector

X, Y, Z = (Vector(v) for v in [(1, 0, 0), (0, 1, 0), (0, 0, 1)])
ZERO = Vector((0, 0, 0))
DEG = math.pi / 180


class Part:
    def __init__(self, name, collection, lod, pivot=(0, 0, 0)):
        self.name, self.collection, self.lod = name, collection, lod
        self.pivot = Vector(pivot)
        self.vertices, self.faces, self.slots, self.smooth = [], [], [], []
        self.colliders = []
        self.motion = None

    def solid(self, vertices, faces, material, smooth=False):
        start = len(self.vertices)
        self.vertices.extend(Vector(v) - self.pivot for v in vertices)
        for face in faces:
            self.faces.append(tuple(start + i for i in face))
            self.slots.append(material)
            self.smooth.append(smooth)

    def prism(self, front, back, mat):
        n = len(front)
        self.solid(list(front) + list(back), [tuple(range(n)), tuple(reversed(range(n, 2*n)))] +
                   [(i, (i+1)%n, (i+1)%n+n, i+n) for i in range(n)], mat)

    def box(self, c, size, mat, bevel=.025, basis=(X, Y, Z), collide=False):
        c = Vector(c)
        h = [s/2 for s in size]
        u,v,w = basis
        def pos(xyz):
            return c + u*xyz[0] + v*xyz[1] + w*xyz[2]
        corners = list(product((-1,1), repeat=3))
        if collide:
            self.hull([pos([s[i]*h[i] for i in range(3)]) for s in corners])
        b = min(bevel, min(h)*.6) if self.lod < 2 else 0
        if not b:
            verts = [pos([s[i]*h[i] for i in range(3)]) for s in corners]
            self.solid(verts, [(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)], mat)
            return
        verts, faces, idx = [], [], {}
        for s in corners:
            for a in range(3):
                idx[(s,a)] = len(verts)
                verts.append(pos([s[i]*(h[i] if i==a else h[i]-b) for i in range(3)]))
            faces.append(tuple(idx[(s,i)] for i in range(3)))
        for a in range(3):
            others = [(a+1)%3,(a+2)%3]
            for sign in (-1,1):
                ids = []
                for i,j in ((-1,-1),(1,-1),(1,1),(-1,1)):
                    s = [sign,sign,sign]
                    s[others[0]],s[others[1]]=i,j
                    ids.append(idx[tuple(s),a])
                faces.append(tuple(ids))
            for i,j in product((-1,1),repeat=2):
                s = [1,1,1]
                s[others[0]],s[others[1]]=i,j
                s[a]=-1
                p=tuple(s)
                s[a]=1
                q=tuple(s)
                faces.append((idx[p,others[0]],idx[q,others[0]],idx[q,others[1]],idx[p,others[1]]))
        self.solid(verts,faces,mat)

    def hull(self, points):
        self.colliders.append([tuple(Vector(p)-self.pivot) for p in points])

    def lathe(self, origin, axis, profile, mat, sides=None, closed=False):
        d = Vector(axis).normalized()
        base = X if abs(d.dot(X)) < .88 else Y
        u = d.cross(base).normalized()
        v = d.cross(u)
        n = sides or [32,20,12,8][self.lod]
        o = Vector(origin)
        pts = [o+d*h+(u*math.cos(i*2*math.pi/n)+v*math.sin(i*2*math.pi/n))*r
               for h,r in profile for i in range(n)]
        faces = []
        for k in range(len(profile) if closed else len(profile)-1):
            after = (k+1)%len(profile)
            for i in range(n):
                j = (i+1)%n
                faces.append((k*n+i,k*n+j,after*n+j,after*n+i))
        if not closed:
            faces += [tuple(reversed(range(n))),tuple(range(len(pts)-n,len(pts)))]
        self.solid(pts, faces, mat)

    def rod(self, a, b, r, mat, sides=None, r2=None):
        a,b=Vector(a),Vector(b)
        self.lathe(a,b-a,[(0,r),((b-a).length,r if r2 is None else r2)],mat,sides)

    def beam(self, a, b, width, thick, mat, normal=None):
        a,b=Vector(a),Vector(b)
        d=(b-a).normalized()
        hint=Vector(normal) if normal is not None else (Z if abs(d.dot(Z))<.9 else X)
        u=d.cross(hint).normalized()
        self.box((a+b)*.5,(width,thick,(b-a).length),mat,min(thick*.22,.025),(u,d.cross(u),d))

    def label(self, txt, center, right, up, size, mat, align="CENTER"):
        curve=bpy.data.curves.new("inscription","FONT")
        curve.body=txt
        curve.size=size
        curve.align_x=align
        curve.align_y="CENTER"
        curve.resolution_u=2 if self.lod<2 else 1
        obj=bpy.data.objects.new("typeset",curve)
        bpy.context.scene.collection.objects.link(obj)
        mesh=obj.to_mesh()
        o=Vector(center)
        points=[o + right*v.co.x + up*v.co.y for v in mesh.vertices]
        mesh.calc_loop_triangles()
        faces=[]
        for triangle in mesh.loop_triangles:
            i,j,k=triangle.vertices
            if (points[j]-points[i]).cross(points[k]-points[i]).length>2e-11:
                faces.append((i,j,k))
        self.solid(points,faces,mat)
        obj.to_mesh_clear()
        bpy.data.objects.remove(obj,do_unlink=True)
        bpy.data.curves.remove(curve)

    def finish(self, collection, palette):
        mesh=bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.vertices,[],self.faces)
        names=list(dict.fromkeys(self.slots))
        for name in names:
            mesh.materials.append(palette[name])
        mapping={s:i for i,s in enumerate(names)}
        mesh.polygons.foreach_set("material_index",[mapping[s] for s in self.slots])
        bm=bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces[:])
        # Smooth only shallow transitions, retaining sharp faces on machined edges.
        for e in bm.edges:
            if e.is_manifold:
                e.smooth=e.calc_face_angle(0.0)<24*DEG
        for f in bm.faces:
            f.smooth=len(f.verts)==4 and all(e.is_manifold for e in f.edges)
        bm.to_mesh(mesh)
        bm.free()
        # Metric box projection. All shared finishes tile, and markings are real geometry.
        uv=mesh.uv_layers.new(name="Surface_m")
        for face in mesh.polygons:
            n=face.normal
            axis=max(range(3),key=lambda i:abs(n[i]))
            for li in face.loop_indices:
                p=mesh.vertices[mesh.loops[li].vertex_index].co + self.pivot
                uv.data[li].uv=(p[(axis+1)%3],p[(axis+2)%3])
        mesh.update()
        obj=bpy.data.objects.new(self.name if self.lod==0 else f"{self.name}_LOD{self.lod}",mesh)
        collection.objects.link(obj)
        obj.location=self.pivot
        return obj
