"""Author the native graph subclass and a separate, editable Sequencer IK rig."""
import json
from pathlib import Path
import unreal as ue

lib=ue.EditorAssetLibrary
project=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
art=project/'ArtSource/Characters/Master01'
root='/Game/Characters/Master01'
mesh=ue.load_asset(root+'/Meshes/SK_M01_Flight')
skeleton=mesh.get_editor_property('skeleton')
abp_path=root+'/Animation/ABP_M01'
if not lib.does_asset_exist(abp_path):
    factory=ue.AnimBlueprintFactory()
    factory.set_editor_property('parent_class',ue.OdysseyCrewAnimInstance.static_class())
    factory.set_editor_property('target_skeleton',skeleton)
    factory.set_editor_property('preview_skeletal_mesh',mesh)
    abp=ue.AssetToolsHelpers.get_asset_tools().create_asset('ABP_M01',root+'/Animation',ue.AnimBlueprint,factory)
    ue.BlueprintEditorLibrary.compile_blueprint(abp)
    assert lib.save_loaded_asset(abp,False)
else:
    abp=ue.load_asset(abp_path)
assert abp.generated_class()
ue.log('MASTER_ANIM '+abp.generated_class().get_path_name())

# The authored controls live outside the always-cook root. The mobile graph solves the
# same chains natively and never needs the editor rig, an extra mesh or a second pose pass.
rig_path='/Game/Characters/Authoring/CR_M01'
reuse=lib.does_asset_exist(rig_path)
rig=ue.load_asset(rig_path) if reuse else ue.ControlRigBlueprintFactory.create_new_control_rig_asset(rig_path)
h=rig.hierarchy
edit=rig.get_hierarchy_controller()
vm=rig.get_controller()
def bone(name):
    return ue.RigElementKey(type=ue.RigElementType.BONE,name=name)
def initial(key):
    return h.get_global_transform(key,True)
def ctrl(name,offset,parent=None):
    opts=ue.RigControlSettings()
    opts.control_type=ue.RigControlType.EULER_TRANSFORM
    zero=h.make_control_value_from_euler_transform(ue.EulerTransform(scale=[1,1,1]))
    key=edit.add_control(name,parent or ue.RigElementKey(),opts,zero)
    assert str(key.name)==name,key
    h.set_control_offset_transform(key,offset,True)
    h.set_control_offset_transform(key,offset,False)
    return key
def unit(obj,x,y):
    node=vm.add_unit_node_with_defaults(obj.static_struct(),obj.export_text(),'Execute',ue.Vector2D(x,y))
    assert node
    return node
def wire(src,a,dst,b):
    assert vm.add_link(src.find_pin(a).get_pin_path(),dst.find_pin(b).get_pin_path()),(a,b)
def read(key,x):
    reader=ue.RigUnit_GetTransform()
    reader.item=key
    reader.space=ue.BoneGetterSetterMode.GLOBAL_SPACE
    reader.initial=False
    return unit(reader,x,380)
if not reuse:
    edit.import_bones(skeleton)
    rig.set_preview_mesh(mesh)
    assert len(h.get_bones())==55
    previous=next((node for node in vm.get_graph().get_nodes() if 'BeginExecution' in node.get_name()),None)
    if not previous:
        previous=unit(ue.RigUnit_BeginExecution(),-470,0)
    def chain(obj,x):
        global previous
        dst=unit(obj,x,0)
        wire(previous,'ExecuteContext',dst,'ExecuteContext')
        previous=dst
        return dst
    # Local offsets preserve the hierarchy of pelvis, chest, head and eye aim.
    parent=None
    for i,name in enumerate(('pelvis','spine_03','head','eye_l','eye_r')):
        key=bone(name)
        offset=initial(key)
        if parent:
            offset=offset.make_relative(initial(parent))
        control=ctrl('CTRL_'+name,offset,parent)
        op=ue.RigUnit_SetTransform()
        op.item=key
        op.space=ue.BoneGetterSetterMode.GLOBAL_SPACE
        op.value=initial(key)
        op.propagate_to_children=True
        dst=chain(op,i*510)
        wire(read(control,i*510-140),'Transform',dst,'Value')
        if i<3:
            parent=control
    for i,(first,middle,end) in enumerate((('upperarm_l','lowerarm_l','hand_l'),('upperarm_r','lowerarm_r','hand_r'),
                                           ('thigh_l','calf_l','foot_l'),('thigh_r','calf_r','foot_r'))):
        keys=[bone(n) for n in (first,middle,end)]
        a,b,c=map(initial,keys)
        eff=ctrl('CTRL_'+end,c)
        # Project the middle joint onto the hip-ankle / shoulder-wrist line to obtain a
        # pole that preserves the rest bend independently of the FBX import axes.
        axis=(c.translation-a.translation).normal()
        delta=b.translation-a.translation
        bend=delta-axis*delta.dot(axis)
        assert bend.length()>.001
        pole_pos=b.translation+bend.normal()*36
        pole=ctrl('POLE_'+middle,ue.Transform(location=pole_pos))
        op=ue.RigUnit_TwoBoneIKSimplePerItem()
        op.item_a,op.item_b,op.effector_item=keys
        op.effector=c
        op.primary_axis=b.make_relative(a).translation.normal()
        second=ue.Transform(location=pole_pos).make_relative(a).translation
        op.secondary_axis=(second-op.primary_axis*second.dot(op.primary_axis)).normal()
        op.item_a_length=(b.translation-a.translation).length()
        op.item_b_length=(c.translation-b.translation).length()
        op.pole_vector_kind=ue.ControlRigVectorKind.LOCATION
        op.pole_vector=ue.Vector(0,0,0)
        op.pole_vector_space=pole
        op.enable_stretch=False
        x=(5+i)*550
        dst=chain(op,x)
        wire(read(eff,x-140),'Transform',dst,'Effector')
    rig.recompile_vm()
    ue.BlueprintEditorLibrary.compile_blueprint(rig)
stats={'rig':rig.get_path_name(),'anim':abp.generated_class().get_path_name(),'joints':len(h.get_bones()),
       'controls':[str(k.name) for k in h.get_controls()],'nodes':[node.get_name() for node in vm.get_graph().get_nodes()],
       'links':len(vm.get_graph().get_links())}
assert len(stats['controls'])==13 and stats['links']==18 and stats['joints']==55,stats
assert lib.save_loaded_asset(rig,False)
(art/'Checks'/'Rig.json').write_text(json.dumps(stats,indent=2))
ue.log('MASTER_RIG_OK '+str(stats))
