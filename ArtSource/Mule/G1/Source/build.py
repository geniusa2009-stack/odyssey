"""Assemble MULE, ground modules and service kits with the Explorer material library."""
import sys,json,bpy,math,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'Source'))
from carrier import *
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

palette={m.name:m for m in dest.materials}
# Match the family glass finish across instrument covers.
bs=palette['Glass'].node_tree.nodes.get('Principled BSDF')
bs.inputs['Base Color'].default_value=(.045,.118,.145,1)
bs.inputs['Alpha'].default_value=.189
bs.inputs['Roughness'].default_value=.13
coords={name:((j*4+2)/64,.5) for j,name in enumerate(('Ceramic','Pearl','Graphite','Thermal','Titanium','HotMetal','Rubber','Belt','Deck','Orange','Cyan','TaskLight','Amber','Screen','Glass'))}

def collection(name,parent=scene.collection):
    c=bpy.data.collections.new(name)
    parent.children.link(c)
    return c
groups={k:collection(k) for k in 'CHASSIS SUSPENSION DRIVES HANDLER FREIGHT INFRASTRUCTURE LODS'.split()}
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

spec={'source':hashlib.sha256(lib.read_bytes()).hexdigest(),'finishes':finishes,'parts':{},'colliders':[],'triangles':[0]*4,'sections':[0]*4}
for lod in range(4):
    group=collection('LOD%d'%lod,groups['LODS']) if lod else None
    suffix='_LOD%d'%lod if lod else ''
    parts,assembled=layout(lod)
    station(lod,parts)
    if not lod:spec['instances']=assembled
    meshes={}
    for name,part in parts.items():
        ob=part.finish(group or groups[part.collection],palette)
        if lod<2:
            import bmesh
            bm=bmesh.new()
            bm.from_mesh(ob.data)
            tiny=[f for f in bm.faces if f.calc_area()<1e-8]
            if tiny:bmesh.ops.delete(bm,geom=tiny,context='FACES')
            bm.to_mesh(ob.data)
            bm.free()
        if lod>=2 or (lod==1 and name!='Console'):mobile_finish.apply(ob.data,palette['MobileFinish'],coords)
        if name in ('Escarpment','LavaFlow'):
            for edge in ob.data.edges:edge.use_edge_sharp=False
            for face in ob.data.polygons:face.use_smooth=True
        ob.data.update()
        ob.data.calc_loop_triangles()
        spec['parts'].setdefault(name,[]).append([len(ob.data.loop_triangles),len(ob.data.materials)])
        meshes[name]=ob
        if '--landscape-only' not in sys.argv or name in ('Escarpment','LavaFlow'):
            export_master.export_mesh(ob,name,lod,exchange,'SM_MU1_')
    for key,model,grp,position,yaw in assembled:
        o=meshes[model]
        if key!=model:
            o=o.copy()
            (group or groups[grp]).objects.link(o)
        o.name=key+suffix
        o.location=position
        o.rotation_euler=(1.10 if key=='Boom' else -.33 if key=='Reach' else 0,0,yaw*DEG)
        o['module']=key
        o['asset']=model
        spec['triangles'][lod]+=len(o.data.loop_triangles)
        spec['sections'][lod]+=len(o.data.materials)
    for k in ['Bogie','Drive']:bpy.data.objects.remove(meshes[k],do_unlink=True)
    if group:group.hide_viewport=group.hide_render=True
    else:
        meshes['Crate'].location=(.824,-.72,1.593)
        meshes['Crate']['module']='Crate'
        for i,(k,ob) in enumerate((k,o) for k,o in meshes.items() if k not in ['Bogie','Drive'] and parts[k].collection=='INFRASTRUCTURE'):
            ob.location=(18+14*(i%3),17*(i//3),0)
groups['INFRASTRUCTURE'].hide_render=groups['INFRASTRUCTURE'].hide_viewport=True
groups['FREIGHT'].hide_render=groups['FREIGHT'].hide_viewport=True
(checks/'Assembly.json').write_text(json.dumps(spec,indent=1)+'\n')
# Keep embedded textures and strip workstation-specific directory names.
for image in bpy.data.images:
    if not image.users:
        bpy.data.images.remove(image)
        continue
    if image.packed_files:
        path='//Textures/'+bpy.path.clean_name(image.name)+'.png'
        image.filepath_raw=path
        for embedded in image.packed_files:
            embedded.filepath=path

bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ODYSSEY_Mule_G1_Master.blend'),compress=True)
print('MULE BUDGET',spec['triangles'],spec['sections'],len(assembled),len(parts))
