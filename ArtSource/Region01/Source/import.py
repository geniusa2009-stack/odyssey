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
# Project bedrock in world space to keep scales consistent across tiled meshes and the tube.
# Use oblique axes so that the floor and both sides of the tube carry surface detail.
cliff=asset('T_R01_Face_D','cliff_diff.jpg')
ridge=asset('T_R01_Face_N','cliff_nor_dx.jpg')
ridge.set_editor_property('srgb',False)
ridge.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
lib.save_loaded_asset(ridge)
m.set_editor_property('used_with_instanced_static_meshes',True)
def pair(t,x,y,left,right):
    item=node(t,x,y)
    join(left,item,'A')
    join(right,item,'B')
    return item
def vec(x,y,r,g,b):
    return node('Constant3Vector',x,y,constant=u.LinearColor(r,g,b,1))
def mix(x,y,left,right,mask):
    item=pair('LinearInterpolate',x,y,left,right)
    join(mask,item,'Alpha')
    return item
def scalar(x,y,name,value):
    return node('ScalarParameter',x,y,parameter_name=name,default_value=value)
def gain(x,y,source,value):
    item=node('Multiply',x,y,const_b=value)
    join(source,item,'A')
    return item
pos=node('WorldPosition',-3050,900)
axis_u=pair('DotProduct',-2610,855,pos,vec(-2850,675,.91,.414,.54))
axis_v=pair('DotProduct',-2610,1040,pos,vec(-2850,1130,-.414,.91,-.84))
plane=pair('AppendVector',-2360,910,axis_u,axis_v)
coords=pair('Multiply',-2050,876,plane,scalar(-2350,1170,'RockFrequency',.00036))
rock=sample(cliff,'COLOR',-1700,676)
rock_normal=sample(ridge,'NORMAL',-1700,1030)
join(coords,rock,'UVs')
join(coords,rock_normal,'UVs')
# Suppress the red iron cast. Recover subdued variation at a second scale.
variation=sample(cliff,'COLOR',-1420,340)
join(gain(-1650,400,coords,.328),variation,'UVs')
luminance=vec(-1440,956,.23,.65,.12)
luma=pair('DotProduct',-1120,653,rock,luminance)
broad=pair('DotProduct',-1110,364,variation,luminance)
stain=node('Add',-599,370,const_b=.56)
join(gain(-842,370,broad,2.5),stain,'A')
tone=pair('Multiply',-410,658,pair('Multiply',-720,672,luma,stain),vec(-654,882,.76,.771,.83))
tilt=pair('DotProduct',-1685,-864,node('VertexNormalWS',-1930,-976),vec(-1920,-793,0,0,1))
grade=node('OneMinus',-1430,-881)
join(tilt,grade,'')
slope=pair('Add',-822,-913,gain(-1170,-901,grade,6.5),scalar(-1155,-710,'Exposed',0.))
mask=node('Saturate',-535,-890)
join(slope,mask,'')
setprop(mix(100,-355,blend,tone,mask),'BASE_COLOR')
setprop(mix(80,226,sample(normal,'NORMAL',-330,88),rock_normal,mask),'NORMAL')
setprop(sample(rough,'MASKS',-450,90),'ROUGHNESS','R')
e.recompile_material(m)
lib.save_loaded_asset(m)
for label,frequency in [('Flow',.0037),('Ridge',.00072)]:
    name='MI_R01_'+label
    path=base+'/'+name
    child=lib.load_asset(path) if lib.does_asset_exist(path) else a.create_asset(name,base,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    e.set_material_instance_parent(child,m)
    e.set_material_instance_scalar_parameter_value(child,'RockFrequency',frequency)
    e.set_material_instance_scalar_parameter_value(child,'Exposed',1.)
    e.update_material_instance(child)
    assert lib.save_loaded_asset(child,False)
u.log('OD_REGION_READY material')
