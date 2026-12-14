"""Inspect assembly, individual modules and swept envelopes on disk."""
import bpy,json,sys,math,hashlib
from pathlib import Path
from mathutils import Vector as V,Matrix
from mathutils.bvhtree import BVHTree
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Source'))
import walker as m
master=root/'ODYSSEY_Spider_G1_Master.blend'
bpy.ops.wm.open_mainfile(filepath=str(master))
s=json.loads((root/'Checks/Assembly.json').read_bytes())
wanted='BODY CABIN GLASS LIMB_FL LIMB_FR LIMB_RL LIMB_RR WHEELS ACTUATORS JOINTS SUSPENSION STEERING INTERIOR SEATS SENSORS LIGHTS PAYLOAD COLLISION LODS'.split()
assert all(bpy.data.collections.get(k) and len(bpy.data.collections[k].all_objects) for k in wanted)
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
    assert len(group)==36 and sum(len(o.data.loop_triangles) for o in group)==s['triangles'][i]
    assert sum(len(o.material_slots) for o in group)==s['sections'][i]
    for k in s['parts']:assert (root/'Interchange'/('LOD%d'%i)/('SM_SP1_'+k+'.fbx')).is_file()

def tree(k,world=None):
    o=objects[k]
    xf=o.matrix_world if world is None else world
    return BVHTree.FromPolygons([xf@v.co for v in o.data.vertices],[tuple(f.vertices) for f in o.data.polygons])
hull={k:tree(k) for k in ('Cabin','Port','Console','Sled','Cassette')}
glazing=[tree(k) for k in ('Windows','PortGlass')]
errors=[]
sight={}
for seat in [-.53,.53]:
    eye=V((seat,.23,m.FLOOR+1.35))
    for name,d in [('bow',(0,1,0)),('grade',(0,1,-.475)),('oblique',(seat,1,-.15)),('side',(seat,0,0))]:
        h=min((b.ray_cast(eye,V(d))[3] or 99) for b in glazing)
        sight[str(seat)+name]=round(h,3)
        if h>3:errors.append((seat,name,'glass'))
        for k,b in hull.items():
            if b.ray_cast(eye,V(d),h)[0]:errors.append((seat,name,k))

samples=0
travel=[]
angles=[]
for i in range(4):
    def part(k):return objects[k+str(i)]
    for h,dx,dy,dz in [(1.14,0,0,0),(.70,0,0,0),(1.53,0,.085,0),(1.51,0,.095,.4),(1.51,0,.095,-.38),
                   (1.39,.91,.04,.82),(1.39,.01,.04,.85),(1.28,.96,.052,.164),(1.28,.16,.052,0)]:
        poses=m.pose(i,h,dx,dy,dz)
        a,b,c=[poses[x][0] for x in ('Upper','Lower','Wheel')]
        tip=c+V((.642 if i%2==0 else -.642,0,.216))
        angle=math.degrees((a-b).angle(tip-b))
        stroke=(poses['Rod'][0]-poses['Barrel'][0]).length
        if not .75<=stroke<=1.36:errors.append(('actuator',i,h,stroke))
        angles.append(angle);travel.append(stroke)
        if not (abs((a-b).length-m.L1)<.002 and abs((b-tip).length-m.L2)<.002):errors.append(('reach',i,h,dx))
        def at(k,turn=0):
            v=poses[k]
            return tree(k+str(i),Matrix.LocRotScale(v[0],Matrix.Rotation(turn*m.DEG,3,'Z')@v[1],v[2] if len(v)>2 else None))
        lower=at('Lower')
        for k in ('Cabin','Port','Sled','Console'):
            if hull[k].overlap(lower):errors.append(('link',i,k,h,dx))
        for turn in (-23,0,23) if not dx else (0,):
            wheel=at('Wheel',turn)
            if lower.overlap(wheel):errors.append(('tire',i,h,dx,dz,turn))
            if any(b.overlap(wheel) for b in hull.values()):errors.append(('body',i,h,turn))
            samples+=1
    if abs(min((part('Wheel').matrix_world@v.co).z for v in part('Wheel').data.vertices))>.006:errors.append(('wheel radius',i))
# Also test the actual world poses exported by qualification. Independently
# check the moving axes after FBX basis conversion, including folded links.
import playback as pb
pb.scene_from_actor=Matrix.Translation((0,0,m.R)) @ Matrix.Scale(.01,4) @ pb.B
replayed={}
for frame in ('Crawl','Step','Trench'):
    path=root/'Checks'/(frame+'.csv')
    if not path.exists():continue
    xf={k:pb.module(t,k in m.stock) for k,t in pb.read_trace(path)['module'].items()}
    residual=[]
    for i in range(4):
        tag=str(i)
        upper,lower,wheel,hub,ram,rod=[xf[k+tag] for k in ('Upper','Lower','Wheel','Knuckle','Barrel','Rod')]
        def close(a,b):residual.append((a-b).length)
        close(upper @ V((0,m.L1,0)),lower.translation)
        close(lower @ V((0,m.L2,0)),hub @ V((-.642,0,.216)))
        close(hub.translation,wheel.translation)
        close(upper @ V((0,.115,-.228)),ram.translation)
        close(lower @ V((0,.397,-.228)),rod.translation)
        span=(rod.translation-ram.translation).length
        close(ram @ V((0,span,0)),rod.translation)
        close(rod @ V((0,span,0)),ram.translation)
        tire=tree('Wheel'+tag,wheel)
        strut=tree('Lower'+tag,lower)
        if strut.overlap(tire) or any(x.overlap(tire) or x.overlap(strut) for x in hull.values()):
            errors.append(('replay',frame,tag))
    replayed[frame]={'trace_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
                     'max_joint_error_mm':round(1000*max(residual),6),'limbs':4}
    if max(residual)>.0005:errors.append(('connection',frame,max(residual)))
report=dict(replayed=replayed,collections=wanted,sha256=hashlib.sha256(master.read_bytes()).hexdigest(),sightlines_m=sight,wheel_cases=samples,
            actuator_eye_span_m=[min(travel),max(travel)],joint_degrees=[min(angles),max(angles)],contacts=errors,
            module_count=len(s['instances']),lods=4)
print('SPIDER ENVELOPE',str(report)[:1115])
(root/'Checks/Geometry.json').write_text(json.dumps(report,indent=2)+'\n')
assert not errors
