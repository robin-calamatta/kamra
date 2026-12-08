"""KAMRA - import the Fab dresses as plain static meshes (geometry only; Room 322 colours them itself)."""
import unreal

DEST = "/Game/Kamra/Meshes/Props4"
PROJ = unreal.Paths.project_dir()


def import_static(src, name, scale=1.0):
    t = unreal.AssetImportTask()
    t.filename = PROJ + src
    t.destination_path = DEST
    t.destination_name = name
    t.automated = True
    t.replace_existing = True
    t.save = True
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = False
    ui.import_animations = False
    ui.import_materials = False
    ui.import_textures = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    ui.static_mesh_import_data.combine_meshes = True
    ui.static_mesh_import_data.import_uniform_scale = scale
    t.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    m = unreal.load_asset(f"{DEST}/{name}")
    b = m.get_bounds()
    return m, b.box_extent.z * 2.0


import_static("SourceAssets/Generated/Models/Props4/SM_Dress_Rose.fbx", "SM_Dress_Rose")
m, h = import_static("SourceAssets/Fab/FormalDress/Formal_Dress.fbx", "SM_Dress_Formal")
if h > 0 and abs(h - 150.0) > 10.0:
    m, h = import_static("SourceAssets/Fab/FormalDress/Formal_Dress.fbx", "SM_Dress_Formal", 150.0 / h)
for n in ("SM_Dress_Rose", "SM_Dress_Formal"):
    b = unreal.load_asset(f"{DEST}/{n}").get_bounds()
    unreal.log(f"KAMRA_PROPS4: {n} origin {b.origin} extent {b.box_extent}")
