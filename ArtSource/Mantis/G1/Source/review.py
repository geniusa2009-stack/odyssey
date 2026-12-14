"""MANTIS source inspections in Cycles. Gameplay uses the Unreal telemetry capture."""
import sys,bpy,json,math
from mathutils import Vector as V,Quaternion
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'ODYSSEY_Mantis_G1_Master.blend'))
scene=bpy.context.scene
scene.cycles.samples=18
scene.cycles.use_denoising=True
scene.cycles.max_bounces=5
scene.cycles.transparent_max_bounces=9
scene.render.resolution_percentage=100
scene.render.resolution_x=1440
scene.render.resolution_y=960
scene.render.image_settings.file_format='PNG'
scene.world=bpy.data.worlds.new('Apron')
scene.world.use_nodes=True
bg=scene.world.node_tree.nodes['Background']
bg.inputs[0].default_value=(.38,.47,.59,1)
bg.inputs[1].default_value=.37
def aim(o,p):o.rotation_euler=(V(p)-o.location).to_track_quat('-Z','Y').to_euler()
def source(pos,target,power,width,rgb,height=None):
    d=bpy.data.lights.new('Softbox','AREA')
    d.energy=power
    d.size=width
    d.color=rgb
    if height:d.shape='RECTANGLE';d.size_y=height
    o=bpy.data.objects.new('Softbox',d)
    scene.collection.objects.link(o)
    o.location=pos;aim(o,target)
    return o
source((-5,4,8),(0,.6,1.6),1290,5.5,(1,.945,.84),3.4)
source((4,-5,7),(0,0,1.2),1950,6,(.79,.875,1),1.5)
source((-4,-6,4),(0,-1,1.5),720,4,(1,.81,.63),2.5)
source((1,7,3),(0,0,1.95),520,4,(.72,.87,1),1.3)
source((0,.48,1.987),(0,.8,1.18),7,.79,(.9,.96,1))
source((-.38,-.27,1.79),(0,.91,1.22),5,.46,(1,.872,.75))
bpy.ops.mesh.primitive_plane_add(size=420,location=(0,0,-.002))
ground=bpy.context.object
m=bpy.data.materials.new('Tarmac')
m.use_nodes=True
bs=m.node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.051,.071,.094,1)
bs.inputs['Roughness'].default_value=.42
ground.data.materials.append(m)
cam=bpy.data.objects.new('Survey',bpy.data.cameras.new('Survey'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.clip_start=.025
sys.path.insert(0,str(root/'Source'))
import scout as m
poses={'Front':((-6.45,8.69,3.76),(0,.05,1.013),53),
       'Rear':((6.99,-8.45,3.46),(0,0,1.015),53),
       'Cockpit':((0,.21,1.69),(0,1.34,1.137),16.7),
       'Side':((-13,.015,1.064),(0,.015,1.064),51),
       'Hover':((-6.528,9.445,5.71),(0,0,1.119),46),
       'VTOL':((6.7,8.065,7.68),(0,0,.932),46)}
(root/'Evidence').mkdir(exist_ok=True)
modules={o.name:o for o in scene.objects if 'module' in o and not '_LOD' in o.name}
rest={k:o.matrix_world.copy() for k,o in modules.items()}
keys=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else list(poses)
for key in keys:
    pos,at,lens=poses[key]
    air=key in ('Hover','VTOL')
    for name,o in modules.items():
        o.matrix_world=rest[name]
        if not air:continue
        if name.startswith(('Duct','Impeller','Slide')):
            o.location.x+=(1 if int(name[-1])%2 else -1)*(m.OPEN-m.POD)*(.5 if name.startswith('Slide') else 1)
            if name.startswith('Impeller'):o.rotation_euler.z+=.382
        if name.startswith('Wheel'):o.location.z-=.12
        if name.startswith('Arm'):o.rotation_euler.y=.227
        if name.startswith('Damper'):
            o.rotation_euler.y=math.atan2(.47,.41)
            o.scale.x=math.hypot(.47,.41)/.479
    ground.location.z=(-1.15 if key=='Hover' else -6.) if air else -.003
    cam.location=pos
    aim(cam,at)
    cam.data.lens=lens
    cam.data.type='ORTHO' if key=='Side' else 'PERSP'
    cam.data.ortho_scale=5.93
    scene.render.filepath=str(root/'Evidence'/(key+'.png'))
    bpy.ops.render.render(write_still=True)
