"""Place runtime layer variants in the existing Horizon map."""
import unreal as u
tools=u.AssetToolsHelpers.get_asset_tools()
assets=u.EditorAssetLibrary
layers=u.get_editor_subsystem(u.DataLayerEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
worlds=u.get_editor_subsystem(u.LevelEditorSubsystem)
w=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert '/Game/Region01/L_Horizon' in w.get_path_name()
root='/Game/Region01/Layers'
def layer(tag):
    name='DL_'+tag
    path=root+'/'+name
    if assets.does_asset_exist(path):
        a=assets.load_asset(path)
    else:
        a=tools.create_asset(name,root,u.DataLayerAsset,u.DataLayerFactory())
    a.set_editor_property('data_layer_type',u.DataLayerType.RUNTIME)
    assets.save_loaded_asset(a)
    inst=next((o for o in layers.get_all_data_layers() if o.get_asset()==a),None) if hasattr(layers,'get_all_data_layers') else None
    if not inst:
        p=u.DataLayerCreationParameters()
        p.set_editor_property('data_layer_asset',a)
        inst=layers.create_data_layer_instance(p)
    inst.set_editor_property('initial_runtime_state',u.DataLayerRuntimeState.UNLOADED)
    return inst
objects={str(x.get_actor_label()):x for x in actors.get_all_level_actors()}
def place(tag,pos,mesh,variant,scale=1):
    if tag in objects:obj=objects[tag]
    else:
        obj=actors.spawn_actor_from_class(u.StaticMeshActor,u.Vector(*pos))
        obj.set_actor_label(tag)
    c=obj.static_mesh_component
    c.set_static_mesh(assets.load_asset('/Game/Vehicles/Mule/G1/Modules/SM_MU1_'+mesh))
    obj.set_actor_scale3d(u.Vector(scale,scale,scale))
    c.set_collision_profile_name('NoCollision')
    layers.add_actor_to_data_layer(obj,variant)
    u.log('OD_VARIANT '+tag)
forward=layer('Forward')
storm=layer('Storm')
science=layer('Research')
place('FOB supplementary stores',(38050,1070,0),'Store',forward)
place('FOB weather instrument',(38390,1060,0),'Console',forward,.82)
for i in range(5):
    place('Storm lane radio %d'%i,(9200+5600*i,-1360,0),'Relay',storm,.31)
place('Survey return module',(17620,3720,0),'Laboratory',science)
place('Survey return console',(17240,3720,0),'Console',science)
worlds.save_current_level()
u.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
u.log('OD_REGION_READY layers')
