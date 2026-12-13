"""Unreal Python. Use the portable Nomad importer, then instance four G2 finishes on new meshes only."""
import os,runpy
from pathlib import Path
import unreal as ue
os.environ['NOMAD_GENERATION']='G2'
base=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))/'ArtSource/Nomad/Source'
shared=runpy.run_path(str(base/'import_nomad.py'))
lib=shared['lib']
tools=shared['tools']
art=shared['art']
spec=shared['spec']
report=shared['report']
loaded=shared['loaded']
mel=ue.MaterialEditingLibrary
folder=shared['root']+'/Finishes'
coatings={}
for key,(rgb,rough,metal) in spec['finishes'].items():
    path=folder+'/MI_NM2_'+key
    if lib.does_asset_exist(path):
        m=ue.load_asset(path)
    else:
        m=lib.duplicate_asset(shared['ex']+'/Finishes/MI_EX_'+key,path)
        assert m,key
    mel.set_material_instance_vector_parameter_value(m,'BaseColor',ue.LinearColor(*rgb,1))
    mel.set_material_instance_scalar_parameter_value(m,'Roughness',float(rough))
    mel.set_material_instance_scalar_parameter_value(m,'Metallic',float(metal))
    mel.update_material_instance(m)
    assert lib.save_loaded_asset(m,False)
    coatings[key]=m
for key in spec['parts']:
    mesh=loaded[key]
    changed=False
    for i,slot in enumerate(mesh.static_materials):
        label=str(slot.material_slot_name)
        if label in coatings and slot.material_interface!=coatings[label]:
            mesh.set_material(i,coatings[label])
            changed=True
    if changed:assert lib.save_loaded_asset(mesh,False)
report['materials']=sorted({s.material_interface.get_name() for mesh in loaded.values() for s in mesh.static_materials})
assert set(m.get_name() for m in coatings.values())<=set(report['materials'])
(art/'Checks/Unreal.json').write_text(shared['json'].dumps(report,indent=1)+'\n')
ue.log('NOMAD_FINISHES_OK '+str(len(report['materials'])))
