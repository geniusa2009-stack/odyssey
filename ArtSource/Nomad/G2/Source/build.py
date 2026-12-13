"""Create a separate G2 assembly by opening the locked G1 file and retaining common hardware."""
import bpy,sys,json,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(root/'Source'),str(root.parent/'Source')]
from evolve import *
import mobile_finish,export_master
checks=root/'Checks'
checks.mkdir(exist_ok=True)
g1=root.parent/'ODYSSEY_Nomad_G1_Master.blend'
before=hashlib.sha256(g1.read_bytes()).hexdigest()
assert before==json.loads((root.parent/'Checks/Validation.json').read_text())['blender_sha256']
ref=json.loads((root.parent/'Checks/Assembly.json').read_text())
bpy.ops.wm.open_mainfile(filepath=str(g1))
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
groups=bpy.data.collections
for obj in list(scene.objects):
    if obj.get('asset') in ref['parts'] and obj.get('asset') not in keep:
        bpy.data.objects.remove(obj,do_unlink=True)
palette={m.name:m for m in bpy.data.materials}
coords={name:((j*4+2)/64,.5) for j,name in enumerate(('Ceramic','Pearl','Graphite','Thermal','Titanium','HotMetal','Rubber','Belt','Deck','Orange','Cyan','TaskLight','Amber','Screen','Glass'))}
finishes={W:([.815,.818,.795],.302,.095),G:([.042,.059,.077],.392,.468),T:([.269,.316,.342],.271,.836),B:([.026,.031,.035],.694,.018)}
for key,(rgb,r,m) in finishes.items():
    bs=palette[key].node_tree.nodes['Principled BSDF']
    bs.inputs['Base Color'].default_value=(*rgb,1)
    bs.inputs['Roughness'].default_value=r
    bs.inputs['Metallic'].default_value=m
bs=palette['Glass'].node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.19,.37,.44,1)
bs.inputs['Alpha'].default_value=.116
bs.inputs['Roughness'].default_value=.079
spec={'source':before,'inherited':keep,'finishes':finishes,'parts':{},'instances':[],'colliders':ref['colliders'],'triangles':[0]*4,'sections':[0]*4}
for lod in range(4):
    group=groups['LOD%d'%lod] if lod else None
    suffix='_LOD%d'%lod if lod else ''
    parts=evolve(lod)
    assembled=stock.assembly(parts)+[r for r in ref['instances'] if r[0] in keep]
    assert len(set(r[0] for r in assembled))==len(assembled)
    if not lod:spec['instances']=assembled
    meshes={}
    for name,part in parts.items():
        ob=part.finish(group or groups[part.collection],palette)
        assert ob.name==name+suffix,ob.name
        if lod>=2 or (lod==1 and name not in ('FlightDeck','Lab')):mobile_finish.apply(ob.data,palette['MobileFinish'],coords)
        ob.data.update()
        ob.data.calc_loop_triangles()
        assert len(ob.data.loop_triangles)>0,name
        spec['parts'].setdefault(name,[]).append([len(ob.data.loop_triangles),len(ob.data.materials)])
        meshes[name]=ob
        export_master.export_mesh(ob,name,lod,root/'Interchange','SM_NM2_')
    for key,model,grp,position,yaw in assembled:
        if model not in parts:
            o=bpy.data.objects[key+suffix]
            assert o.get('asset')==model
        else:
            o=meshes[model]
            if key!=model:
                o=o.copy()
                (group or groups[grp]).objects.link(o)
            o.name=key+suffix
            o.location=position
            o.rotation_mode='XYZ'
            o.rotation_euler=(0,0,yaw*DEG)
            if model=='Strut':o.rotation_euler.y=48*DEG;o.scale.x=1.17
            o['asset']=model
            o['module']=key
        o.data.calc_loop_triangles()
        spec['triangles'][lod]+=len(o.data.loop_triangles)
        spec['sections'][lod]+=len(o.data.materials)
        if not lod and 'Display' in key:print('DISPLAY',key,tuple(o.location),tuple(o.dimensions))
    for name in ('Wheel','Wishbone','Strut'):bpy.data.objects.remove(meshes[name],do_unlink=True)
for mesh in list(bpy.data.meshes):
    if mesh.users==0:bpy.data.meshes.remove(mesh)
rows=['// G2 derivative from ArtSource/Nomad/G2/Source/build.py. G1_ denotes an inherited module.',
      'static const FNomadPiece NomadG2Pieces[] = {']
for key,name,grp,(x,y,z),yaw in assembled:
    asset=('G1_' if name in keep else '')+name
    rows.append('    {TEXT("%s"),TEXT("%s"),%s,FVector(%.4f,%.4f,%.4f),%d},'%(key,asset,str(name in shared).lower(),y*100,x*100,(z-R)*100,yaw))
rows+=['};','']
layout=root.parents[2]/'Source/OdysseyGameplay/Private/NomadG2Layout.inl'
if not layout.exists() or layout.read_text()!='\n'.join(rows):layout.write_text('\n'.join(rows))
(checks/'Assembly.json').write_text(json.dumps(spec,indent=1)+'\n')
scene['generation']='NOMAD G2'
scene['parent_sha256']=before
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ODYSSEY_Nomad_G2_Master.blend'),compress=True)
assert before==hashlib.sha256(g1.read_bytes()).hexdigest()
export_master.verify(root,'G2','SM_NM2_',False)
print('G2 BUDGET',spec['triangles'],spec['sections'])
