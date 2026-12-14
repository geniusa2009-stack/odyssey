"""Blender background geometry QA for the completed derivative. Does not save a master."""
import bpy, json, math, hashlib
from pathlib import Path
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[1]
spec=json.loads((root/'Checks/Assembly.json').read_text())
master=root/'ODYSSEY_Nomad_G3_Master.blend'
assert spec['source']==hashlib.sha256((root.parent/'G2/ODYSSEY_Nomad_G2_Master.blend').read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(master))
objects=bpy.data.objects
assert not bpy.data.libraries
assert not [i.name for i in bpy.data.images if i.source=='FILE' and not i.packed_file and not Path(bpy.path.abspath(i.filepath)).is_file()]
assert len([o for o in objects if o.name.startswith('UCX_')])==len(spec['colliders'])
keys={row[0] for row in spec['instances']}
for lod in range(4):
    suf='_LOD%d'%lod if lod else ''
    pieces=[objects[k+suf] for k in keys]
    assert len(pieces)==32 and all(o.type=='MESH' and all(s.material for s in o.material_slots) for o in pieces)
    assert all(math.isfinite(d) and d>0 for o in pieces for d in o.dimensions)
    for ob in pieces:ob.data.calc_loop_triangles()
    assert sum(len(o.data.loop_triangles) for o in pieces)==spec['triangles'][lod]
    assert sum(len(o.material_slots) for o in pieces)==spec['sections'][lod]
def bvh(ob,transform):
    mesh=ob.data
    return BVHTree.FromPolygons([transform@v.co for v in mesh.vertices],[tuple(p.vertices) for p in mesh.polygons])
cabin=['Coachwork','Dock','FlightDeck','Lab','PortHatch','Science']
fixed={k:bvh(objects[k],objects[k].matrix_world) for k in cabin}
glass=objects['Panorama']
pan=bvh(glass,glass.matrix_world)
rays={}
for side in (-1,1):
    eye=Vector((side*.76,1.26,2.35))
    for label,d in [('ahead',(0,1,0)),('corner',(.74*side,.67,0)),('side',(side,0,0)),('terrain',(0,1,-.285))]:
        hit=pan.ray_cast(eye,Vector(d))
        assert hit[0] is not None and all(b.ray_cast(eye,Vector(d),hit[3])[0] is None for b in fixed.values()),(side,label)
        rays[('driver_' if side<0 else 'passenger_')+label]=round(hit[3],4)
heights=[];contacts=[]
for i in range(4):
    wheel=objects['Wheel%d'%i]
    low=min((wheel.matrix_world@v.co).z for v in wheel.data.vertices)
    assert abs(low)<.004
    heights.append(round(low,5))
    for turn in (-28,-16,0,16,28):
        for rise in (-.18,0,.08,.15):
            m=Matrix.Translation((0,0,rise))@wheel.matrix_world@Matrix.Rotation(math.radians(turn),4,'Z')
            test=bvh(wheel,m)
            for name,surface in fixed.items():
                pairs=surface.overlap(test)
                if pairs:
                    contacts.append([i,turn,rise,name,len(pairs)])
                    if i in (0,2) or name in ("Lab","FlightDeck","Dock"):
                        ob=objects[name]; data=ob.data
                        faces=[data.polygons[j] for j,_ in pairs]
                        def ranges(ps):
                            return tuple((round(min(k[n] for k in ps),3),round(max(k[n] for k in ps),3)) for n in range(3))
                        points=[ob.matrix_world@data.vertices[v].co for face in faces for v in face.vertices]
                        tread=[m@wheel.data.vertices[v].co for _,j in pairs for v in wheel.data.polygons[j].vertices]
                        print('HIT',i,turn,rise,name,set(data.materials[face.material_index].name for face in faces),ranges(points),ranges(tread))
print('WHEEL_CHECK',heights,rays,len(contacts),contacts[:6])
assert not contacts,contacts[:2]
out={'sha256':hashlib.sha256(master.read_bytes()).hexdigest(),'lod_checks':4,'missing':0,'glass_distance_m':rays,'wheel_low_m':heights,
     'steering_deg':[-28,-16,0,16,28],'travel_m':[-.18,0,.08,.15],'fixed_modules':cabin,'wheel_samples':80,'intersections':contacts}
(root/'Checks/Geometry.json').write_text(json.dumps(out,indent=2)+'\n')
