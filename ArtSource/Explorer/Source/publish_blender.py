"""Run in the saved master. Export the Unreal FBX interchange and photograph the real meshes."""
import json
import os
import sys
from pathlib import Path
import bpy
from mathutils import Matrix, Vector

root=Path(bpy.data.filepath).parent
scene=bpy.context.scene
out=Path(sys.argv[sys.argv.index("--")+1])
out.mkdir(parents=True,exist_ok=True)
manifest=json.loads((root/"Exports/Explorer_Assembly.json").read_text())
names=list(manifest["parts"])
# Set the Blender scene axes for the Unreal body frame (+X vertical, +Z forward).
# FBX's right-handed to Unreal left-handed conversion reflects Y on import.
body=Matrix(((0,0,1,0),(1,0,0,0),(0,1,0,0),(0,0,0,1)))
for lod in range(1,4):
    bpy.data.collections[f"LOD{lod}"].hide_viewport=False
bpy.data.collections["COLLISION"].hide_viewport=False
temp=bpy.data.collections.new("FBX transfer")
scene.collection.children.link(temp)
def clone(src,name):
    mesh=src.data.copy()
    mesh.transform(body)
    obj=bpy.data.objects.new(name,mesh)
    temp.objects.link(obj)
    return obj
def clear(items):
    for o in items:
        me=o.data if o.type=="MESH" else None
        bpy.data.objects.remove(o,do_unlink=True)
        if me: bpy.data.meshes.remove(me)
bounds={}
for lod in range(4):
    directory=out/f"LOD{lod}"
    directory.mkdir(exist_ok=True)
    for name in names:
        source=bpy.data.objects.get(name+(f"_LOD{lod}" if lod else ""))
        if source is None:
            continue
        # Rename transient objects with a prefix that cannot collide with master names.
        output_name="SM_"+name
        base=clone(source,output_name)
        items=[base]
        if lod==0:
            for i,h in enumerate(manifest["parts"][name]["collision"]):
                items.append(clone(bpy.data.objects[f"UCX_{name}_{i:03}"],f"UCX_{output_name}_{i:03}"))
            if name=="PressureVessel":
                for socket,coords in manifest["sockets"].items():
                    o=bpy.data.objects.new("SOCKET_"+output_name+"_"+socket,None)
                    temp.objects.link(o)
                    o.parent=base
                    o.location=body @ Vector(coords)
                    items.append(o)
            vv=[v.co for v in source.data.vertices]
            ue=[(v.z*100,-v.x*100,v.y*100) for v in vv]
            bounds[name]=[[round(f(p[i] for p in ue),3) for i in range(3)] for f in (min,max)]
        bpy.ops.object.select_all(action="DESELECT")
        for o in items:o.select_set(True)
        bpy.context.view_layer.objects.active=base
        bpy.ops.export_scene.fbx(filepath=str(directory/(output_name+".fbx")),use_selection=True,
            object_types={"MESH","EMPTY"},axis_forward="-Y",axis_up="Z",use_space_transform=False,
            bake_anim=False,add_leaf_bones=False,mesh_smooth_type="FACE",use_mesh_modifiers=False,
            apply_scale_options="FBX_SCALE_UNITS",path_mode="AUTO")
        clear(items)
(out/"ExpectedBounds.json").write_text(json.dumps(bounds))
