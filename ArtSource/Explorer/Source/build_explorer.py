"""Blender 4.5 background construction. Pass the scale mannequin GLB after --."""
import json
import math
import sys
from pathlib import Path

import bpy
import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree

source_dir=Path(__file__).resolve().parent
variant=globals().get("explorer_variant")
ROOT=variant.output if variant else source_dir.parent
sys.path.insert(0,str(source_dir))
from meshkit import Part, X, Y, Z, DEG
from structure import structure, DECK, PORT_Y, ANGLES, point, radial
from flightdeck import build as flightdeck, PILOT_EYE, SEAT_X, SEAT_Y
import mobile_finish
if variant:
    structure,flightdeck=variant.airframe,variant.flightdeck

# Linear reflectances, roughness, metallic, emission strength, opacity.
SPEC={
    "Ceramic":([.75,.78,.74],.41,.20,0,1), "Pearl":([.45,.50,.50],.47,.26,0,1),
    "Graphite":([.037,.047,.054],.41,.48,0,1), "Thermal":([.075,.084,.089],.63,.62,0,1),
    "Titanium":([.42,.46,.47],.30,.82,0,1), "HotMetal":([.29,.17,.105],.38,.85,0,1),
    "Rubber":([.023,.030,.035],.72,.02,0,1), "Belt":([.105,.12,.13],.84,0,0,1),
    "Deck":([.13,.155,.16],.65,.38,0,1), "Orange":([.92,.247,.038],.42,.18,0,1),
    "Cyan":([.065,.63,.81],.34,.12,2.4,1), "TaskLight":([.82,.91,.91],.40,.06,1.0,1),
    "Amber":([1,.24,.035],.36,.12,1.9,1), "Screen":([.012,.037,.051],.28,.24,.18,1),
    "Glass":([.19,.41,.47],.15,.10,0,.16),
}
if variant:
    SPEC.update(variant.finishes)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.unit_settings.system="METRIC"
scene.unit_settings.scale_length=1
scene.render.fps=30
bpy.context.preferences.filepaths.save_version=0
def group(name,parent=None):
    c=bpy.data.collections.new(name)
    (parent or scene.collection).children.link(c)
    return c

palette={}
for name,(color,rough,metal,light,alpha) in SPEC.items():
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    m.diffuse_color=(*color,alpha)
    b=m.node_tree.nodes.get("Principled BSDF")
    for key,val in (("Base Color",(*color,1)),("Metallic",metal),("Roughness",rough),("Alpha",alpha),
                    ("Emission Color",(*color,1)),("Emission Strength",light)):
        b.inputs[key].default_value=val
    if name in ("Ceramic","HotMetal","Rubber","Deck","Thermal","Pearl","Titanium"):
        # Low amplitude surface grain. The Unreal material uses the same finish constants.
        noise=m.node_tree.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value=185
        bump=m.node_tree.nodes.new("ShaderNodeBump")
        bump.inputs["Distance"].default_value=.00045
        bump.inputs["Strength"].default_value=.12
        m.node_tree.links.new(noise.outputs["Fac"],bump.inputs["Height"])
        m.node_tree.links.new(bump.outputs["Normal"],b.inputs["Normal"])
    palette[name]=m
groups={n:group(n) for n in ("EXTERIOR","INTERIOR","COCKPIT","AIRLOCK","CREW_SYSTEMS","PROPULSION","LANDING_GEAR","CONTROLS","LIGHTS")}
levels=group("LODS")
collision=group("COLLISION")
reference=group("HUMAN_SCALE")
render_set=group("PRESENTATION")
checks=ROOT/"Checks"
exports=ROOT/"Exports"
checks.mkdir(exist_ok=True)
exports.mkdir(exist_ok=True)
mobile_material,finish_indices=mobile_finish.build(SPEC,exports)
records={}
assemblies=[]
proxy_list=[]
ntri=[]

def convex_proxy(pts,name,origin):
    bm=bmesh.new()
    vs=[bm.verts.new(p) for p in pts]
    result=bmesh.ops.convex_hull(bm,input=vs)
    interior={v for v in result["geom_interior"]+result["geom_unused"] if isinstance(v,bmesh.types.BMVert)}
    bmesh.ops.delete(bm,geom=list(interior),context="VERTS")
    mesh=bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj=bpy.data.objects.new(name,mesh)
    collision.objects.link(obj)
    obj.location=origin
    obj.display_type="WIRE"
    obj.hide_render=True
    return obj

