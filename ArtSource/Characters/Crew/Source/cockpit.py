"""Render the verification snapshot. Run in Blender with -- /.../Poses/Cockpit.csv."""
import bpy, csv, sys
from pathlib import Path
from mathutils import Vector,Quaternion,Matrix

sys.path.insert(0,str(Path(__file__).resolve().parent))
from derive import construct,root,master,anatomy

path=Path(sys.argv[sys.argv.index('--')+1])
tables={key:{} for key in ('actor','pose','reference','module','camera')}
with path.open() as fp:
    for row in csv.DictReader(fp):
        loc=Vector(float(row[k]) for k in 'xyz')
        q=Quaternion([float(row['q'+key]) for key in 'wxyz']).normalized()
        scale=Vector(float(row['scale'+k]) for k in 'XYZ')
        tables[row['type']][row['name']]=Matrix.LocRotScale(loc,q,scale)
pose=tables['pose']
assert len(pose)==55 and len(tables['module'])==47
# UE ship-local centimetres to the editable, upright flight deck in metres.
basis=Matrix(((0,-1,0,0),(0,0,1,0),(1,0,0,0),(0,0,0,1)))
scene_from_ue=Matrix.Translation((0,0,6.1))@Matrix.Scale(.01,4)@basis
fbx=Matrix.Diagonal((-1,1,1,1))
transforms={k.lower():scene_from_ue@pose[k]@ref.inverted()@fbx for k,ref in tables['reference'].items()}
bpy.ops.wm.open_mainfile(filepath=str(master/'ODYSSEY_CHARACTER_MASTER_01.blend'))
scene=bpy.context.scene
scene.unit_settings.scale_length=1.
for ob in scene.objects:ob.hide_render=True
parts=construct(anatomy.Anatomy(),6)+[bpy.data.objects['Flight']]
for ob in parts:
    ob.hide_render=False
    ob.parent=None
    ob.modifiers.clear()
    if ob.data.shape_keys:ob.shape_key_clear()
    matrices=[transforms[g.name.lower()] for g in ob.vertex_groups]
    for vert in ob.data.vertices:
        point=vert.co.copy()
        total=sum(g.weight for g in vert.groups)
        assert abs(total-1)<.001
        vert.co=sum(((matrices[g.group]@point)*g.weight for g in vert.groups),Vector())/total
    ob.data.update()

explorer=root.parents[1]/'Explorer/ODYSSEY_Explorer_Master.blend'
lights=['Key','Fill','Rim','Console bounce','Cabin fill']
with bpy.data.libraries.load(str(explorer),link=False) as (src,dest):
    dest.objects=list(tables['module'])+lights+['StudioGround']
for ob in dest.objects:
    if ob is None: continue
    scene.collection.objects.link(ob)
    ob.hide_render=False
    if ob.name in tables['module']:
        movement=tables['module'][ob.name]
        ob.animation_data_clear()
        rot=basis@movement.to_quaternion().to_matrix().to_4x4()@basis.inverted()
        rot.translation=scene_from_ue@movement.translation
        ob.matrix_world=rot

def aim(ob,target):
    ob.rotation_euler=(Vector(target)-ob.location).to_track_quat('-Z','Y').to_euler()
def softbox(name,location,target,power,width,color):
    data=bpy.data.lights.new(name,'AREA')
    data.energy=power
    data.size=width
    data.color=color
    ob=bpy.data.objects.new(name,data)
    scene.collection.objects.link(ob)
    ob.location=location
    aim(ob,target)

eye=scene_from_ue@pose['eye_l'].translation
assert (eye-Vector((-.79,.93,7.75))).length<.06
softbox('Window return',(-.24,1.65,7.98),eye,16,.74,(1,.86,.72))
softbox('Panel return',(-.76,1.44,7.38),eye,2,.48,(.42,.76,1))
softbox('Edge',(-1.34,.51,7.98),eye,12,.54,(.75,.88,1))
cam=bpy.data.objects.new('Observer',bpy.data.cameras.new('Observer'))
scene.collection.objects.link(cam)
cam.location=(-.22,1.76,8.10)
cam.data.lens=27
cam.data.clip_start=.015
aim(cam,(-.755,1.025,7.43))
scene.camera=cam
scene.world=bpy.data.worlds.new('Apron')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.34,.46,.61,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.76
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
scene.render.engine='CYCLES'
scene.cycles.samples=24
scene.cycles.max_bounces=5
scene.cycles.transparent_max_bounces=14
scene.cycles.use_denoising=True
scene.render.resolution_x=1160
scene.render.resolution_y=820
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.filepath=str(root/'Evidence/Cockpit_06.png')
bpy.ops.render.render(write_still=True)
