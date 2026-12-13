"""Unreal Python. Update only identity parameters, four card atlases and nine skeletal modules."""
from pathlib import Path
import sys
import unreal as ue

project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
base=project/'ArtSource/Characters'
art=base/'Crew'
sys.path.insert(0,str(art/'Source'))
from profiles import crew

master='/Game/Characters/Master01'
root='/Game/Characters/Crew'
# Reuse the canonical importer and shaders. All parameters default to M01.
entry=base/'Master01/Source/master_import.py'
shared={'__file__':str(entry),'crew_only':True}
exec(compile(entry.read_text(),str(entry),'exec'),shared)
shared['root']=root
lib=ue.EditorAssetLibrary
mel=ue.MaterialEditingLibrary
skeleton=ue.load_asset(master+'/Meshes/SK_M01_Flight_Skeleton')
assert skeleton
atlases={}
def instance(i,label,tint,params=None,cards=None):
    name='MI_C%02d_'%i+label
    mat=shared['get_or_create'](name,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew)
    parent=ue.load_asset(master+'/Materials/M_ODY_'+label)
    assert parent
    mel.set_material_instance_parent(mat,parent)
    # The editor's setter returns false unconditionally in this build. Verify the stored values.
    mel.set_material_instance_vector_parameter_value(mat,'Tint',ue.LinearColor(*tint,1))
    actual=mel.get_material_instance_vector_parameter_value(mat,'Tint')
    assert max(abs(a-b) for a,b in zip((actual.r,actual.g,actual.b),tint))<.0001,name
    for param,value in (params or {}).items():
        mel.set_material_instance_scalar_parameter_value(mat,param,float(value))
        assert abs(mel.get_material_instance_scalar_parameter_value(mat,param)-value)<.0001,param
    if cards:
        mel.set_material_instance_texture_parameter_value(mat,'Cards',cards)
        assert mel.get_material_instance_texture_parameter_value(mat,'Cards')==cards
    mel.update_material_instance(mat)
    assert lib.save_loaded_asset(mat,False)
    return mat

def module(name,slots):
    _,record=shared['import_module'](name,skeleton,slots,art/'Exchange')
    assert len(record['vertices'])==4 and min(record['vertices'])>0
    assert record['vertices'][0]>record['vertices'][2]>record['vertices'][3]

for i,p in crew.items():
    h=p['hair']
    fresh=h not in atlases
    if fresh:
        path=root+'/Textures/'+h
        tex=ue.load_asset(path) if lib.does_asset_exist(path) else shared['imported'](art/'SourceData/hair'/h/(h+'.png'),'Textures')[0]
        tex.set_editor_property('max_texture_size',1024)
        assert lib.save_loaded_asset(tex,False)
        atlases[h]=tex
    instances=shared['materials'].copy()
    instances['Hair']=instance(i,'Hair',p['strands'],{'HairRoughness':.81 if h=='afro01' else .67},atlases[h])
    instances['Eyes']=instance(i,'Eyes',p['iris'])
    instances['Skin']=instance(i,'Skin',p['tint'],{'Complexion':p['blend'],'RoughnessScale':p['rough'],'PoreScale':p['pores']})
    # Single-sample mobile shader. Match the pigment blend without sampling a second atlas.
    instance(i,'SkinLite',[v*(1.-p['blend']*factor) for v,factor in zip(p['tint'],(.59,.69,.71))])
    module('SK_C%02d_Head'%i,instances)
    if fresh:module('SK_Hair_'+h,instances)
    ue.log('CREW_IMPORT %02d shared skeleton + four LODs'%i)

rig=ue.load_asset('/Game/Characters/Authoring/CR_M01')
assert len(rig.hierarchy.get_controls())==13 and len(rig.hierarchy.get_bones())==55
assert len(rig.get_controller().get_graph().get_links())==18
assert ue.load_asset(master+'/Animation/ABP_M01').generated_class().get_name()=='ABP_M01_C'
from check_bindings import audit
audit(repair=True)
ue.log('CREW_IMPORT_OK')
