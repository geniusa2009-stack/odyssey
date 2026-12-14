"""Build MANTIS G1 only. Import the original Explorer seat, controls and palette."""
import sys,json,bpy,math,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Source'))
from scout import *
EX=art/'Explorer'
project=art.parent
exchange=ROOT/'Interchange'
checks=ROOT/'Checks'
checks.mkdir(exist_ok=True)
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
    dest.objects=[k+('_LOD%d'%l if l else '') for l in range(4) for k in stock]
palette={m.name:m for m in dest.materials}
# The curved windscreen uses two thin plies, each with a restrained anti-glare tint.
bs=palette['Glass'].node_tree.nodes.get('Principled BSDF')
bs.inputs['Base Color'].default_value=(.045,.118,.145,1)
bs.inputs['Alpha'].default_value=.189
bs.inputs['Roughness'].default_value=.13
coords={name:((j*4+2)/64,.5) for j,name in enumerate(('Ceramic','Pearl','Graphite','Thermal','Titanium','HotMetal','Rubber','Belt','Deck','Orange','Cyan','TaskLight','Amber','Screen','Glass'))}

def collection(name,parent=scene.collection):
    c=bpy.data.collections.new(name)
    parent.children.link(c)
    return c
groups={k:collection(k) for k in 'BODY COCKPIT GLASS WHEELS SUSPENSION LIFT_PODS THRUSTERS DOORS INTERIOR SEATS LIGHTS SENSORS COLLISION LODS'.split()}
finishes={W:([.79,.828,.83],.246,.095),G:([.021,.033,.042],.318,.452),T:([.31,.335,.361],.268,.83),B:([.012,.018,.023],.61,.035)}
for key,(rgb,r,m) in finishes.items():
    bs=palette[key].node_tree.nodes['Principled BSDF']
    bs.inputs['Base Color'].default_value=(*rgb,1)
    bs.inputs['Roughness'].default_value=r
    bs.inputs['Metallic'].default_value=m
bs=palette['Glass'].node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.048,.132,.173,1)
bs.inputs['Alpha'].default_value=.219
bs.inputs['Roughness'].default_value=.052
# Subtle rolled texture in source previews. The runtime retains the existing shared masters.
for k,(rgb,r,m) in finishes.items():
    tree=palette[k].node_tree
    normal=tree.nodes['Principled BSDF'].inputs['Normal']
    if normal.is_linked:continue
    noise=tree.nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=690 if k==T else 440
    noise.inputs['Detail'].default_value=2
    bump=tree.nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.162 if k==B else .095
    bump.inputs['Distance'].default_value=.00028
    uv=tree.nodes.new('ShaderNodeTexCoord')
    tree.links.new(uv.outputs['Object'],noise.inputs['Vector'])
    tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
    tree.links.new(bump.outputs['Normal'],normal)

spec={'source':hashlib.sha256(lib.read_bytes()).hexdigest(),'finishes':finishes,'parts':{},'colliders':collision(),'triangles':[0]*4,'sections':[0]*4}
for lod in range(4):
    group=collection('LOD%d'%lod,groups['LODS']) if lod else None
    suffix='_LOD%d'%lod if lod else ''
    parts,assembled=layout(lod)
    if not lod:spec['instances']=assembled
    meshes={}
    for name,part in parts.items():
        ob=part.finish(group or groups[part.collection],palette)
        if name=='Console' and lod<2:
            import bmesh
            bm=bmesh.new()
            bm.from_mesh(ob.data)
            tiny=[f for f in bm.faces if f.calc_area()<1e-8]
            if tiny:bmesh.ops.delete(bm,geom=tiny,context='FACES')
            bm.to_mesh(ob.data)
            bm.free()
        if lod>=2 or (lod==1 and name!='Console'):mobile_finish.apply(ob.data,palette['MobileFinish'],coords)
        ob.data.update()
        ob.data.calc_loop_triangles()
        spec['parts'].setdefault(name,[]).append([len(ob.data.loop_triangles),len(ob.data.materials)])
        meshes[name]=ob
        export_master.export_mesh(ob,name,lod,exchange,'SM_MT1_')
    for key,model,grp,position,yaw in assembled:
        if model in stock:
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

        if model=='Damper':
            o.rotation_euler.y=math.atan2(.35,.41)
            o.scale.x=math.hypot(.35,.41)/.479
        o['asset']=model
        o['module']=key
        if model in ('Duct','Slide','Impeller'):o['travel_m']=(OPEN-POD)*(.5 if model=='Slide' else 1)
        if model in ('Gullwing','CanopyGlass'):o['open_angle_degrees']=88.
        o.data.calc_loop_triangles()
        spec['triangles'][lod]+=len(o.data.loop_triangles)
        spec['sections'][lod]+=len(o.data.materials)
    for name in ('Wheel','Arm','Damper','Duct','Impeller','Slide'):bpy.data.objects.remove(meshes[name],do_unlink=True)
    if group:group.hide_viewport=group.hide_render=True

for i,(owner,c,size) in enumerate(collision()):
    p=Part('UCX_'+owner+'_%02d'%i,'COLLISION',3)
    p.box(c,size,G,0)
    o=p.finish(groups['COLLISION'],palette)
    o.display_type='WIRE'
    o.hide_render=True
groups['COLLISION'].hide_render=groups['COLLISION'].hide_viewport=True
def vec(p,relative=True):return 'FVector(%.4f,%.4f,%.4f)'%(p[1]*100,p[0]*100,(p[2]-(R if relative else 0))*100)
rows=['// Generated by ArtSource/Mantis/G1/Source/build.py. Unreal centimetres.',
      'static const FScoutPiece MantisPieces[] = {']
for key,model,group,pos,yaw in assembled:
    rows.append('    {TEXT("%s"),TEXT("%s"),%s,%s,%d},'%(key,model,str(model in stock).lower(),vec(pos),yaw))
rows+=['};','static const FScoutBox MantisBoxes[] = {']
for key,pos,size in collision():rows.append('    {TEXT("%s"),%s,%s},'%(key,vec(pos),vec(size,False)))
rows+=['};','']
inc=project/'Source/OdysseyGameplay/Private/MantisLayout.inl'
if not inc.exists() or inc.read_text()!='\n'.join(rows):inc.write_text('\n'.join(rows))
(checks/'Assembly.json').write_text(json.dumps(spec,indent=1)+'\n')
scene['asset']='ODYSSEY MANTIS 01'
scene['parent_sha256']=spec['source']
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ODYSSEY_Mantis_G1_Master.blend'),compress=True)
print('MANTIS BUDGET',spec['triangles'],spec['sections'],len(assembled),len(parts))
