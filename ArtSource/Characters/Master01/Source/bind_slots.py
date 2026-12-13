"""Persist SkeletalMaterial edits, including the imported slot names and UV data."""
def bind_slots(mesh,materials):
    # The Unreal array iterator returns copies. Keep those structs in a Python list
    # and assign the whole list after editing, rather than mutating temporary items.
    slots=list(mesh.get_editor_property('materials'))
    names=[str(s.get_editor_property('material_slot_name')) for s in slots]
    for label,slot in zip(names,slots):
        assert materials[label],label
        slot.set_editor_property('material_interface',materials[label])
    mesh.set_editor_property('materials',slots)
    for key,slot in zip(names,mesh.get_editor_property('materials')):
        assert slot.get_editor_property('material_interface')==materials[key],(mesh.get_name(),key)
    return names
