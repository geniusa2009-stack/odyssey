"""Import changed rigid modules. Assign stock Explorer finishes and portable source links."""
from pathlib import Path
import os,json,unreal as ue
project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
generation='G4'
suffix='/G4'
prefix='SM_NM4_'
root='/Game/Vehicles/Nomad'+suffix
ex='/Game/Vehicles/Explorer'
art=project/('ArtSource/Nomad'+suffix)
fbx=art/'Interchange'
lib=ue.EditorAssetLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
sm=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
ue.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
spec=json.loads((art/'Checks/Assembly.json').read_text())
mobile=ue.load_asset(ex+'/Finishes/M_EX_Mobile')
glass=ue.load_asset('/Game/Earth/EarthCommand/Engineering/Production/Materials/M_ODY_ProductionGlass')
assert mobile and glass
mel=ue.MaterialEditingLibrary
folder=root+'/Finishes'
coatings={}
# A single editorial finish setting reuses the same four instances and mobile atlas.
condition=os.environ.get('NOMAD_SURFACE','CLEAN').upper()
def finish_values(mode,key,rgb,rough,metal):
    wear={'CLEAN':0.,'USED':.32,'DUSTED':1.}[mode]
    coverage=wear*(.095 if key in ('Rubber','Titanium') else .050)
    rgb=[value*(1-coverage)+dust*coverage for value,dust in zip(rgb,(.34,.24,.167))]
    return rgb,min(.94,rough+.13*wear),metal*(1-coverage)
for key,(rgb,rough,metal) in spec['finishes'].items():
    rgb,rough,metal=finish_values(condition,key,rgb,rough,metal)
    path=folder+'/MI_NM4_'+key
    if lib.does_asset_exist(path):
        m=ue.load_asset(path)
    else:
        m=lib.duplicate_asset(ex+'/Finishes/MI_EX_'+key,path)
        assert m,key
    mel.set_material_instance_vector_parameter_value(m,'BaseColor',ue.LinearColor(*rgb,1))
    mel.set_material_instance_scalar_parameter_value(m,'Roughness',float(rough))
    mel.set_material_instance_scalar_parameter_value(m,'Metallic',float(metal))
    mel.update_material_instance(m)
    assert lib.save_loaded_asset(m,False)
    coatings[key]=m

def link(mesh):
    for i in range(4):assert (fbx/f'LOD{i}'/(mesh.get_name()+'.fbx')).is_file()
    ue.SystemLibrary.execute_console_command(None,'Odyssey.Nomad.LinkSources '+generation+' '+mesh.get_name())
    assert lib.save_loaded_asset(mesh,False)
def model(name):
    asset=prefix+name
    if name not in os.environ.get("NOMAD_REIMPORT","").split(",") and lib.does_asset_exist(root+'/Modules/'+asset):
        mesh=ue.load_asset(root+'/Modules/'+asset)
        if os.environ.get('NOMAD_RELINK')=='1':link(mesh)
        return mesh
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

    for l in range(1,4):
        assert sm.import_lod(mesh,l,str(fbx/('LOD%d'%l)/(asset+'.fbx')))==l,name
    mobile_index=None
    for i,slot in enumerate(mesh.static_materials):
        label=str(slot.material_slot_name)
        if label in ('MobileFinish','M_EX_Mobile'):
            mat=mobile
            mobile_index=i
        elif label=='Glass':mat=glass
        elif label in coatings:mat=coatings[label]
        else:mat=ue.load_asset(ex+'/Finishes/MI_EX_'+label)
        assert mat,(name,label)
        mesh.set_material(i,mat)
    if name not in ('Panorama','HatchPane'):
        if mobile_index is None:
            mesh.add_material(mobile)
            mobile_index=len(mesh.static_materials)-1
        for l in range(2 if name in ('FlightDeck','Lab') else 1,4):
            assert mesh.get_num_sections(l)==1,(name,l)
            sm.set_lod_material_slot(mesh,mobile_index,l,0)
            assert sm.get_lod_material_slot(mesh,l,0)==mobile_index
    assert sm.set_lod_screen_sizes(mesh,[1,.40,.175,.049])
    mesh.set_minimum_lod_for_platform('Android',2)
    link(mesh)
    return mesh

loaded={}
stats={}
for key,name,group,_,_ in spec['instances']:
    if name not in loaded:
        if name in spec['parts']:loaded[name]=model(name)
        elif name in spec['parent_parts']:loaded[name]=ue.load_asset('/Game/Vehicles/Nomad/G3/Modules/SM_NM3_'+name)
        elif name in spec.get('inherited',[]):loaded[name]=ue.load_asset('/Game/Vehicles/Nomad/Modules/SM_NM_'+name)
        else:loaded[name]=ue.load_asset(ex+'/Modules/SM_'+name)
    obj=loaded[name]
    assert obj and sm.get_lod_count(obj)==4 and obj.get_minimum_lod_for_platform('Android')==2,name
    assert all(slot.material_interface for slot in obj.static_materials),name
    stats[key]=dict(triangles=[obj.get_num_triangles(i) for i in range(4)],sections=[obj.get_num_sections(i) for i in range(4)])
    ue.log('NOMAD_PART '+key+' '+str(stats[key]))
report={k:[sum(v[k][i] for v in stats.values()) for i in range(4)] for k in ('triangles','sections')}
report['materials']=sorted({slot.material_interface.get_name() for m in loaded.values() for slot in m.static_materials})
report['modules']=stats
report['android_min_lod']=2
report['finish']=condition
(art/'Checks/Unreal.json').write_text(json.dumps(report,indent=1)+'\n')
assert set(m.get_name() for m in coatings.values())<=set(report['materials'])
ue.log('NOMAD_FINISHES_OK '+str(len(report['materials'])))
ue.log('NOMAD_IMPORT_OK '+str(report['triangles'])+' '+str(report['sections']))
