"""NOMAD source inspections in Cycles. Gameplay uses the Unreal telemetry capture."""
import sys,bpy,json,math
from mathutils import Vector as V,Quaternion
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'ODYSSEY_Nomad_G2_Master.blend'))
scene=bpy.context.scene
scene.cycles.samples=13
scene.cycles.use_denoising=True
scene.cycles.max_bounces=5
scene.cycles.transparent_max_bounces=9
scene.render.resolution_percentage=100
scene.render.resolution_x=1248
scene.render.resolution_y=832
scene.render.image_settings.file_format='PNG'
scene.world=bpy.data.worlds.new('Apron')
scene.world.use_nodes=True
bg=scene.world.node_tree.nodes['Background']
bg.inputs[0].default_value=(.38,.47,.59,1)
bg.inputs[1].default_value=.45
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
source((0,1.36,3),(0,1,1.23),23,1.37,(.9,.96,1))
source((-.12,-1.23,2.975),(0,-1,1.25),27,1.62,(1,.872,.75))
bpy.ops.mesh.primitive_plane_add(size=420,location=(0,0,-.002))
ground=bpy.context.object
m=bpy.data.materials.new('Tarmac')
m.use_nodes=True
bs=m.node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.098,.125,.15,1)
bs.inputs['Roughness'].default_value=.42
ground.data.materials.append(m)
cam=bpy.data.objects.new('Survey',bpy.data.cameras.new('Survey'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.clip_start=.025
poses={'Front':((-8.86,10.9,4.81),(0,.02,1.67),53),
    'Rear':((8.83,-11.3,5.4),(0,-.2,1.68),53),
    'Cockpit':((-.76,1.245,2.368),(-.65,2.45,1.865),15.65),
    'Interior':((-.31,-1.987,2.48),(.08,1.345,1.958),18)}

poses['Side']=((-14,-.03,1.721),(0,0,1.721),53)
(root/'Evidence').mkdir(exist_ok=True)
for key in (sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['Front','Cockpit','Rear','Side','Interior']):
    pos,at,lens=poses[key]
    cam.location=pos
    aim(cam,at)
    cam.data.lens=lens
    cam.data.type='ORTHO' if key=='Side' else 'PERSP'
    cam.data.ortho_scale=7.69
    scene.render.filepath=str(root/'Evidence'/(key+'.png'))
    bpy.ops.render.render(write_still=True)
