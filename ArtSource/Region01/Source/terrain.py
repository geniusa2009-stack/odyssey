"""Unreal 5.8 editor bake. Load only a new Region01 map or an interrupted bake of this map."""
import unreal as u, json, os, math
from pathlib import Path
root='/Game/Region01'
name=root+'/L_Horizon'
worlds=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
lib=u.EditorAssetLibrary
eds=u.get_editor_subsystem(u.UnrealEditorSubsystem)
if lib.does_asset_exist(name):assert worlds.load_level(name)
else:assert worlds.new_level(name,True)
w=eds.get_editor_world()
u.log('OD_MAP '+u.OdysseySurfaceOperations.configure_region(w))
u.log('OD_FUNC '+str([k for k in dir(u.GeometryScript_NewAssetUtils) if 'static_mesh' in k])+str([k for k in dir(u.GeometryScript_MeshEdits) if 'buffer' in k]))
u.log('OD_LAYER '+str(u.DataLayerCreationParameters())+' '+str([k for k in dir(u.DataLayerEditorSubsystem) if 'data_layer_instance' in k]))
lib.save_directory(root+'/Environment',only_if_is_dirty=True)
mat=lib.load_asset(root+'/Environment/M_R01_Regolith')
assert mat
worlds.save_current_level()
D=json.loads((Path(os.environ['REGION_WORK'])/'dem.json').read_bytes())
opt=u.GeometryScriptCreateNewStaticMeshAssetOptions()
opt.set_editor_property('enable_recompute_tangents',True)
opt.set_editor_property('collision_mode',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
def mesh(cx,cy,stride):
    size=64//stride
    v=[];norm=[];t=[];uv=[];color=[]
    for y in range(size+1):
        for x in range(size+1):
            X,Y=cx*64+x*stride,cy*64+y*stride
            h,nx,ny,b=D[Y][X]
            v.append(u.Vector((x*stride-32)*400.,(y*stride-32)*400.,h))
            L=math.sqrt(1+nx*nx+ny*ny)
            norm.append(u.Vector(nx/L,ny/L,1/L))
            uv.append(u.Vector2D(X*1.25,Y*1.25))
            color.append(u.LinearColor(b,b*.92,b*.84,1))
            if x<size and y<size:
                i=y*(size+1)+x
                t.append(u.IntVector(i,i+size+1,i+1))
                t.append(u.IntVector(i+size+1,i+size+2,i+1))
    buf=u.GeometryScriptSimpleMeshBuffers()
    for k,values in [('vertices',v),('normals',norm),('uv0',uv),('vertex_colors',color),('triangles',t)]:
        buf.set_editor_property(k,values)
    dm=u.DynamicMesh()
    u.GeometryScript_MeshEdits.append_buffers_to_mesh(dm,buf)
    return dm
existing={str(x.get_actor_label()):x for x in actors.get_all_level_actors()}
def spawn(label,sm,at):
    obj=existing.get(label)
    if not obj:
        obj=actors.spawn_actor_from_class(u.StaticMeshActor,at)
        obj.set_actor_label(label)
    c=obj.static_mesh_component
    c.set_static_mesh(sm)
    c.set_material(0,mat)
    c.set_collision_profile_name('BlockAll')
    return obj
for y in range(8):
    for x in range(8):
        tile='SM_R01_%d%d'%(x,y)
        path=root+'/Terrain/'+tile
        if lib.does_asset_exist(path):
            sm=lib.load_asset(path)
        else:
            make=getattr(u.GeometryScript_NewAssetUtils,next(k for k in dir(u.GeometryScript_NewAssetUtils) if k.startswith('create_new_static_mesh_asset_from_mesh_l')))
            obj=make([mesh(x,y,s) for s in [1,2,4]],path,opt)
            sm=obj[0] if isinstance(obj,tuple) else obj
            assert sm
            sm.set_material(0,mat)
            lib.save_loaded_asset(sm)
        if tile not in existing:spawn(tile,sm,u.Vector((x-3.5)*25600,(y-3.5)*25600,0))
    u.log('OD_ROW '+str(y))
if 'R01_Start' not in existing:
    start=actors.spawn_actor_from_class(u.PlayerStart,u.Vector(-218,-1370,120))
    start.set_actor_label('R01_Start')
    start.set_editor_property('is_spatially_loaded',False)
assert worlds.save_current_level()
u.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
u.log('OD_REGION_READY terrain 64')