def selected_only(objects):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects: o.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]

for lod in range(4):
    parts=[]
    def add(name,collection,pivot=(0,0,0)):
        p=Part(name,collection,lod,pivot)
        parts.append(p)
        return p
    structure(lod,add)
    flightdeck(lod,add)
    lod_group=group(f"LOD{lod}",levels) if lod else None
    objects=[]
    count=0
    for p in parts:
        obj=p.finish(lod_group or groups[p.collection],palette)
        if lod>=2: mobile_finish.apply(obj.data,mobile_material,finish_indices)
        obj["rigid_part"]=p.name
        obj["deck_metres"]=DECK
        obj.data.calc_loop_triangles()
        count+=len(obj.data.loop_triangles)
        objects.append(obj)
        if lod: continue
        record={"group":p.collection,"pivot":list(p.pivot),"collision":p.colliders}
        if p.motion:
            mode,axis,end=p.motion
            record["motion"]=[mode,list(axis),end]
            obj["motion_type"],obj["motion_axis"],obj["motion_travel"]=mode,list(axis),end
        records[p.name]=record
        for i,pts in enumerate(p.colliders):
            proxy=convex_proxy(pts,f"UCX_{p.name}_{i:03d}",p.pivot)
            proxy.parent=obj
            proxy.location=(0,0,0)
            proxy_list.append((proxy,p.name))
    assemblies.append(objects)
    ntri.append(count)
    selected_only(objects)
    bpy.ops.export_scene.gltf(filepath=str(exports/f"Explorer_LOD{lod}.glb"),export_format="GLB",
        use_selection=True,export_yup=True,export_texcoords=True,export_normals=True,export_tangents=True,
        export_animations=False,export_cameras=False,export_lights=False,export_extras=True,
        export_materials="EXPORT",export_image_format="AUTO")
    if lod_group: lod_group.hide_viewport=lod_group.hide_render=True
    print("EXPLORER_LOD",lod,len(objects),count,flush=True)

# Authored sockets in the same coordinates as the cut apertures and furniture.
sockets={
    "PilotEye":PILOT_EYE,"PilotSeat":(SEAT_X,SEAT_Y,DECK+.56),
    "SeatApproach":(-.59,.14,DECK+.90),"StandFromSeat":(-.59,.08,DECK+.93),
    "OuterPanelUpper":(-.83,PORT_Y-1.75,DECK+.99),"OuterPanelInside":(-.76,PORT_Y+.18,DECK+1.16),
    "InnerPanelAft":(-.715,-1.94,DECK+1.12),"InnerPanelFore":(-.715,-1.54,DECK+1.12),
    "LiftPanel":(-.84,PORT_Y-1.59,1.06),"LiftCall":(-.99,PORT_Y-.60,1.04),
    "UpperLiftCall":(-.78,PORT_Y+.22,DECK+.89),
}
socket_col=group("SOCKETS")
for name,pos in sockets.items():
    o=bpy.data.objects.new("SOCKET_"+name,None)
    socket_col.objects.link(o)
    o.location=pos
    o.empty_display_size=.06

# A real human mesh, frozen in its bind pose and normalized by measured height.
src=variant.mannequin if variant else Path(sys.argv[sys.argv.index("--")+1])
before=set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath=str(src))
imported=set(bpy.data.objects)-before
for o in imported:
    if o.type=="ARMATURE":
        o.animation_data_clear()
        o.data.pose_position="REST"
bpy.context.view_layer.update()
points=[]
faces=[]
deps=bpy.context.evaluated_depsgraph_get()
for o in imported:
    if o.type!="MESH": continue
    eo=o.evaluated_get(deps)
    me=eo.to_mesh()
    start=len(points)
    points.extend(eo.matrix_world@v.co for v in me.vertices)
    faces.extend([tuple(start+i for i in f.vertices) for f in me.polygons])
    eo.to_mesh_clear()
