"""Editor commandlet import of the Blender-authored Explorer. Set ODYSSEY_EXPLORER_FBX to the publish directory."""
import json
import hashlib
import os
from pathlib import Path
import unreal as ue

project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
generation=int(os.environ.get("ODYSSEY_EXPLORER_GENERATION","1"))
assert 1<=generation<=4
art=project/"ArtSource/Explorer" if generation==1 else project/f"ArtSource/ExplorerFamily/G{generation}"
fbx=Path(os.environ.get("ODYSSEY_EXPLORER_FBX",str(art/"Interchange")))
spec=json.loads((art/"Exports/Explorer_Assembly.json").read_text())
bounds=json.loads((fbx/"ExpectedBounds.json").read_text())
root="/Game/Vehicles/Explorer" if generation==1 else f"/Game/Vehicles/ExplorerFamily/G{generation}"
lib=ue.EditorAssetLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
sm_editor=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem) or ue.get_default_object(ue.StaticMeshEditorSubsystem)
mel=ue.MaterialEditingLibrary
ue.SystemLibrary.execute_console_command(None,"Interchange.FeatureFlags.Import.FBX 0")
materials={}
master=ue.load_asset("/Game/Earth/EarthCommand/Materials/M_ODY_HardSurface")
assert master
for key,(color,rough,metal,emissive,opacity) in spec["palette"].items():
    if key=="Glass":
        material=ue.load_asset("/Game/Earth/EarthCommand/Engineering/Production/Materials/M_ODY_ProductionGlass")
        assert material
    else:
        name="MI_EX_"+key
        path=root+"/Finishes/"+name
        material=ue.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,root+"/Finishes",ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(material,master)
        mel.set_material_instance_vector_parameter_value(material,"BaseColor",ue.LinearColor(*color,1))
        mel.set_material_instance_vector_parameter_value(material,"EmissiveColor",ue.LinearColor(*color,1))
        for parameter,value in (("Roughness",rough),("Metallic",metal),("EmissiveStrength",emissive)):
            mel.set_material_instance_scalar_parameter_value(material,parameter,float(value))
        lib.save_loaded_asset(material)
    materials[key]=material

# The mobile meshes use one opaque section per moving part and one for the glazing.
# All three lookup maps share the same 64 x 4 texel coordinates from the Blender export.
atlas_name="M_EX_Mobile"
atlas_path=root+"/Finishes/"+atlas_name
mobile=ue.load_asset(atlas_path) if lib.does_asset_exist(atlas_path) else tools.create_asset(atlas_name,root+"/Finishes",ue.Material,ue.MaterialFactoryNew())
existing_graph=all(mel.get_material_property_input_node(mobile,property_id) for property_id in
                   (ue.MaterialProperty.MP_BASE_COLOR,ue.MaterialProperty.MP_METALLIC,
                    ue.MaterialProperty.MP_ROUGHNESS,ue.MaterialProperty.MP_EMISSIVE_COLOR))
