"""Neutral studio inspection of the actual skinned source, rendered by Cycles."""
import bpy,sys,math
from mathutils import Vector,Matrix
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'ODYSSEY_CHARACTER_MASTER_01.blend'))
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=12
scene.cycles.max_bounces=4
scene.cycles.transparent_max_bounces=14
scene.cycles.use_denoising=True
scene.render.image_settings.file_format='PNG'
scene.render.resolution_percentage=100
scene.world=bpy.data.worlds.new('Studio')
scene.world.use_nodes=True
scene.world.node_tree.nodes['Background'].inputs[0].default_value=(.135,.162,.195,1)
scene.world.node_tree.nodes['Background'].inputs[1].default_value=.48
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
def aim(ob,p):
    ob.rotation_euler=(Vector(p)-ob.location).to_track_quat('-Z','Y').to_euler()
def area(pos,watts,radius,color):
    data=bpy.data.lights.new('Strip','AREA')
    data.energy=watts*10000
    data.size=radius
    data.color=color
    ob=bpy.data.objects.new('Strip',data)
    scene.collection.objects.link(ob)
    ob.location=pos
    aim(ob,(0,0,125))
area((-165,-190,242),77,132,(1,.892,.79))
area((140,-120,173),34,98,(.73,.84,1))
area((82,84,215),89,103,(.74,.84,1))
area((-63,103,128),58,90,(1,.69,.44))
camera=bpy.data.objects.new('Review',bpy.data.cameras.new('Review'))
scene.collection.objects.link(camera)
scene.camera=camera
camera.data.clip_end=2600
camera.data.lens=70
bpy.ops.mesh.primitive_plane_add(size=4000,location=(0,0,-.14))
floor=bpy.context.object
mat=bpy.data.materials.new('Studio floor')
mat.use_nodes=True
mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value=(.086,.11,.125,1)
floor.data.materials.append(mat)
rig=bpy.data.objects['Armature']
def pose():
    rig.hide_set(False)
    for side,sgn in (('l',1),('r',-1)):
        for bone,degrees,axis in [('upperarm',sgn*28,'Y'),('lowerarm',26,'X'),('hand',-9,'X'),('thigh',sgn*5,'Y')]:
            b=rig.pose.bones[bone+'_'+side]
            m=b.matrix.copy()
            m2=Matrix.Rotation(math.radians(degrees),4,axis)@m
            m2.translation=m.translation
            b.matrix=m2
            bpy.context.view_layer.update()
pose()
for shot in sys.argv[sys.argv.index('--')+1:]:
    mode=shot if shot in ('Base','EVA','Field') else 'Flight'
    for s in ['Head','Hair','Helmet','Visor','Flight','EVA','Field','Base']:
        bpy.data.objects[s].hide_render=s not in (['Head','Helmet','Visor',mode] if mode=='EVA' else ['Head','Hair',mode])
    target=(0,0,91)
    pos=(108,-278,130)
    w,h=592,800
    if shot=='Face':
        pos=(19,-76,167)
        target=(0,-8,165)
        w,h=660,670
    elif shot=='Front':
        pos=(0,-294,105)
    elif shot=='Back':
        pos=(-44,293,132)
    elif shot=='Side':
        pos=(-297,-8,110)
    elif shot=='Hands':
        center=rig.pose.bones['hand_l'].tail
        target=center+Vector((0,-1,-3))
        target+=Vector((0,0,-2))
        pos=target+Vector((66,-53,17))
        w,h=640,480
    elif shot=='Boots':
        pos=(41,-84,27)
        target=(0,-4,14)
        w,h=740,540
    elif shot=='Detail':
        pos=(26,-99,141)
        target=(0,-7,129)
        w,h=720,630
    if shot in ('Front','Back','Side','Flight','EVA','Field','Base'):
        pos=Vector(target)+(Vector(pos)-Vector(target))*1.36
    camera.location=pos
    aim(camera,target)
    scene.render.resolution_x=w
    scene.render.resolution_y=h
    scene.render.filepath=str(root/'Evidence'/(shot+'.png'))
    bpy.ops.render.render(write_still=True)