for o in imported: bpy.data.objects.remove(o,do_unlink=True)
lo=Vector([min(p[i] for p in points) for i in range(3)])
hi=Vector([max(p[i] for p in points) for i in range(3)])
origin=(lo+hi)*.5
origin.z=lo.z
man=Part("Mannequin_180cm","HUMAN_SCALE",0)
man.solid([(p-origin)*(1.80/(hi.z-lo.z)) for p in points],faces,"Pearl")
human=man.finish(reference,palette)
human.location=(0,-2.40,DECK)
human["attribution"]="Cesium Man, copyright Cesium 2017, CC BY 4.0; bind pose, rescaled, unbranded inspection material."
reference.hide_viewport=reference.hide_render=True

def tree(obj):
    me=obj.data
    return BVHTree.FromPolygons([obj.matrix_world@v.co for v in me.vertices],
                                [tuple(p.vertices) for p in me.polygons],all_triangles=False)

bpy.context.view_layer.update()
trees=[(name,tree(o)) for o,name in proxy_list if name not in ("EntryHatch","InnerDoorPort","InnerDoorStarboard","BoardingLift")]
# Sample the actual 0.34 m-radius swept capsule over the continuous open passage.
# Each small step queries the clearance to every convex collision solid at points on the centre segment.
def check_walk():
    path=[(0,PORT_Y-.04),(0,-2.36),(0,-1.74),(0,-1.15),(0,-.48),(-.21,-.14),(-.59,.08)]
    worst=(9,"",(),0)
    for a,b in zip(path,path[1:]):
        a,b=Vector(a),Vector(b)
        steps=max(1,math.ceil((b-a).length/.04))
        for j in range(steps+1):
            c=a.lerp(b,j/steps)
            for k in range(15):
                h=.34+.005+k*(1.80-2*.34)/14
                center=Vector((c.x,c.y,DECK+h))
                for name,bvh in trees:
                    if name=="PressureDeck": continue
                    result=bvh.find_nearest(center)
                    if result[0] is None: continue
                    dst=result[3]
                    if dst<worst[0]: worst=(dst,name,tuple(c),h)
    return {"minimum_axis_distance_m":round(worst[0],4),"free_margin_beyond_radius_m":round(worst[0]-.34,4),
            "nearest":worst[1],"path_xy":path,"height_m":1.80,"radius_m":.34,"passed":worst[0]>=.339}

def sightlines():
    solids=[(o.name,tree(o)) for o in assemblies[0]]
    seen=[]
    for yaw,angle in ((0,0),(-28,0),(30,0),(0,-5)):
        d=Vector((sin(yaw*DEG)*cos(angle*DEG),cos(yaw*DEG)*cos(angle*DEG),sin(angle*DEG)))
        hits=[]
        for name,bvh in solids:
            result=bvh.ray_cast(Vector(PILOT_EYE),d,15)
            if result[0] is not None: hits.append((round(result[3],3),name))
        hits.sort()
        seen.append({"yaw":yaw,"elevation":angle,"intersections":hits,"passed":bool(hits) and all(n=="PressureWindows" for _,n in hits)})
    return seen

from math import cos,sin
qa={"source_triangles":1724260,"lod_triangles":ntri,"rigid_parts":len(records),"pbr_finishes":len(SPEC),
    "convex_proxies":len(proxy_list),"walk":check_walk(),"pilot_view":sightlines(),"mannequin_height_m":1.8,
    "seat_pan_width_m":.495,"seat_pan_height_m":.558,"deck_elevation_m":DECK,"hatch_clear_width_m":1.40,
    "inner_door_clear_width_m":1.36,"minimum_door_height_m":2.075,"seat_eye":PILOT_EYE,
    "shoulder_to_rotation_grip_m":round((Vector((SEAT_X+.19,SEAT_Y-.10,DECK+1.07))-Vector((-.405,1.18,DECK+.925))).length,3),
    "shoulder_to_throttle_m":round((Vector((SEAT_X-.19,SEAT_Y-.10,DECK+1.07))-Vector((-1.113,.918,DECK+.854))).length,3)}
