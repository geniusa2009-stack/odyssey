"""Import the reviewed maps and loop once. Run with REGION_WORK pointing at the verified cache."""
import os,unreal as u
from pathlib import Path
a=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
e=u.MaterialEditingLibrary
base='/Game/Region01/Environment'
cache=Path(os.environ['REGION_WORK'])
def asset(name,file):
    path=base+'/'+name
    if not lib.does_asset_exist(path):
        task=u.AssetImportTask()
        for key,value in dict(filename=str(cache/file),destination_path=base,destination_name=name,automated=True,replace_existing=False,save=True).items():
            task.set_editor_property(key,value)
        a.import_asset_tasks([task])
        u.log('OD_IMPORT '+str(task.get_editor_property('imported_object_paths')))
        if not lib.does_asset_exist(path):
            assert lib.rename_asset(task.get_editor_property('imported_object_paths')[0],path)
    return lib.load_asset(path)

albedo=asset('T_R01_Fines_D','diff.jpg')
normal=asset('T_R01_Fines_N','nor_dx.jpg')
rough=asset('T_R01_Fines_R','rough.jpg')
wind=asset('SW_R01_Wind','Wind.wav')
for obj,fields in [(wind,{'looping':True}),(normal,dict(srgb=False,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP)),(rough,dict(srgb=False,compression_settings=u.TextureCompressionSettings.TC_MASKS)),(albedo,dict(srgb=True))]:
    for k,v in fields.items():obj.set_editor_property(k,v)
    lib.save_loaded_asset(obj)
mat='M_R01_Regolith'
m=lib.load_asset(base+'/'+mat) if lib.does_asset_exist(base+'/'+mat) else a.create_asset(mat,base,u.Material,u.MaterialFactoryNew())
e.delete_all_material_expressions(m)
def node(t,x,y,**props):
    n=e.create_material_expression(m,getattr(u,'MaterialExpression'+t),x,y)
    for k,v in props.items():n.set_editor_property(k,v)
    return n
def join(x,y,p,out=''):
    assert e.connect_material_expressions(x,out,y,p),(str(x),str(y),p)
def sample(texture,sampler,x,y):
    return node('TextureSample',x,y,texture=texture,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+sampler))
def setprop(x,p,out=''):
    assert e.connect_material_property(x,out,getattr(u.MaterialProperty,'MP_'+p))
uv=node('TextureCoordinate',-1320,-200,u_tiling=.0390625,v_tiling=.0390625)
macro=sample(albedo,'COLOR',-1070,-200)
join(uv,macro,'UVs')
fine=sample(albedo,'COLOR',-1070,-540)
tint=node('VertexColor',-750,-620)
scale=node('Multiply',-740,-220,const_b=3.6)
join(macro,scale,'A','RGB')
add=node('Add',-540,-230,const_b=.52)
join(scale,add,'A')
substrate=node('Multiply',-535,-495)
join(fine,substrate,'A','RGB')
join(tint,substrate,'B')
blend=node('Multiply',-285,-360)
join(substrate,blend,'A')
join(add,blend,'B')
setprop(blend,'BASE_COLOR')
setprop(sample(normal,'NORMAL',-720,145),'NORMAL','RGB')
setprop(sample(rough,'MASKS',-450,90),'ROUGHNESS','R')
e.recompile_material(m)
lib.save_loaded_asset(m)
u.log('OD_REGION_READY material')
