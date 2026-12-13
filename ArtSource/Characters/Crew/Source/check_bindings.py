"""Validate the shared palette and crew variants on disk. No mesh import or LOD rebuild."""
from pathlib import Path
import sys
import unreal as ue

base=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()/'ArtSource/Characters'
sys.path[:0]=[str(base/'Master01/Source'),str(base/'Crew/Source')]
from bind_slots import bind_slots
from profiles import crew
lib=ue.EditorAssetLibrary
original='/Game/Characters/Master01/'
new='/Game/Characters/Crew/'

def audit(repair=False):
    names=('Head','Hair','Flight','EVA','Field','Base','Helmet','Visor')
    todo={original+'Meshes/SK_M01_'+n:1 for n in names}
    for i,p in crew.items():
        todo[new+'Meshes/SK_C%02d_Head'%i]=i
        todo.setdefault(new+'Meshes/SK_Hair_'+p['hair'],i)
    skeleton=ue.load_asset(original+'Meshes/SK_M01_Flight_Skeleton')
    checked=0
    for path,i in todo.items():
        mesh=ue.load_asset(path)
        assert mesh and mesh.get_editor_property('skeleton')==skeleton,path
        required={}
        missing=False
        for slot in mesh.get_editor_property('materials'):
            label=str(slot.material_slot_name)
            unique=i>1 and label in ('Skin','Hair','Eyes')
            folder=(new+'Materials/MI_C%02d_'%i) if unique else original+'Materials/MI_M01_'
            required[label]=ue.load_asset(folder+label)
            assert required[label],(mesh.get_name(),label)
            if slot.material_interface!=required[label]:
                assert repair and slot.material_interface is None,(mesh.get_name(),label)
                missing=True
            checked+=1
        if missing:
            bind_slots(mesh,required)
            assert lib.save_loaded_asset(mesh,False)
        ue.log('CREW_SLOTS '+mesh.get_name()+' '+str(len(required)))
    for i,p in crew.items():
        for label in ('Skin','Hair','SkinLite','Eyes'):
            mi=ue.load_asset(new+'Materials/MI_C%02d_'%i+label)
            assert mi and mi.get_editor_property('parent').get_name()=='M_ODY_'+label
            if label=='Hair':
                cards=ue.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mi,'Cards')
                assert cards and cards.get_name()==p['hair']
            if label=='Skin':
                assert abs(ue.MaterialEditingLibrary.get_material_instance_scalar_parameter_value(mi,'Complexion')-p['blend'])<.0001
    ue.log('CREW_SLOTS_OK %d meshes %d slots'%(len(todo),checked))

if __name__=='__main__':audit()
