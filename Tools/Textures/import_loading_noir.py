"""KAMRA - import the noir loading plates and blood splatters as UI textures (run after make_loading_noir.py).

  UnrealEditor-Cmd.exe "D:/Unreal Engine/Kamra/Kamra.uproject" -run=pythonscript
      -script="D:/Unreal Engine/Kamra/Tools/Textures/import_loading_noir.py" -unattended -nopause -nullrhi
"""
import os
import unreal

SRC = os.path.join(unreal.Paths.project_dir(), "SourceAssets", "Generated", "Textures")
names = [f"T_Loading_{i:02d}" for i in range(1, 13)] + [f"T_BloodSplat_{i:02d}" for i in range(1, 7)]
tasks = []
for n in names:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, n + ".png")
    t.destination_path = "/Game/Kamra/Textures"
    t.destination_name = n
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in names:
    tex = unreal.load_asset(f"/Game/Kamra/Textures/{n}")
    if not tex:
        unreal.log_warning(f"KAMRA_LOADING: {n} missing")
        continue
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
    unreal.log(f"KAMRA_LOADING: {n} ok")
