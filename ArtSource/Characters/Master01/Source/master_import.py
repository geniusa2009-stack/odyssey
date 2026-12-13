"""Build native materials, skeletal meshes, morphs and LODs in ODYSSEY's editor."""
from pathlib import Path
import json,sys
import unreal as ue

project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
art=project/'ArtSource/Characters/Master01'
sys.path.insert(0,str(art/'Source'))
from bind_slots import bind_slots
source=art/'SourceData'
exchange=art/'Exchange'
root='/Game/Characters/Master01'
lib=ue.EditorAssetLibrary
mel=ue.MaterialEditingLibrary
tools=ue.AssetToolsHelpers.get_asset_tools()
editor=ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
ue.SystemLibrary.execute_console_command(None,'Interchange.FeatureFlags.Import.FBX 0')
materials={}
# Optional pass for derivatives. Do not reimport the verified body, rig or textures.
crew_only=globals().get('crew_only',False)
sources={
    'Skin':source/'skins/middleage_caucasian_male/middleage_lightskinned_male_diffuse.png',
    'Melanin':source/'skins/middleage_african_male/middleage_darkskinned_male_diffuse.png',
    'Eyes':source/'brown_eye.png','Hair':source/'hair/short02/short02_diffuse.png',
    'Brows':source/'eyebrows/eyebrow003/eyebrow003.png','Lashes':source/'eyelashes/eyelashes02/eyelashes02.png',
    'Boots':source/'clothes/shoes04/shoes04_diffuse.png',
    'Weave':exchange/'Weave.png','Dermis':exchange/'Dermis.png'}
textures={}

def imported(path,directory,options=None):
    task=ue.AssetImportTask()
    task.automated=True
    task.save=False
    task.replace_existing=True
    task.replace_existing_settings=True
    task.destination_path=root+'/'+directory
    task.filename=str(path)
    if options:
        task.options=options
    tools.import_asset_tasks([task])
    return task.get_objects()

for key,path in sources.items():
    asset=root+'/Textures/'+path.stem
    if crew_only:
        textures[key]=ue.load_asset(asset)
        assert textures[key],asset
        continue
    tex=ue.load_asset(asset) if lib.does_asset_exist(asset) else imported(path,'Textures')[0]
    if key in ('Dermis','Weave'):
        tex.set_editor_property('srgb',False)
        tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property('max_texture_size',2048 if key in ('Skin','Melanin') else 1024 if key in ('Hair','Boots') else 512)
    lib.save_loaded_asset(tex,False)
    textures[key]=tex

def node(kind,x,y):
    return mel.create_material_expression(material,getattr(ue,'MaterialExpression'+kind),x,y)
def connect(a,out,b,slot):
    assert mel.connect_material_expressions(a,out,b,slot),(a,out,b,slot)
def output(a,out,slot):
    assert mel.connect_material_property(a,out,getattr(ue.MaterialProperty,'MP_'+slot)),slot
def sample(key,x,y):
    s=node('TextureSampleParameter2D' if key=='Hair' else 'TextureSample',x,y)
    if key=='Hair':s.set_editor_property('parameter_name','Cards')
    s.texture=textures[key]
    if key in ('Dermis','Weave'):
        s.sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_MASKS
    return s
def parameter(name,default,x,y):
    scalar=node('ScalarParameter',x,y)
    scalar.set_editor_property('parameter_name',name)
    scalar.set_editor_property('default_value',default)
    return scalar
def value(number,slot,y):
    c=node('Constant',-240,y)
    c.set_editor_property('r',number)
    output(c,'',slot)
def get_or_create(name,asset_type,factory):
    path=root+'/Materials/'+name
    return ue.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,root+'/Materials',asset_type,factory())

