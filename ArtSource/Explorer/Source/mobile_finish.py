"""Three 64 x 4 texel lookup tables replace opaque material sections on the two mobile LODs."""
import bpy

def build(spec,folder):
    keys=list(spec)
    m=bpy.data.materials.new("MobileFinish")
    m.use_nodes=True
    nodes=m.node_tree.nodes
    link=m.node_tree.links.new
    shader=nodes.get("Principled BSDF")
    shader.inputs["Emission Strength"].default_value=2.4
    coords={}
    for i,key in enumerate(keys): coords[key]=((i*4+2)/64,.5)
    for channel in ("Color","ORM","Emission"):
        image=bpy.data.images.new("EX_"+channel,64,4,alpha=False)
        image.colorspace_settings.name="Non-Color" if channel=="ORM" else "sRGB"
        data=[]
        for y in range(4):
            for x in range(64):
                color,rough,metal,light,_=spec[keys[min(x//4,len(keys)-1)]]
                c=color if channel=="Color" else (1,rough,metal) if channel=="ORM" else [v*light/2.4 for v in color]
                # Blender byte-image pixel storage is in the image's assigned color space.
                if channel!="ORM": c=[12.92*v if v<.0031308 else 1.055*v**(1/2.4)-.055 for v in c]
                data.extend((*c,1))
        image.pixels.foreach_set(data)
        image.filepath_raw=str(folder/(image.name+".png"))
        image.file_format="PNG"
        image.save()
        image.pack()
        tex=nodes.new("ShaderNodeTexImage")
        tex.image=image
        tex.interpolation="Closest"
        if channel=="ORM":
            split=nodes.new("ShaderNodeSeparateColor")
            link(tex.outputs["Color"],split.inputs["Color"])
            link(split.outputs["Green"],shader.inputs["Roughness"])
            link(split.outputs["Blue"],shader.inputs["Metallic"])
        else: link(tex.outputs["Color"],shader.inputs["Base Color" if channel=="Color" else "Emission Color"])
    return m,coords

def apply(mesh,material,coords):
    if all(s.name=="Glass" for s in mesh.materials): return
    uv=mesh.uv_layers.active
    for poly in mesh.polygons:
        value=coords[mesh.materials[poly.material_index].name]
        # Keep a non-zero UV footprint for tangent and binormal construction. All
        # corners stay within this finish's four texel columns at nearest filtering.
        points=[tuple(uv.data[li].uv) for li in poly.loop_indices]
        u,v=zip(*points)
        u0,u1,v0,v1=min(u),max(u),min(v),max(v)
        for li,(s,t) in zip(poly.loop_indices,points):
            uv.data[li].uv=(value[0]+.024*((s-u0)/max(u1-u0,1e-12)-.5),
                             value[1]+.7*((t-v0)/max(v1-v0,1e-12)-.5))
    mesh.materials.clear()
    mesh.materials.append(material)