for channel in ("Color","ORM","Emission"):
    texname="EX_"+channel
    texpath=root+"/Finishes/"+texname
    task=ue.AssetImportTask()
    task.filename=str(art/"Exports"/(texname+".png"))
    task.destination_path=root+"/Finishes"
    task.automated=True
    task.replace_existing=True
    task.save=False
    tools.import_asset_tasks([task])
    texture=ue.load_asset(texpath)
    assert texture,texpath
    texture.set_editor_property("srgb",channel!="ORM")
    texture.set_editor_property("filter",ue.TextureFilter.TF_NEAREST)
    texture.set_editor_property("mip_gen_settings",ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    if channel=="ORM": texture.set_editor_property("compression_settings",ue.TextureCompressionSettings.TC_MASKS)
    lib.save_loaded_asset(texture)
    if existing_graph: continue
    tex=mel.create_material_expression(mobile,ue.MaterialExpressionTextureSample)
    tex.texture=texture
    if channel=="ORM":
        tex.sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS
        mel.connect_material_property(tex,"G",ue.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(tex,"B",ue.MaterialProperty.MP_METALLIC)
    elif channel=="Color":
        mel.connect_material_property(tex,"RGB",ue.MaterialProperty.MP_BASE_COLOR)
    else:
        strength=mel.create_material_expression(mobile,ue.MaterialExpressionMultiply)
        strength.set_editor_property("const_b",2.4)
        mel.connect_material_expressions(tex,"RGB",strength,"A")
        mel.connect_material_property(strength,"",ue.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(mobile)
lib.save_loaded_asset(mobile)
materials["MobileFinish"]=mobile

out=art/"Checks/Unreal_Import.json"
previous=json.loads(out.read_text()) if out.exists() else {}
report={}
for name,part in spec["parts"].items():
    asset="SM_"+name
    signature=hashlib.sha256(b"Explorer static mesh v3")
    for level in range(4): signature.update((fbx/f"LOD{level}"/(asset+".fbx")).read_bytes())
    signature.update(json.dumps(part,sort_keys=True).encode())
    if name=="PressureVessel": signature.update(json.dumps(spec["sockets"],sort_keys=True).encode())
    digest=signature.hexdigest()
    if previous.get(name,{}).get("source_sha256")==digest and lib.does_asset_exist(root+"/Modules/"+asset):
        report[name]=previous[name]
        continue
    ui=ue.FbxImportUI()
    ui.automated_import_should_detect_type=False
    ui.mesh_type_to_import=ue.FBXImportType.FBXIT_STATIC_MESH
    ui.import_as_skeletal=False
    ui.import_mesh=True
    ui.import_textures=False
    ui.import_materials=False
    data=ui.static_mesh_import_data
    data.combine_meshes=True
    data.auto_generate_collision=False
    data.one_convex_hull_per_ucx=True
    data.generate_lightmap_u_vs=False
    data.build_nanite=False
    data.distance_field_resolution_scale=0.0
    data.convert_scene=False
    data.convert_scene_unit=True
    data.normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    t=ue.AssetImportTask()
    t.filename=str(fbx/"LOD0"/(asset+".fbx"))
    t.destination_path=root+"/Modules"
    t.destination_name=asset
    t.automated=True
    t.replace_existing=True
    t.replace_existing_settings=True
    t.save=False
    t.options=ui
    tools.import_asset_tasks([t])
    meshes=[o for o in t.get_objects() if isinstance(o,ue.StaticMesh)]
    assert len(meshes)==1,(asset,meshes)
    mesh=meshes[0]
    box=mesh.get_bounding_box()
    actual=[[row.x,row.y,row.z] for row in (box.min,box.max)]
    err=max(abs(a-b) for u,v in zip(actual,bounds[name]) for a,b in zip(u,v))
    assert err<0.6,(name,"bounds difference in cm",err,actual,bounds[name])
    count=sm_editor.get_convex_collision_count(mesh)
    assert count==len(part["collision"]),(name,"collision",count,len(part["collision"]))
    for lod in range(1,4):
        result=sm_editor.import_lod(mesh,lod,str(fbx/f"LOD{lod}"/(asset+".fbx")))
        assert result==lod,(name,lod,result)
    mobile_slot=None
    for index,slot in enumerate(mesh.static_materials):
        finish=str(slot.material_slot_name)
        if finish=="M_EX_Mobile": finish="MobileFinish"
        assert finish in materials,(name,finish)
        mesh.set_material(index,materials[finish])
        if finish=="MobileFinish": mobile_slot=index
    if name!="PressureWindows" and mobile_slot is None:
        mesh.add_material(mobile)
        mobile_slot=len(mesh.static_materials)-1
    for lod in (2,3):
        assert mesh.get_num_sections(lod)==1,(name,lod,"expected one mobile section",mesh.get_num_sections(lod))
        if name!="PressureWindows":
            sm_editor.set_lod_material_slot(mesh,mobile_slot,lod,0)
            assert sm_editor.get_lod_material_slot(mesh,lod,0)==mobile_slot
    assert sm_editor.set_lod_screen_sizes(mesh,[1,.48,.22,.065])
    mesh.set_minimum_lod_for_platform("Android",2)
    assert sm_editor.get_lod_count(mesh)==4
    if name=="PressureVessel":
        for key,(x,y,z) in spec["sockets"].items():
            socket=mesh.find_socket(key)
            if not socket:
                socket=ue.new_object(ue.StaticMeshSocket,outer=mesh)
                socket.set_editor_property("socket_name",key)
                mesh.add_socket(socket)
            pos=ue.Vector(z*100,-x*100,y*100)
            socket.set_editor_property("relative_location",pos)
            assert mesh.find_socket(key) and (socket.relative_location-pos).length()<.1,(name,key)
    assert lib.save_loaded_asset(mesh)
    report[name]={"source_sha256":digest,"bounds_error_cm":round(err,3),"convex":count,"triangles":[mesh.get_num_triangles(i) for i in range(4)],
                  "sections":[mesh.get_num_sections(i) for i in range(4)],"android_min_lod":mesh.get_minimum_lod_for_platform("Android")}
    out.write_text(json.dumps({**previous,**report},indent=2))
    print("EXPLORER_IMPORTED",name,report[name])
out.write_text(json.dumps(report,indent=2))
print("EXPLORER_IMPORT_COMPLETE",len(report))