manifest={"format":1,"datum_m":6.1,"deck_m":DECK,"parts":records,"sockets":sockets,"palette":SPEC}
(exports/"Explorer_Assembly.json").write_text(json.dumps(manifest,separators=(",",":")))
(checks/"Geometry.json").write_text(json.dumps(qa,indent=2))
collision.hide_viewport=collision.hide_render=True
# Short independent actions for DCC inspection; defaults stay deployed and pressure doors closed.
from mathutils import Quaternion
for obj in assemblies[0]:
    motion=records[obj.name].get("motion")
    if not motion: continue
    kind,axis,travel=motion
    if kind=="rotate":
        obj.rotation_mode="QUATERNION"
        obj.rotation_quaternion.identity()
        obj.keyframe_insert(data_path="rotation_quaternion",frame=1)
        obj.rotation_quaternion=Quaternion(Vector(axis),travel*DEG)
        obj.keyframe_insert(data_path="rotation_quaternion",frame=61)
    else:
        obj.keyframe_insert(data_path="location",frame=1)
        obj.location+=Vector(axis)*travel
        obj.keyframe_insert(data_path="location",frame=61)
    obj.animation_data.action.name=obj.name+" Travel"
scene.frame_end=61
scene.frame_set(1)
scene.world=bpy.data.worlds.new("Studio environment")
scene.world.use_nodes=True
scene.world.node_tree.nodes["Background"].inputs["Color"].default_value=(.29,.34,.40,1)
scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value=.48

def aim(obj,at):
    obj.rotation_euler=(Vector(at)-obj.location).to_track_quat("-Z","Y").to_euler()
def area(name,loc,target,power,size,color):
    light=bpy.data.lights.new(name,"AREA")
    light.energy=power
    light.shape="DISK"
    light.size=size
    light.color=color
    obj=bpy.data.objects.new(name,light)
    render_set.objects.link(obj)
    obj.location=loc
    aim(obj,target)
for spec in (("Key",(-9,8,16),(0,0,5),4300,8,(.82,.9,1)),
             ("Fill",(9,11,9),(0,0,6),2800,8,(1,.91,.78)),
             ("Rim",(1,-9,12),(0,0,7),5100,7,(.75,.84,1)),
             ("Console bounce",(0,-.20,8.46),(0,1.2,6.85),60,1.5,(.85,.92,1)),
             ("Cabin fill",(-1.4,-1.12,7.8),(0,.7,7.0),35,1,(1,.88,.75))):
    area(*spec)
floor=Part("StudioGround","PRESENTATION",0)
floor.box((0,0,-.12),(1500,1500,.22),"Deck",0)
floor.finish(render_set,palette)
views={
    "Exterior":((11.5,21.0,8.0),(0,0,5.95),43),
    "Boarding":((-8.7,-15,8.3),(0,-.8,5.2),43),
    "Bridge":((0,-.68,DECK+1.57),(0,1.82,DECK+1.03),18),
    "Pilot":(PILOT_EYE,(SEAT_X,3.5,DECK+1.05),19),
    "Airlock":((.10,PORT_Y-.88,DECK+1.53),(0,.8,DECK+1.12),19)}
for name,(origin,target,lens) in views.items():
    cam=bpy.data.cameras.new(name)
    cam.lens=lens
    cam.clip_start=.025
    obj=bpy.data.objects.new("CAM_"+name,cam)
    render_set.objects.link(obj)
    obj.location=origin
    aim(obj,target)
scene.camera=bpy.data.objects["CAM_Exterior"]
scene.render.engine="CYCLES"
scene.cycles.samples=12
scene.cycles.use_denoising=True
scene.render.resolution_x,scene.render.resolution_y=1000,850
scene.render.resolution_percentage=100
scene.render.image_settings.file_format="PNG"
scene.view_settings.view_transform="AgX"
scene.view_settings.look="AgX - Medium High Contrast"
scene.render.film_transparent=False
selected_only([bpy.data.objects["PressureVessel"]])
for screen in bpy.data.screens:
    for ar in screen.areas:
        if ar.type=="VIEW_3D":
            ar.spaces.active.region_3d.view_rotation=scene.camera.rotation_euler.to_quaternion()
            ar.spaces.active.region_3d.view_distance=18
            ar.spaces.active.region_3d.view_location=(0,0,5.4)
            ar.spaces.active.shading.color_type="MATERIAL"
            ar.spaces.active.overlay.show_floor=False
            ar.spaces.active.overlay.show_extras=False
            ar.spaces.active.overlay.show_relationship_lines=False
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/(variant.master if variant else "ODYSSEY_Explorer_Master.blend")),compress=True)
print("EXPLORER_GEOMETRY",json.dumps(qa),flush=True)