for label in ('Suit','Skin','Hair','Brows','Lashes','Boots','Eyes','Visor','Wetline','SkinLite','SuitLite'):
    if crew_only and label not in ('Skin','SkinLite','Hair'):
        materials[label]=ue.load_asset(root+'/Materials/MI_M01_'+label)
        continue
    kind=label.removesuffix('Lite')
    labelname='M_ODY_'+label
    material=get_or_create(labelname,ue.Material,ue.MaterialFactoryNew)
    mel.delete_all_material_expressions(material)
    material.set_editor_property('used_with_skeletal_mesh',True)
    if kind in ('Hair','Brows','Lashes','Visor','Wetline'):
        material.set_editor_property('two_sided',True)
    if kind in ('Visor','Wetline'):
        material.set_editor_property('blend_mode',ue.BlendMode.BLEND_TRANSLUCENT)
        value(.12 if kind=='Wetline' else .21,'OPACITY',410)
        color=node('Constant3Vector',-920,0)
        color.set_editor_property('constant',ue.LinearColor(.27,.44,.52,1))
        pin=''
    elif kind=='Suit':
        color=node('VertexColor',-890,0)
        output(color,'A','METALLIC')
        pin=''
    else:
        color=sample(kind,-1100,0)
        pin='RGB'
        if kind in ('Hair','Brows','Lashes'):
            material.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
            material.set_editor_property('opacity_mask_clip_value',.29)
            output(color,'A','OPACITY_MASK')
        if label=='Skin':
            # Control the amount of high-frequency skin detail independently from skin colour.
            mix=node('LinearInterpolate',-660,0)
            connect(parameter('Complexion',.57,-920,570),'',mix,'Alpha')
            connect(color,'RGB',mix,'A')
            connect(sample('Melanin',-1100,310),'RGB',mix,'B')
            color,pin=mix,''
            material.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_SUBSURFACE)
            output(color,'','SUBSURFACE_COLOR')
            value(.89,'OPACITY',490)
    if kind=='Skin':
        mask=node('Multiply',-480,170)
        connect(color,pin,mask,'A')
        connect(node('VertexColor',-680,220),'',mask,'B')
        color,pin=mask,''
    tint=node('VectorParameter',-590,-220)
    tint.set_editor_property('parameter_name','Tint')
    scale={'Brows':.29,'Lashes':.28,'Hair':.3,'Eyes':.81,'SkinLite':.73}.get(label,1.)
    tint.set_editor_property('default_value',ue.LinearColor(scale,scale,scale,1))
    dyed=node('Multiply',-260,0)
    connect(color,pin,dyed,'A')
    connect(tint,'',dyed,'B')
    output(dyed,'','BASE_COLOR')
    if label in ('Suit','Skin'):
        coord=node('TextureCoordinate',-1250,730)
        repeat=6 if kind=='Suit' else 16
        coord.set_editor_property('u_tiling',repeat)
        coord.set_editor_property('v_tiling',repeat)
        detail=sample('Weave' if kind=='Suit' else 'Dermis',-1000,740)
        if kind=='Skin':
            scaled=node('Multiply',-1100,780)
            connect(coord,'',scaled,'A')
            connect(parameter('PoreScale',1.,-1300,940),'',scaled,'B')
            coord=scaled
        connect(coord,'',detail,'UVs')
        unpack=node('Multiply',-650,740)
        unpack.set_editor_property('const_b',2.)
        connect(detail,'RGB',unpack,'A')
        remap=node('Subtract',-430,740)
        remap.set_editor_property('const_b',1.)
        connect(unpack,'',remap,'A')
        output(remap,'','NORMAL')
        if kind=='Skin':
            gloss=node('Multiply',-440,1040)
            connect(detail,'A',gloss,'A')
            connect(parameter('RoughnessScale',1.,-750,1100),'',gloss,'B')
            output(gloss,'','ROUGHNESS')
        else:
            output(detail,'A','ROUGHNESS')
    elif kind=='Hair':
        output(parameter('HairRoughness',.67,-260,260),'','ROUGHNESS')
    else:
        value({'Eyes':.16,'Wetline':.085,'Skin':.49,'Visor':.125}.get(kind,.67),'ROUGHNESS',250)
    mel.recompile_material(material)
    lib.save_loaded_asset(material,False)
    if crew_only:
        materials[label]=ue.load_asset(root+'/Materials/MI_M01_'+label)
        continue
    instance=get_or_create('MI_M01_'+label,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew)
    mel.set_material_instance_parent(instance,material)
    lib.save_loaded_asset(instance,False)
    materials[label]=instance
    ue.log('MASTER_MATERIAL '+label)

def import_module(name,skeleton,materials,exchange):
    options=ue.FbxImportUI()
    options.automated_import_should_detect_type=False
    options.mesh_type_to_import=ue.FBXImportType.FBXIT_SKELETAL_MESH
    options.import_as_skeletal=True
    options.import_mesh=True
    options.import_animations=False
    options.import_textures=False
    options.import_materials=False
    options.create_physics_asset=False
    if skeleton:
        options.skeleton=skeleton
    data=options.skeletal_mesh_import_data
    data.convert_scene=False
    data.convert_scene_unit=True
    data.set_editor_property('import_morph_targets',True)
    data.set_editor_property('vertex_color_import_option',ue.VertexColorImportOption.REPLACE)
    data.normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    imported_assets=imported(exchange/(name+'.fbx'),'Meshes',options)
    mesh=next(o for o in imported_assets if isinstance(o,ue.SkeletalMesh))
    if not skeleton:
        skeleton=mesh.get_editor_property('skeleton')
    assert skeleton==mesh.get_editor_property('skeleton')
    names=bind_slots(mesh,materials)
    ue.log('MASTER_IMPORTED '+name+' '+str(names))
    assert editor.regenerate_lod(mesh,4,False,False)
    count=editor.get_lod_count(mesh)
    assert count==4
    item={'path':mesh.get_path_name(),'skeleton':skeleton.get_path_name(),'slots':names,
                 'vertices':[editor.get_num_verts(mesh,i) for i in range(count)],
                 'sections':[editor.get_num_sections(mesh,i) for i in range(count)]}
    assert all(slot.material_interface for slot in mesh.get_editor_property('materials'))
    assert lib.save_loaded_asset(mesh,False)
    if not crew_only:lib.save_loaded_asset(skeleton,False)
    ue.log('MASTER_MESH '+str(item))
    return skeleton,item

if not crew_only:
    skeleton=None
    report={}
    for key in ('Flight','Head','Hair','Helmet','Visor','EVA','Field','Base'):
        skeleton,report[key]=import_module('SK_M01_'+key,skeleton,materials,exchange)
    (art/'Checks'/'UnrealImport.json').write_text(json.dumps(report,indent=2))
    ue.log('MASTER_IMPORT_OK')
