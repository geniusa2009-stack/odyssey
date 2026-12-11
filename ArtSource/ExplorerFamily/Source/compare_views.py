"""Render the four fixed family views from a saved master. Pass the generation number after --."""
import json
import math
import sys
from pathlib import Path
import bpy
from mathutils import Vector

number=int(sys.argv[sys.argv.index("--")+1])
out=Path(__file__).resolve().parents[1]/"Comparison"/f"G{number}"
out.mkdir(parents=True,exist_ok=True)
scene=bpy.context.scene
scene.frame_set(1)
scene.render.engine="CYCLES"
scene.cycles.device="CPU"
scene.cycles.samples=14
scene.cycles.use_denoising=True
scene.render.threads_mode="FIXED"
scene.render.threads=4
scene.render.resolution_x,scene.render.resolution_y=944,790
scene.render.resolution_percentage=100
scene.render.image_settings.file_format="JPEG"
scene.render.image_settings.quality=94
scene.render.film_transparent=False
camera=bpy.data.objects["CAM_Exterior"]
camera.data.clip_start=.025
shots=[
    ("Front_Three_Quarter",(10.8,20.4,9.2),(0,0,6.65)),
    ("Side",(22,0,6.65),(0,0,6.65)),
    ("Rear",(0,-22,6.65),(0,0,6.65)),
    ("Pilot",(-.76,.82,7.65),(-.53,3.45,7.12)),
]
for name,eye,aim in shots:
    camera.location=eye
    camera.rotation_euler=(Vector(aim)-camera.location).to_track_quat("-Z","Y").to_euler()
    camera.data.type="PERSP" if name=="Pilot" else "ORTHO"
    camera.data.ortho_scale=17.25
    camera.data.lens=19
    scene.camera=camera
    scene.render.filepath=str(out/(name+".jpg"))
    bpy.ops.render.render(write_still=True)
