"""KAMRA - import matisosanimation's Bat (CC-BY, Fab) as a skeletal mesh with its flapping loop, for the hallway bats."""
import unreal
SRC = unreal.Paths.project_dir() + "SourceAssets/Fab/Bat/source/bat_animflapping.fbx"
DEST = "/Game/Kamra/Meshes/Creatures4"
t = unreal.AssetImportTask()
t.filename = SRC
t.destination_path = DEST
t.destination_name = "SK_Bat"
t.automated = True
t.replace_existing = True
t.save = True
ui = unreal.FbxImportUI()
ui.import_mesh = True
ui.import_as_skeletal = True
ui.import_animations = True
ui.import_materials = True
ui.import_textures = True
ui.create_physics_asset = False
ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH
t.options = ui
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
for a in unreal.EditorAssetLibrary.list_assets(DEST, recursive=False):
    o = unreal.load_asset(a.split(".")[0])
    if isinstance(o, unreal.AnimSequence) and o.get_name() != "SK_Bat_Anim":
        unreal.EditorAssetLibrary.rename_asset(a.split(".")[0], f"{DEST}/SK_Bat_Anim")
    unreal.log(f"KAMRA_BAT: {a}")
m = unreal.load_asset(f"{DEST}/SK_Bat")
if m:
    b = m.get_bounds()
    unreal.log(f"KAMRA_BAT: extent {b.box_extent}")
unreal.EditorAssetLibrary.save_directory(DEST)
