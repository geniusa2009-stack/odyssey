"""Inspect assembly, individual modules and swept envelopes on disk."""
import bpy,json,sys,math,hashlib
from pathlib import Path
from mathutils import Vector as V,Matrix
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Source'))
import scout as m
master=root/'ODYSSEY_Mantis_G1_Master.blend'
bpy.ops.wm.open_mainfile(filepath=str(master))
s=json.loads((root/'Checks/Assembly.json').read_bytes())
assert not bpy.data.libraries
assert not [i.name for i in bpy.data.images if i.source=='FILE' and not i.packed_file and not Path(bpy.path.abspath(i.filepath)).is_file()]
objects=bpy.data.objects
assert len([k for k in objects if k.name.startswith('UCX_')])==len(s['colliders'])
for i in range(4):
    suffix='_LOD%d'%i if i else ''
    group=[objects[k+suffix] for k,*_ in s['instances']]
    for ob in group:
        ob.data.calc_loop_triangles()
        assert ob.type=='MESH' and all(math.isfinite(d) and d>0 for d in ob.dimensions)
        assert all(x.material for x in ob.material_slots)
    assert len(group)==35 and sum(len(o.data.loop_triangles) for o in group)==s['triangles'][i]
    assert sum(len(o.material_slots) for o in group)==s['sections'][i]
    for k in s['parts']:assert (root/'Interchange'/('LOD%d'%i)/('SM_MT1_'+k+'.fbx')).is_file()

def tree(k,world=None):
    o=objects[k]
    xf=o.matrix_world if world is None else world
    return BVHTree.FromPolygons([xf@v.co for v in o.data.vertices],[tuple(f.vertices) for f in o.data.polygons])
hull={k:tree(k) for k in ('Fuselage','Gullwing','Console','Beacons','Optics')}
glass=[tree(k) for k in ('Windshield','CanopyGlass')]
eye=V((0,m.SEAT+.02,m.FLOOR+1.35))
rays={}
errors=[]
for name,d in [('forward',(0,1,0)),('terrain',(0,1,-.397)),('side_l',(-1,0,0)),('side_r',(1,0,0)),('quarter_l',(-.48,1,0)),('quarter_r',(.48,1,0))]:
    h=[b.ray_cast(eye,V(d)) for b in glass]
    distance=min([v[3] for v in h if v[0]] or [99])
    if distance>3:errors.append(('glass',name))
    for k,surf in hull.items():
        hit=surf.ray_cast(eye,V(d),distance)
        if hit[0]:errors.append((name,k,tuple(round(t,3) for t in hit[0])))
    rays[name]=round(distance,4)

def clash(k,xf,surfaces,desc):
    obj=tree(k,xf)
    for name,b in surfaces.items():
        overlaps=b.overlap(obj)
        if overlaps:
            f=objects[name].data.polygons[overlaps[0][0]]
            xyz=objects[name].matrix_world@f.center
            errors.append((desc,k,name,len(overlaps),tuple(round(t,3) for t in xyz)))

for i in range(4):
    w='Wheel%d'%i
    ob=objects[w]
    assert abs(min((ob.matrix_world@v.co).z for v in ob.data.vertices))<.005
    for angle in (-27,-13,0,13,27):
        for stroke in (-.127,0,.055,.108):
            xf=Matrix.Translation((0,0,stroke))@ob.matrix_world@Matrix.Rotation(angle*m.DEG,4,'Z')
            clash(w,xf,hull,(angle,stroke))
    sign=1 if i%2 else -1
    # Include moving and fixed guide bearings separately. The guide surfaces mate by design.
    rotor='Impeller%d'%i
    duct='Duct%d'%i
    for t in (0,.2,.4,.6,.8,1):
        xf=Matrix.Translation((sign*t*(m.OPEN-m.POD),0,0))@objects[rotor].matrix_world
        clash(rotor,xf,hull,t)
        assert abs(xf.translation.x)-.493>.728
    assert m.OPEN-.59>1.99
    # The rotating blade tips must remain inside the liner when spun up.
    assert max(math.hypot(v.co.x,v.co.y) for v in objects[rotor].data.vertices)<.497
    assert abs(objects[duct].matrix_world.translation.x-objects[rotor].matrix_world.translation.x)<.0001
print('SIGHT',rays,'CONTACTS',len(errors),errors[:12])
assert not errors,errors[-4:]
info={'sha256':hashlib.sha256(master.read_bytes()).hexdigest(),'sightlines_m':rays,'steer_deg':27,'wheel_cases':80,
      'rotor_slide_cases':24,'module_count':len(s['instances']),'lods':4,'contacts':errors,'open_track_m':m.OPEN*2}
(root/'Checks/Geometry.json').write_text(json.dumps(info,indent=2)+'\n')
