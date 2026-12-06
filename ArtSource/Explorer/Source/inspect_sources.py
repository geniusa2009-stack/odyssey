"""Run in Blender, before master construction. Arguments: source directory, report directory."""
import hashlib
import json
import sys
from collections import Counter
from pathlib import Path

import bpy
import bmesh
from mathutils import Vector

src, out = map(Path, sys.argv[sys.argv.index("--") + 1:])
out.mkdir(parents=True, exist_ok=True)
items = {
    "Exterior": "Meshy_AI_First_Odyssey_Spacecraft_20261204_texture.glb",
    "Airlock": "Meshy_AI_Odyssey_Airlock_Corridor_20261204_texture.glb",
    "Bridge": "Meshy_AI_Stellar_Command_Bridge_20261204_texture.glb",
}
report = {}
for label, filename in items.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(src / filename))
    objects = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    record = {"file": filename, "sha256": hashlib.sha256((src / filename).read_bytes()).hexdigest(),
              "images": {im.name: list(im.size) for im in bpy.data.images}, "meshes": []}
    for obj in objects:
        data = obj.data
        bm = bmesh.new()
        bm.from_mesh(data)
        before = len(bm.verts)
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.000001)
        edges = Counter(len(e.link_faces) for e in bm.edges)
        duplicates = before - len(bm.verts)
        low_area = sum(f.calc_area() < 1e-13 for f in bm.faces)
        points = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
        record["meshes"].append({
            "object": obj.name, "vertices": before, "faces": len(data.polygons),
            "bounds_xyz_blender": [[round(fn(p[i] for p in points), 5) for i in range(3)] for fn in (min, max)],
            "uv_layers": [u.name for u in data.uv_layers], "material_slots": len(obj.material_slots),
            "seam_or_coincident_vertices_at_1e_6": duplicates,
            "boundary_edges_after_weld": edges[1], "edges_with_more_than_two_faces_after_weld": sum(n for k,n in edges.items() if k>2),
            "faces_below_area_1e_13_after_weld": low_area,
        })
        bm.free()
    report[label] = record
    print("EXPLORER_SOURCE", label, record, flush=True)
(out / "Source_Audit.json").write_text(json.dumps(report, indent=2))
