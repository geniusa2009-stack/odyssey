"""SPIDER source inspections in Cycles. Gameplay uses the Unreal telemetry capture."""
import sys,bpy,json,math
from mathutils import Vector as V,Quaternion
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.open_mainfile(filepath=str(root/'ODYSSEY_Spider_G1_Master.blend'))
scene=bpy.context.scene
scene.cycles.samples=22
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
source((0,.48,2.75),(-.5,.8,1.82),7,.79,(.9,.96,1))
source((-.38,-.27,2.51),(0,.91,1.84),5,.46,(1,.872,.75))
bpy.ops.mesh.primitive_plane_add(size=2000,location=(0,0,-.002))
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
import walker as m
from mathutils import Matrix
import playback as pb

poses={'Front':((-7.65,11.74,5.11),(0,0,1.47),49),
       'Rear':((8.71,-10.986,4.78),(0,0,1.491),49),
       'Cockpit':((-.53,.23,2.425),(-.332,1.274,1.789),14.2),
       'Side':((-15,.001,2.858),(0,.001,1.695),52),
       'Low':((-6.291,11.513,3.157),(0,0,1.618),46),
       'High':((-5.658,12.876,2.139),(0,0,1.078),51),
       'Crawl':((-8.25,9.45,4.06),(-.48,.7,.978),44),
       'Step':((-10.6,4.79,3.26),(-.387,.21,1.55),38),
       'Trench':((-9.85,6.62,7.42),(0,.51,.91),41)}
(root/'Evidence').mkdir(exist_ok=True)
modules={o.name:o for o in scene.objects if 'module' in o and not '_LOD' in o.name}
rest={k:o.matrix_world.copy() for k,o in modules.items()}
keys=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else list(poses)
extra=[]
def replay(frame):
    # Pose the existing assemblies with game transforms. Keep the footprint
    # and elevation of the fixture's collision solids, including the gap.
    before=set(scene.objects)
    file=root/'Checks'/(frame+'.csv')
    if not file.exists():file=root.parents[2]/'Saved/SpiderQA'/file.name
    data=pb.read_trace(file)
    pb.scene_from_actor=Matrix.Translation((0,0,m.R)) @ Matrix.Scale(.01,4) @ pb.B
    assert len(data['module'])==36
    for k,t in data['module'].items():modules[k].matrix_world=pb.module(t,k in m.stock)
    pb.occupant(m.art/'Nomad',scene,data)
    odometry=data['rover']['odometry']
    floor_z=(odometry @ data['terrain']['Ledge_A']).translation.z-28
    base=odometry.inverted() @ Matrix.Translation((odometry.translation.x,odometry.translation.y,floor_z-.2))
    ground.matrix_world=pb.module(base)
    mat=bpy.data.materials.new('Weathered basalt')
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    p=nodes['Principled BSDF']
    p.inputs['Roughness'].default_value=.826
    noise=nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=5.2
    noise.inputs['Detail'].default_value=9
    noise.inputs['Roughness'].default_value=.733
    link(nodes.new('ShaderNodeNewGeometry').outputs['Position'],noise.inputs['Vector'])
    ramp=nodes.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].position=.23
    ramp.color_ramp.elements[0].color=(.047,.035,.028,1)
    ramp.color_ramp.elements[1].position=.752
    ramp.color_ramp.elements[1].color=(.369,.277,.189,1)
    link(noise.outputs['Fac'],ramp.inputs['Fac'])
    link(ramp.outputs['Color'],p.inputs['Base Color'])
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Distance'].default_value=.036
    bump.inputs['Strength'].default_value=.566
    link(noise.outputs['Fac'],bump.inputs['Height'])
    link(bump.outputs['Normal'],p.inputs['Normal'])
    for name,tx in data['terrain'].items():
        if abs(tx.translation.x)>1100:continue
        rock=name.startswith('Rock')
        if rock:bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=5,radius=.5)
        else:bpy.ops.mesh.primitive_cube_add(size=1)
        ob=bpy.context.object
        ob.matrix_world=pb.module(tx)
        ob.data.materials.append(mat)
        if not rock:
            bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
            bevel=ob.modifiers.new('Edge relief','BEVEL')
            bevel.width=.012
            bevel.segments=3
    extra.extend(set(scene.objects)-before)

for key in keys:
    for ob in extra:bpy.data.objects.remove(ob,do_unlink=True)
    extra.clear()
    ground.matrix_world=Matrix.Identity(4)
    pos,at,lens=poses[key]
    for name,o in modules.items():o.matrix_world=rest[name]
    h={'Low':.7,'High':1.51}.get(key,m.R)
    if key in ('Low','High'):
        for i in range(4):
            for model,value in m.pose(i,h,0,0).items():
                ob=modules[model+str(i)]
                ob.location=value[0]
                ob.rotation_euler=value[1].to_euler()
                if len(value)>2:ob.scale=value[2]
    ground.location.z=m.R-h-.002
    if key in ("Crawl","Step","Trench"):replay(key)
    cam.location=pos
    aim(cam,at)
    cam.data.lens=lens
    cam.data.type='ORTHO' if key=='Side' else 'PERSP'
    cam.data.ortho_scale=8.428
    scene.render.filepath=str(root/'Evidence'/(key+'.png'))
    bpy.ops.render.render(write_still=True)
