"""Enable shader permutations used by the existing Explorer and animated crew in the region."""
import unreal as u

library = u.EditorAssetLibrary
pairs = {
    'used_with_morph_targets': (
        '/Game/Characters/Master01/Materials/M_ODY_Skin',
        '/Game/Characters/Master01/Materials/M_ODY_Lashes',
    ),
    'used_with_instanced_static_meshes': (
        '/Game/Vehicles/Explorer/Finishes/M_EX_Mobile',
        '/Game/Earth/EarthCommand/Materials/M_ODY_HardSurface',
    ),
}
pending = []
for field, packages in pairs.items():
    for package in packages:
        mat = library.load_asset(package)
        assert isinstance(mat, u.Material) and mat.get_path_name().split('.')[0] == package
        if not mat.get_editor_property(field):
            pending.append((mat, field))

for mat, field in pending:
    mat.set_editor_property(field, True)
    u.MaterialEditingLibrary.recompile_material(mat)
    assert mat.get_editor_property(field)
    assert library.save_loaded_asset(mat, only_if_is_dirty=False)
    u.log('OD_REGION_SHADER ' + mat.get_name() + ' ' + field)
u.log('OD_REGION_READY shaders')
