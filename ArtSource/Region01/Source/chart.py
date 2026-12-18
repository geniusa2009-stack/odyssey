"""Import the terrain-derived chart for the existing Slate command panel."""
import os
from pathlib import Path
import unreal as u

base = '/Game/Region01/Environment'
name = 'T_R01_Survey'
lib = u.EditorAssetLibrary
path = base + '/' + name
if not lib.does_asset_exist(path):
    task = u.AssetImportTask()
    for k, v in dict(filename=str(Path(os.environ['REGION_WORK']) / 'Survey.png'), destination_path=base,
                     destination_name=name, automated=True, replace_existing=False, save=True).items():
        task.set_editor_property(k, v)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not lib.does_asset_exist(path):
        assert lib.rename_asset(task.get_editor_property('imported_object_paths')[0],path)
tex = lib.load_asset(path)
assert isinstance(tex, u.Texture2D)
tex.set_editor_property('srgb', True)
# Slate samples an atlas through subrectangles that are invisible to the mesh texture streamer.
tex.set_editor_property('never_stream', True)
tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_DEFAULT)
tex.set_editor_property('address_x', u.TextureAddress.TA_CLAMP)
tex.set_editor_property('address_y', u.TextureAddress.TA_CLAMP)
assert lib.save_loaded_asset(tex, only_if_is_dirty=False)
u.log('OD_REGION_READY chart')
