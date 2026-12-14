"""Open the validated G3 file, retain its hardpoints and derive the separate G4 assembly."""
import bpy,sys,json,hashlib
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(root/'Source'),str(root.parent/'G3/Source'),str(root.parent/'G2/Source'),str(root.parent/'Source')]
from flagship import *
import mobile_finish,export_master
checks=root/'Checks'
checks.mkdir(exist_ok=True)
parent_file=root.parent/'G3/ODYSSEY_Nomad_G3_Master.blend'
before=hashlib.sha256(parent_file.read_bytes()).hexdigest()
assert before==json.loads((root.parent/'G3/Checks/Validation.json').read_text())['blender_sha256']
ref=json.loads((root.parent/'G3/Checks/Assembly.json').read_text())
bpy.ops.wm.open_mainfile(filepath=str(parent_file))
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
groups=bpy.data.collections
# Work on the in-memory G3 copy. The original hinge, tyre hardpoints, running gear
# and shared step, seat, glazing and hand-control meshes stay in the same frame.
for obj in list(scene.objects):
    if obj.get('asset') in ('Wishbone','Strut') and obj.get('module','').split('_')[0] in ('Wishbone0','Strut0'):
        obj.name='Tool_'+obj.name
        obj.hide_render=True
        obj.hide_viewport=True
        obj['source_component']=obj['module']
        del obj['module'],obj['asset']
    elif obj.get('asset') in ref['parts'] and obj.get('asset') not in parent_parts:
        bpy.data.objects.remove(obj,do_unlink=True)
palette={m.name:m for m in bpy.data.materials}
coords={name:((j*4+2)/64,.5) for j,name in enumerate(('Ceramic','Pearl','Graphite','Thermal','Titanium','HotMetal','Rubber','Belt','Deck','Orange','Cyan','TaskLight','Amber','Screen','Glass'))}
finishes={W:([.81,.838,.822],.246,.095),G:([.018,.031,.046],.318,.452),T:([.31,.335,.361],.268,.83),B:([.012,.018,.023],.61,.035)}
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
spec={'source':before,'parent_parts':parent_parts,'inherited':keep,'finishes':finishes,'parts':{},'instances':[],'colliders':ref['colliders'],'triangles':[0]*4,'sections':[0]*4}
def clean_dials(mesh):
    """Drop near-zero area glyph and contour slivers before FBX conversion."""
    import bmesh
    bm=bmesh.new()
    bm.from_mesh(mesh)
    # Only split small graphics polygons, retaining hard surface quad shading.
    # Blender can triangulate a tightly folded isoline into a flat wedge.
    mesh.calc_loop_triangles()
    bm.faces.ensure_lookup_table()
    split={bm.faces[t.polygon_index] for t in mesh.loop_triangles if t.area<1.e-8 and len(mesh.polygons[t.polygon_index].vertices)>3}
    if split:bmesh.ops.triangulate(bm,faces=list(split),quad_method='BEAUTY')
    slivers=[f for f in bm.faces if f.calc_area()<1.e-8]
    if slivers:bmesh.ops.delete(bm,geom=slivers,context='FACES')
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()

for lod in range(4):
    group=groups['LOD%d'%lod] if lod else None
    suffix='_LOD%d'%lod if lod else ''
    hardware={name:bpy.data.objects[prefix+name+suffix] for name,prefix in
              (('Keel','Datum_'),('Strut0','Tool_'),('Wishbone0','Tool_'))}
    parts=design(lod,hardware,list(coords))
    assembled=[r for r in stock.assembly(parts) if r[0] not in static_displays]+[r for r in ref['instances'] if r[0] in keep+parent_parts]
    assert len(set(r[0] for r in assembled))==len(assembled)
    if not lod:spec['instances']=assembled
    meshes={}
    for name,part in parts.items():
        ob=part.finish(group or groups[part.collection],palette)
        assert ob.name==name+suffix,ob.name
        if name=='FlightDeck' and lod<2:clean_dials(ob.data)
        if lod>=2 or (lod==1 and name!='FlightDeck'):mobile_finish.apply(ob.data,palette['MobileFinish'],coords)
        ob.data.update()
        ob.data.calc_loop_triangles()
        assert len(ob.data.loop_triangles)>0,name
        spec['parts'].setdefault(name,[]).append([len(ob.data.loop_triangles),len(ob.data.materials)])
        meshes[name]=ob
        export_master.export_mesh(ob,name,lod,root/'Interchange','SM_NM4_')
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
            if model=='Strut':o.rotation_euler.y=48*DEG;o.scale.x=1.17
            o['asset']=model
            o['module']=key
        o.data.calc_loop_triangles()
        spec['triangles'][lod]+=len(o.data.loop_triangles)
        spec['sections'][lod]+=len(o.data.materials)
    for name in ('Wheel','Wishbone','Strut'):bpy.data.objects.remove(meshes[name],do_unlink=True)
for mesh in list(bpy.data.meshes):
    if mesh.users==0:bpy.data.meshes.remove(mesh)
rows=['// G4 derivative from ArtSource/Nomad/G4/Source/build.py. G1_ and G3_ select shared packages.',
      'static const FNomadPiece NomadG4Pieces[] = {']
for key,name,grp,(x,y,z),yaw in assembled:
    asset=('G1_' if name in keep else 'G3_' if name in parent_parts else '')+name
    rows.append('    {TEXT("%s"),TEXT("%s"),%s,FVector(%.4f,%.4f,%.4f),%d},'%(key,asset,str(name in shared).lower(),y*100,x*100,(z-R)*100,yaw))
rows+=['};','']
layout=root.parents[2]/'Source/OdysseyGameplay/Private/NomadG4Layout.inl'
if not layout.exists() or layout.read_text()!='\n'.join(rows):layout.write_text('\n'.join(rows))
(checks/'Assembly.json').write_text(json.dumps(spec,indent=1)+'\n')
scene['generation']='NOMAD G4'
scene['parent_sha256']=before
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ODYSSEY_Nomad_G4_Master.blend'),compress=True)
assert before==hashlib.sha256(parent_file.read_bytes()).hexdigest()
export_master.verify(root,'G4','SM_NM4_',False)
print('G4 BUDGET',spec['triangles'],spec['sections'])
