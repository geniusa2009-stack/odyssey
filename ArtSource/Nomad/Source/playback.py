"""Render a replay of the recorded UE game frame. No retargeting or camera reframing."""
import bpy, csv, math, sys
from collections import defaultdict
from mathutils import Matrix, Quaternion, Vector as V

# Unreal +X forward, +Y right, centimetres. Blender +Y forward, +X right, metres.
B=Matrix(((0,1,0,0),(1,0,0,0),(0,0,1,0),(0,0,0,1)))
scene_from_actor=Matrix.Translation((0,0,.79)) @ Matrix.Scale(.01,4) @ B
explorer_bind=Matrix(((0,0,1,0),(0,-1,0,0),(1,0,0,0),(0,0,0,1)))

def read_trace(file):
    tables=defaultdict(dict)
    with file.open() as fp:
        for row in csv.DictReader(fp):
            pos=V(float(row[k]) for k in 'xyz')
            q=Quaternion([float(row['q'+k]) for k in 'wxyz']).normalized()
            scale=V(float(row['scale'+k]) for k in 'XYZ')
            tables[row['type']][row['name']]=Matrix.LocRotScale(pos,q,scale)
    return tables

def module(t,shared=False):
    # Remove the Explorer launch-frame rotation already present in the runtime instances.
    rotation=t.to_quaternion().to_matrix().to_4x4()
    if shared:rotation=rotation @ explorer_bind
    return Matrix.LocRotScale(scene_from_actor @ t.translation,
        (B @ rotation @ B).to_quaternion(),B.to_3x3() @ t.to_scale())

def occupant(root,scene,tables):
    # Same Master 01 bind and skin conversion as Characters/Crew/Source/cockpit.py.
    sys.path.insert(0,str(root.parent/'Characters/Crew/Source'))
    from derive import master,construct,anatomy
    with bpy.data.libraries.load(str(master/'ODYSSEY_CHARACTER_MASTER_01.blend'),link=False) as (src,dst):
        dst.objects=['Armature','Flight']
        dst.materials=list(src.materials)
    for obj in dst.objects:scene.collection.objects.link(obj)
    fbx=Matrix.Diagonal((-1,1,1,1))
    mats={name.lower():scene_from_actor @ tables['pose'][name] @ ref.inverted() @ fbx
          for name,ref in tables['reference'].items()}
    for obj in construct(anatomy.Anatomy(),6)+[bpy.data.objects['Flight']]:
        obj.hide_render=False
        obj.parent=None
        obj.modifiers.clear()
        obj.matrix_world=Matrix.Identity(4)
        if obj.data.shape_keys:obj.shape_key_clear()
        transforms=[mats[g.name.lower()] for g in obj.vertex_groups]
        for vertex in obj.data.vertices:
            pt=vertex.co.copy()
            weight=sum(g.weight for g in vertex.groups)
            assert abs(weight-1)<.001
            vertex.co=sum(((transforms[g.group] @ pt)*g.weight for g in vertex.groups),V())/weight
        obj.data.update()

