"""Blender 4.5 -b -P build.py. Shared Explorer parts are references again in the engine."""
import sys,json,bpy,math
from pathlib import Path
from mathutils import Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from nomad import *
import mobile_finish
project=ROOT.parents[1]
exchange=project/'Saved/Nomad/FBX'
exchange.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.render.engine='CYCLES'
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
lib=EX/'ODYSSEY_Explorer_Master.blend'
with bpy.data.libraries.load(str(lib),link=False) as (src,dest):
    dest.materials=list(src.materials)
    dest.objects=[k+('_LOD%d'%l if l else '') for l in range(4) for k in shared]
palette={m.name:m for m in dest.materials}
# The curved windscreen uses two thin plies, each with a restrained anti-glare tint.
bs=palette['Glass'].node_tree.nodes.get('Principled BSDF')
bs.inputs['Base Color'].default_value=(.045,.118,.145,1)
bs.inputs['Alpha'].default_value=.142
bs.inputs['Roughness'].default_value=.13
coords={name:((j*4+2)/64,.5) for j,name in enumerate(('Ceramic','Pearl','Graphite','Thermal','Titanium','HotMetal','Rubber','Belt','Deck','Orange','Cyan','TaskLight','Amber','Screen','Glass'))}
def collection(name,parent=scene.collection):
    c=bpy.data.collections.new(name)
    parent.children.link(c)
    return c
groups={name:collection(name) for name in ('BODY','CHASSIS','CABIN','INTERIOR','DOORS','AIRLOCK','GLASS','WHEELS','SUSPENSION','STEERING','LIGHTING','SENSORS','COMMS','STORAGE','MISSION_MODULES','COLLISION','LODS')}
spec={'parts':{},'instances':[],'colliders':colliders(),'triangles':[0]*4,'sections':[0]*4}
axis=Matrix(((0,1,0,0),(-1,0,0,0),(0,0,1,0),(0,0,0,1)))
def export(obj,name,lod):
    mesh=obj.data.copy()
    mesh.transform(axis)
    mesh.update()
    tmp=bpy.data.objects.new('SM_NM_'+name,mesh)
    scene.collection.objects.link(tmp)
    bpy.ops.object.select_all(action='DESELECT')
    tmp.select_set(True)
    bpy.context.view_layer.objects.active=tmp
    path=exchange/('LOD%d'%lod)
    path.mkdir(exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=str(path/(tmp.name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Y',axis_up='Z',use_space_transform=False,bake_anim=False,mesh_smooth_type='FACE',
        use_mesh_modifiers=False,apply_scale_options='FBX_SCALE_UNITS',path_mode='STRIP')
    bpy.data.objects.remove(tmp,do_unlink=True)
    bpy.data.meshes.remove(mesh)
for lod in range(4):
    group=collection('LOD%d'%lod,groups['LODS']) if lod else None
    suffix='_LOD%d'%lod if lod else ''
    parts=build(lod)
    assembled=assembly(parts)
    if not lod:spec['instances']=assembled
    meshes={}
    for name,part in parts.items():
        ob=part.finish(group or groups[part.collection],palette)
        if lod>=2 or (lod==1 and name not in ('FlightDeck','Lab')):mobile_finish.apply(ob.data,palette['MobileFinish'],coords)
        ob.data.update()
        ob.data.calc_loop_triangles()
        assert len(ob.data.loop_triangles)>0,name
        spec['parts'].setdefault(name,[]).append([len(ob.data.loop_triangles),len(ob.data.materials)])
        meshes[name]=ob
        export(ob,name,lod)
    for key,model,grp,position,yaw in assembled:
        if model in shared:
            o=bpy.data.objects[model+suffix]
            if key!=model:o=o.copy()
            (group or groups[grp]).objects.link(o)
            o.animation_data_clear()
        elif key==model:o=meshes[model]
        else:
            o=meshes[model].copy()
            (group or groups[grp]).objects.link(o)
        o.name=key+suffix
        o.location=position
        o.rotation_mode='XYZ'
        o.rotation_euler=(0,0,yaw*DEG)
        if model=='Strut':o.rotation_euler.y=48*DEG;o.scale.x=1.17
        if key.startswith('Slide'):o.scale=(.79 if key=='Slide0' else .89,1,.18)
        if model.startswith('Tread'):
            i=int(model[-1])
            o.location+=V((.44+.305*i,0,.110+.108*i))
            o.scale.z=.32
        o['asset']=model
        o['module']=key
        o.data.calc_loop_triangles()
        spec['triangles'][lod]+=len(o.data.loop_triangles)
        spec['sections'][lod]+=len(o.data.materials)
    for name in ('Wheel','Wishbone','Strut'):bpy.data.objects.remove(meshes[name],do_unlink=True)
    if group:group.hide_viewport=group.hide_render=True
for i,(owner,c,size) in enumerate(colliders()):
    p=Part('UCX_'+owner+'_%02d'%i,'COLLISION',3)
    p.box(c,size,G,0)
    o=p.finish(groups['COLLISION'],palette)
    o.display_type='WIRE'
    o.hide_render=True
groups['COLLISION'].hide_render=groups['COLLISION'].hide_viewport=True
# Named joint and payload datums are inspectable in the master.
for key,c in {'SeatEye':(-.76,1.259,2.35),'Aisle':(0,.41,1.91),'ScienceRail':(0,-2.848,1.551),'DronePad':(0,-4.11,2.59)}.items():
    o=bpy.data.objects.new(key,None)
    groups['CABIN'].objects.link(o);o.location=c;o.empty_display_size=.07
# UE FRotator effectively reflects the Blender Y component during FBX import.
def vec(x,y,z):return 'FVector(%.4f,%.4f,%.4f)'%(y*100,x*100,z*100)
rows=['// Generated by ArtSource/Nomad/Source/build.py. Coordinates in centimetres.',
      'static const FNomadPiece NomadPieces[] = {']
for key,name,group,(x,y,z),yaw in assembled:
    rows.append('    {TEXT("%s"),TEXT("%s"),%s,%s,%d},'%(key,name,str(name in shared).lower(),vec(x,y,z-R),yaw))
rows+=['};','static const FNomadBox NomadBoxes[] = {']
for name,(x,y,z),dims in colliders():
    rows.append('    {TEXT("%s"),%s,%s},'%(name,vec(x,y,z-R),vec(*dims)))
rows+=['};','']
(project/'Source/OdysseyGameplay/Private/NomadLayout.inl').write_text('\n'.join(rows))
(ROOT/'Checks/Assembly.json').write_text(json.dumps(spec,indent=1)+'\n')
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        area.spaces.active.region_3d.view_location=(0,0,1.6)
        area.spaces.active.region_3d.view_distance=9
        area.spaces.active.shading.color_type='MATERIAL'
for o in scene.objects:o.select_set(False)
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ODYSSEY_Nomad_G1_Master.blend'),compress=True)
print('NOMAD_BUILD_OK',len(assembled),spec['triangles'],spec['sections'])
