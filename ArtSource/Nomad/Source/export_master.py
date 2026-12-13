"""Open the signed master and export its actual meshes. Never rebuild or save the master."""
import bpy,json,hashlib
from pathlib import Path
from mathutils import Matrix
ROOT=Path(__file__).resolve().parents[1]
def export_mesh(obj,name,lod,exchange,prefix):
    axis=Matrix(((0,1,0,0),(-1,0,0,0),(0,0,1,0),(0,0,0,1)))
    mesh=obj.data.copy()
    mesh.transform(axis)
    mesh.update()
    tmp=bpy.data.objects.new(prefix+name,mesh)
    bpy.context.scene.collection.objects.link(tmp)
    bpy.ops.object.select_all(action='DESELECT')
    tmp.select_set(True)
    bpy.context.view_layer.objects.active=tmp
    path=exchange/('LOD%d'%lod)
    path.mkdir(exist_ok=True,parents=True)
    bpy.ops.export_scene.fbx(filepath=str(path/(tmp.name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Y',axis_up='Z',use_space_transform=False,bake_anim=False,mesh_smooth_type='FACE',
        use_mesh_modifiers=False,apply_scale_options='FBX_SCALE_UNITS',path_mode='STRIP')
    bpy.data.objects.remove(tmp,do_unlink=True)
    bpy.data.meshes.remove(mesh)
def verify(root,gen,prefix,write=True):
    path=root/f'ODYSSEY_Nomad_{gen}_Master.blend'
    src=json.loads((root/'Checks/Assembly.json').read_text())
    digest=hashlib.sha256(path.read_bytes()).hexdigest()
    if gen=='G1':
        assert digest==json.loads((root/'Checks/Validation.json').read_text())['blender_sha256']
    bpy.ops.wm.open_mainfile(filepath=str(path))
    missing=[i.name for i in bpy.data.images if i.source=='FILE' and not i.packed_file and not Path(bpy.path.abspath(i.filepath)).is_file()]
    assert not missing,missing
    for lod in range(4):
        seen=set()
        tri=0
        for key,asset,_,_,_ in src['instances']:
            ob=bpy.data.objects[key+('_LOD%d'%lod if lod else '')]
            ob.data.calc_loop_triangles()
            tri+=len(ob.data.loop_triangles)
            if asset in src['parts'] and asset not in seen:
                assert len(ob.data.loop_triangles)==src['parts'][asset][lod][0],key
                if write:export_mesh(ob,asset,lod,root/'Interchange',prefix)
                seen.add(asset)
        assert tri==src['triangles'][lod] and len(seen)==len(src['parts']),(lod,tri)
    assert hashlib.sha256(path.read_bytes()).hexdigest()==digest
    print('NOMAD_MASTER_OK',gen,digest,len(src['instances']),len(seen)*4,'missing',len(missing))
if __name__=='__main__':verify(ROOT,'G1','SM_NM_')
