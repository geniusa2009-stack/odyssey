"""Profile sight lines and per-LOD costs from a saved, unmodified Blender master."""
from math import cos,sin,radians
import json
import sys
from pathlib import Path
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

g=int(sys.argv[sys.argv.index("--")+1])
family=Path(__file__).resolve().parents[1]
base=family.parent/"Explorer" if g==1 else family/f"G{g}"
out=family/f"G{g}"/"Checks"
out.mkdir(exist_ok=True,parents=True)
manifest=json.loads((base/"Exports/Explorer_Assembly.json").read_bytes())
s=bpy.context.scene
s.frame_set(1)
bpy.context.view_layer.update()
eye=Vector(manifest["sockets"]["PilotEye"])
trees={}
for name in manifest["parts"]:
    obj=bpy.data.objects[name]
    verts=[obj.matrix_world@v.co for v in obj.data.vertices]
    trees[name]=BVHTree.FromPolygons(verts,[tuple(f.vertices) for f in obj.data.polygons])
up=Vector((0,.39,.921)).normalized()
right=Vector((1,0,0));toward=right.cross(up).normalized()
deck=manifest["deck_m"]
optics={}
for i,name in enumerate(("FlightDisplay","NavigationDisplay","SystemsDisplay")):
    face=Vector(((i-1)*.71,1.65,deck+(.931 if g==1 else .934)))+toward*(.061 if g==1 else .069)
    samples=[]
    for h in (-.078,0,.078):
        for x in (-.14,0,.14):
            target=face+right*x+up*h
            delta=target-eye
            blockers=[part for part,tree in trees.items() if part!=name and
                      tree.ray_cast(eye,delta.normalized(),delta.length-.003)[0] is not None]
            samples.append(dict(x_m=x,height_m=h,blockers=blockers))
    optics[name]=samples
visible={}
for pitch in range(-30,33,3):
    visible[pitch]=[]
    el=radians(pitch)
    for yaw in range(-90,93,3):
        az=radians(yaw)
        direction=Vector((sin(az)*cos(el),cos(az)*cos(el),sin(el)))
        hits=[k for k,t in trees.items() if t.ray_cast(eye,direction,20)[0] is not None]
        if hits==["PressureWindows"]:visible[pitch].append(yaw)
levels=[]
for i in range(4):
    counts=[]; finishes=set(); sections=0
    for n in manifest["parts"]:
        obj=bpy.data.objects[n+(f"_LOD{i}" if i else "")]
        mesh=obj.data;mesh.calc_loop_triangles()
        counts.append(len(mesh.loop_triangles))
        used={p.material_index for p in mesh.polygons}
        sections+=len(used)
        finishes.update(mesh.materials[k].name for k in used)
    levels.append(dict(lod=i,triangles=sum(counts),sections=sections,materials=sorted(finishes),
                       glb_bytes=(base/"Exports"/f"Explorer_LOD{i}.glb").stat().st_size))
v={"generation":g,"eye_metres":list(eye),"yaw_range_deg":[-90,90],"elevation_range_deg":[-30,30],
   "sample_spacing_deg":3,"samples":sum(61 for _ in visible),"visible_samples":sum(map(len,visible.values())),
   "visible_yaw_by_elevation_deg":visible,"forward_elevations_deg":[pitch for pitch,yaws in visible.items() if 0 in yaws],
   "display_probes":optics,"lods":levels}
(out/"MasterProfile.json").write_text(json.dumps(v,indent=2)+"\n")
print("Pilot optical samples",v["visible_samples"],"/",v["samples"],"forward",v["forward_elevations_deg"])