def frame(root,scene,cam,ground):
    data=read_trace(root/'Checks/Drive.csv')
    shared={'PilotSeat','CopilotSeat','NavigationDisplay','PassengerDisplay','SystemsDisplay','Throttle','RotationStick'}
    for key,t in data['module'].items():
        ob=bpy.data.objects[key]
        ob.matrix_world=module(t,key in shared)
        if key.startswith('Slide'):ob.hide_render=True
    assert len(data['module'])==44
    occupant(root,scene,data)
    (fov,eye),=data['camera'].items()
    axes=B.to_3x3() @ eye.to_3x3()
    cam.matrix_world=Matrix((axes.col[1],axes.col[2],-axes.col[0])).transposed().to_4x4()
    cam.location=scene_from_actor @ eye.translation
    cam.data.angle=math.radians(float(fov))
    cam.data.clip_end=1100.
    scene.render.resolution_x=1440
    scene.render.resolution_y=810
    # Recreate just the ground/course and nearby apron furniture of AOdysseySurfaceComplex.
    base=data['rover']['odometry'].inverted()
    bpy.data.objects.remove(ground,do_unlink=True)
    def finish(name,rgb):
        mat=bpy.data.materials.new(name)
        mat.use_nodes=True
        nodes=mat.node_tree.nodes
        bs=nodes.get('Principled BSDF')
        bs.inputs['Base Color'].default_value=(*rgb,1)
        bs.inputs['Roughness'].default_value=.79
        if name=='Concrete':
            uv=nodes.new('ShaderNodeTexCoord')
            grain=nodes.new('ShaderNodeTexNoise')
            grain.inputs['Scale'].default_value=63
            grain.inputs['Detail'].default_value=3.
            bump=nodes.new('ShaderNodeBump')
            bump.inputs['Strength'].default_value=.24
            bump.inputs['Distance'].default_value=.004
            links=mat.node_tree.links
            links.new(uv.outputs['Object'],grain.inputs['Vector'])
            links.new(grain.outputs['Fac'],bump.inputs['Height'])
            links.new(bump.outputs['Normal'],bs.inputs['Normal'])
        return mat
    concrete=finish('Concrete',(.42,.42,.41))
    rock=finish('Regolith',(.2,.19,.18))
    signal=finish('Lead in',(.95,.62,.10))
    wall=finish('Gate',(.32,.34,.37))
    def slab(pos,size,m,cylinder=False):
        if cylinder:bpy.ops.mesh.primitive_cylinder_add(vertices=24,radius=.5,depth=1)
        else:bpy.ops.mesh.primitive_cube_add(size=1)
        o=bpy.context.object
        o.matrix_world=module(base @ Matrix.Translation(pos))
        o.data.transform(Matrix.Diagonal((size[1]*.01,size[0]*.01,size[2]*.01,1.)))
        o.data.materials.append(m)
    slab((13600,0,-12.5),(12000,12000,25),concrete)
    slab((13600,0,-75),(210000,210000,100),rock)
    slab((16600,0,1),(6000,30,2),signal)
    slab((7600,0,940),(80,1520,80),wall)
    slab((7600,0,450),(32,1400,900),concrete)
    for side in (-1,1):
        slab((7600,950*side,450),(50,500,900),wall)
        slab((7600,730*side,450),(80,60,900),signal)
        for x in (9100,18100):
            slab((x,5200*side,900),(35,35,1800),concrete,True)
            slab((x,5200*side,1820),(120,120,40),wall)
    for label,t in data['terrain'].items():
        if label=='NomadRock':bpy.ops.mesh.primitive_uv_sphere_add(radius=.5)
        else:bpy.ops.mesh.primitive_cube_add(size=1.)
        obj=bpy.context.object
        obj.name=label
        obj.matrix_world=module(t)
        obj.data.materials.append(rock if label=='NomadRock' else concrete)
    for ob in scene.objects:
        if ob.type=='LIGHT' and ob.data.energy>50:ob.hide_render=True
    # Match the Earth Command directional light and approximate the outdoor sky.
    sun=bpy.data.lights.new('SurfaceSun','SUN')
    sun.energy=4.
    sun.color=(1,.96,.9)
    sun.angle=.027
    lamp=bpy.data.objects.new('SurfaceSun',sun)
    scene.collection.objects.link(lamp)
    pitch,yaw=map(math.radians,(-38,205))
    d=V((math.cos(pitch)*math.cos(yaw),math.cos(pitch)*math.sin(yaw),math.sin(pitch)))
    lamp.rotation_euler=(B.to_3x3() @ base.to_3x3() @ d).to_track_quat('-Z','Y').to_euler()
    nodes=scene.world.node_tree.nodes
    links=scene.world.node_tree.links
    sky=nodes.new('ShaderNodeTexSky')
    sky.sky_type='NISHITA'
    sky.sun_disc=False
    sky.sun_elevation=math.radians(38)
    sky.sun_rotation=math.radians(25)-data['rover']['odometry'].to_euler().z
    sky.dust_density=1.7
    bg=nodes.get('Background')
    links.new(sky.outputs['Color'],bg.inputs['Color'])
    bg.inputs['Strength'].default_value=.34
    print('NOMAD_REPLAY',len(data['pose']),'joints',len(data['module']),'modules',fov,'deg')
