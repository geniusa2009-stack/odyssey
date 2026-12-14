"""Open the validated G2 file, retain its hardpoints and derive the separate G3 assembly."""
import bpy,sys,json,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(root/'Source'),str(root.parent/'G2/Source'),str(root.parent/'Source')]
from expedition import *
import mobile_finish,export_master
checks=root/'Checks'
checks.mkdir(exist_ok=True)
parent_file=root.parent/'G2/ODYSSEY_Nomad_G2_Master.blend'
before=hashlib.sha256(parent_file.read_bytes()).hexdigest()
assert before==json.loads((root.parent/'G2/Checks/Validation.json').read_text())['blender_sha256']
ref=json.loads((root.parent/'G2/Checks/Assembly.json').read_text())
bpy.ops.wm.open_mainfile(filepath=str(parent_file))
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
groups=bpy.data.collections
for obj in list(scene.objects):
    if obj.get('module') in static_displays+('Keel','Tread0','Tread1','Tread2','Tread3'):
        obj.name='Datum_'+obj.name
        obj.hide_render=True
        obj.hide_viewport=True
        obj['source_component']=obj['module']
        del obj['module']
        del obj['asset']
    elif (obj.get('asset') in ref['parts'] or obj.get('asset') in ref['inherited']) and obj.get('asset') not in keep:
        bpy.data.objects.remove(obj,do_unlink=True)
palette={m.name:m for m in bpy.data.materials}
coords={name:((j*4+2)/64,.5) for j,name in enumerate(('Ceramic','Pearl','Graphite','Thermal','Titanium','HotMetal','Rubber','Belt','Deck','Orange','Cyan','TaskLight','Amber','Screen','Glass'))}
finishes={W:([.806,.844,.853],.271,.12),G:([.029,.045,.062],.346,.467),T:([.237,.286,.337],.254,.812),B:([.014,.022,.029],.662,.016)}
for key,(rgb,r,m) in finishes.items():
    bs=palette[key].node_tree.nodes['Principled BSDF']
    bs.inputs['Base Color'].default_value=(*rgb,1)
    bs.inputs['Roughness'].default_value=r
    bs.inputs['Metallic'].default_value=m
bs=palette['Glass'].node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.12,.284,.362,1)
bs.inputs['Alpha'].default_value=.109
bs.inputs['Roughness'].default_value=.079
spec={'source':before,'inherited':keep,'finishes':finishes,'parts':{},'instances':[],'colliders':ref['colliders'],'triangles':[0]*4,'sections':[0]*4}
for lod in range(4):
    group=groups['LOD%d'%lod] if lod else None
    suffix='_LOD%d'%lod if lod else ''
    hardware={key:bpy.data.objects['Datum_'+key+suffix] for key in static_displays+('Keel','Tread0','Tread1','Tread2','Tread3')}
    parts=design(lod,hardware,list(coords))
    assembled=[r for r in stock.assembly(parts) if r[0] not in static_displays]+[r for r in ref['instances'] if r[0] in keep]
    assert len(set(r[0] for r in assembled))==len(assembled)
    if not lod:spec['instances']=assembled
    meshes={}
    for name,part in parts.items():
        ob=part.finish(group or groups[part.collection],palette)
        assert ob.name==name+suffix,ob.name
        if name.startswith('Tread') or lod>=2 or (lod==1 and name not in ('FlightDeck','Lab')):mobile_finish.apply(ob.data,palette['MobileFinish'],coords)
        ob.data.update()
        ob.data.calc_loop_triangles()
        assert len(ob.data.loop_triangles)>0,name
        spec['parts'].setdefault(name,[]).append([len(ob.data.loop_triangles),len(ob.data.materials)])
        meshes[name]=ob
        export_master.export_mesh(ob,name,lod,root/'Interchange','SM_NM3_')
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
            if key.startswith('Slide'):o.scale=(.79 if key=='Slide0' else .89,1,.18)
            if model.startswith('Tread'):
                i=int(model[-1])
                o.location+=V((.44+.305*i,0,.110+.108*i))
                o.scale.z=.32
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
rows=['// G3 derivative from ArtSource/Nomad/G3/Source/build.py. G1_ denotes an inherited module.',
      'static const FNomadPiece NomadG3Pieces[] = {']
for key,name,grp,(x,y,z),yaw in assembled:
    asset=('G1_' if name in keep else '')+name
    rows.append('    {TEXT("%s"),TEXT("%s"),%s,FVector(%.4f,%.4f,%.4f),%d},'%(key,asset,str(name in shared).lower(),y*100,x*100,(z-R)*100,yaw))
rows+=['};','']
layout=root.parents[2]/'Source/OdysseyGameplay/Private/NomadG3Layout.inl'
if not layout.exists() or layout.read_text()!='\n'.join(rows):layout.write_text('\n'.join(rows))
(checks/'Assembly.json').write_text(json.dumps(spec,indent=1)+'\n')
scene['generation']='NOMAD G3'
scene['parent_sha256']=before
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ODYSSEY_Nomad_G3_Master.blend'),compress=True)
assert before==hashlib.sha256(parent_file.read_bytes()).hexdigest()
export_master.verify(root,'G3','SM_NM3_',False)
print('G3 BUDGET',spec['triangles'],spec['sections'])
