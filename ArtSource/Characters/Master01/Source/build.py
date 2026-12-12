"""Run with Blender 4.5 in background. Produces editable source and common-skeleton FBXs."""
import bpy,sys,json
from pathlib import Path
from mathutils import Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from anatomy import Anatomy, ROOT
from assembly import armature
from portrait import features,helmet
from wardrobe import outfit
from surface import materials

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version=0
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
exchange=ROOT/'Exchange'
exchange.mkdir(exist_ok=True)
def group(name):
    c=bpy.data.collections.new(name)
    scene.collection.children.link(c)
    return c
groups={k:group(k) for k in ('CHARACTER','HEAD','HAIR','SUITS','HELMET')}
human=Anatomy()
rig=armature(human,groups['CHARACTER'])
mats=materials()
modules={}
for p in [*features(human),*helmet(),*[outfit(human,k) for k in ('Flight','EVA','Field','Base')]]:
    collection={'Head':'HEAD','Hair':'HAIR','Helmet':'HELMET','Visor':'HELMET'}.get(p.name,'SUITS')
    ob=p.finish(rig,mats,groups[collection])
    ob.data.transform(Matrix.Scale(100,4),shape_keys=True)
    modules[p.name]=ob
rig.data.transform(Matrix.Scale(100,4))
bpy.context.view_layer.update()
report={'metres_per_unit':.01,'skeleton':{b.name:[list(b.head_local),b.parent.name if b.parent else ''] for b in rig.data.bones},'modules':{}}
for name,ob in modules.items():
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True)
    ob.select_set(True)
    bpy.context.view_layer.objects.active=rig
    ob.data.calc_loop_triangles()
    report['modules'][name]={'vertices':len(ob.data.vertices),'triangles':len(ob.data.loop_triangles),
        'slots':[m.name for m in ob.data.materials],'bounds_cm':[list(ob.bound_box[0]),list(ob.bound_box[6])],
        'morphs':list(ob.data.shape_keys.key_blocks.keys())[1:] if ob.data.shape_keys else []}
    # Unreal folds case. Keep the mesh node distinct from the 'head' bone.
    ob.name='M01_'+name
    result=bpy.ops.export_scene.fbx(filepath=str(exchange/('SK_M01_'+name+'.fbx')),use_selection=True,
        object_types={'ARMATURE','MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        axis_forward='-Y',axis_up='Z',add_leaf_bones=False,use_armature_deform_only=False,
        bake_anim=False,use_mesh_modifiers=False,mesh_smooth_type='FACE',colors_type='LINEAR',
        path_mode='STRIP',use_custom_props=False)
    ob.name=name
    assert 'FINISHED' in result
    ob.hide_render=name not in ('Head','Hair','Flight')
    ob.hide_set(ob.hide_render)
bpy.ops.object.select_all(action='DESELECT')
rig.hide_render=True
rig.hide_set(True)
(ROOT/'Checks'/'Geometry.json').write_text(json.dumps(report,indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ODYSSEY_CHARACTER_MASTER_01.blend'),compress=True,relative_remap=True)
bpy.ops.file.make_paths_relative()
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'ODYSSEY_CHARACTER_MASTER_01.blend'),compress=True)
print('MASTER_EXPORTED',len(modules))
