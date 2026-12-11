"""Validate the delivered exchange files independently of the Blender scene and Unreal importer."""
import hashlib
import json
import math
import struct
from pathlib import Path

art=globals().get("art_root",Path(__file__).resolve().parents[1])
manifest=json.loads((art/"Exports/Explorer_Assembly.json").read_text())
def read_accessor(doc,binary,index):
    a=doc["accessors"][index]
    v=doc["bufferViews"][a["bufferView"]]
    fmt={5121:"B",5123:"H",5125:"I",5126:"f"}[a["componentType"]]
    n={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4}[a["type"]]
    size=n*struct.calcsize(fmt)
    start=v.get("byteOffset",0)+a.get("byteOffset",0)
    stride=v.get("byteStride",size)
    return [struct.unpack_from("<"+fmt*n,binary,start+i*stride) for i in range(a["count"])]

results=[]
for lod in range(4):
    path=art/"Exports"/f"Explorer_LOD{lod}.glb"
    data=path.read_bytes()
    assert struct.unpack_from("<4sII",data)==(b"glTF",2,len(data))
    length,kind=struct.unpack_from("<I4s",data,12)
    assert kind==b"JSON"
    doc=json.loads(data[20:20+length])
    blength,bkind=struct.unpack_from("<I4s",data,20+length)
    binary=memoryview(data)[28+length:]
    assert bkind==b"BIN\0" and len(binary)==blength
    names={n["name"].removesuffix(f"_LOD{lod}") for n in doc["nodes"] if "mesh" in n}
    assert names==set(manifest["parts"])
    triangles=sections=tiny=0
    for mesh in doc["meshes"]:
        for prim in mesh["primitives"]:
            attrs=prim["attributes"]
            pos=read_accessor(doc,binary,attrs["POSITION"])
            norms=read_accessor(doc,binary,attrs["NORMAL"])
            uv=read_accessor(doc,binary,attrs["TEXCOORD_0"])
            assert all(math.isfinite(v) for array in (pos,norms,uv) for row in array for v in row)
            assert all(.99<sum(v*v for v in norm)<1.01 for norm in norms)
            idx=[x[0] for x in read_accessor(doc,binary,prim["indices"])]
            assert len(idx)%3==0 and max(idx)<len(pos)
            triangles+=len(idx)//3
            sections+=1
            for k in range(0,len(idx),3):
                a,b,c=(pos[j] for j in idx[k:k+3])
                u=[b[i]-a[i] for i in range(3)]
                v=[c[i]-a[i] for i in range(3)]
                cross=[u[(i+1)%3]*v[(i+2)%3]-u[(i+2)%3]*v[(i+1)%3] for i in range(3)]
                tiny+=sum(x*x for x in cross)<4e-24
    results.append({"lod":lod,"rigid_meshes":len(names),"triangles":triangles,"material_sections":sections,
        "materials":len(doc["materials"]),"embedded_images":len(doc.get("images",[])),
        "triangles_below_1e-12_square_metres":tiny,"sha256":hashlib.sha256(data).hexdigest()})
(art/"Checks/Exchange.json").write_text(json.dumps(results,indent=2)+"\n")
print(json.dumps(results,indent=2))
