"""Render the saved articulated Explorer in its exterior and traversable cabin configurations."""
from pathlib import Path
import bpy
import bmesh
from mathutils import Quaternion, Vector
import math

root=Path(bpy.data.filepath).parent
out=root/"Evidence"
out.mkdir(exist_ok=True)
s=bpy.context.scene
s.cycles.samples=16
s.cycles.device="CPU"
s.render.resolution_x=1120
s.render.resolution_y=900
s.render.threads_mode="FIXED"
s.render.threads=5
def travel(name,fraction):
    o=bpy.data.objects[name]
    o.animation_data_clear()
    axis=Vector(o["motion_axis"])
    amount=o["motion_travel"]*fraction
    if o["motion_type"]=="rotate":
        o.rotation_quaternion=Quaternion(axis,math.radians(amount))
    else:
        o.location+=axis*amount
for shot in ("Exterior","Boarding","Airlock","Bridge","Pilot"):
    if shot=="Boarding":
        for name in ("EntryHatch","InnerDoorPort","InnerDoorStarboard","BoardingLift"):
            travel(name,1)
    s.camera=bpy.data.objects["CAM_"+shot]
    s.render.filepath=str(out/(shot+".jpg"))
    s.render.image_settings.file_format="JPEG"
    s.render.image_settings.quality=93
    bpy.ops.render.render(write_still=True)

# A documented inspection section on a temporary render copy. Keep the flight-deck floor,
# airlock and outer hull below the windows so the rooms can be read within the shell.
for name in ("PressureVessel","ServicePanels","PressureDeck","CanopyFrames","PressureWindows"):
    obj=bpy.data.objects[name]
    bm=bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],
                          plane_co=(0,0,7.27),plane_no=(0,0,1),clear_outer=True)
    bm.to_mesh(obj.data)
    bm.free()
for name in ("CabinLuminaires","OverheadControls","PositionLights","RCSManifolds","StudioGround"):
    bpy.data.objects[name].hide_render=True
# Open the airlock liner roof in the same inspection section.
obj=bpy.data.objects["AirlockLiner"]
bm=bmesh.new()
bm.from_mesh(obj.data)
bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],
                      plane_co=(0,0,7.20),plane_no=(0,0,1),clear_outer=True)
bm.to_mesh(obj.data)
bm.free()
s.camera=bpy.data.objects["CAM_Exterior"]
s.camera.location=(3.2,-7.9,19)
s.camera.rotation_euler=(Vector((0,-.85,6.75))-s.camera.location).to_track_quat("-Z","Y").to_euler()
s.camera.data.type="ORTHO"
s.camera.data.ortho_scale=10.1
s.render.filepath=str(out/"CabinSection.jpg")
bpy.ops.render.render(write_still=True)
