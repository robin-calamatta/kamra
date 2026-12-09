"""KAMRA - bring the painted portraits (make_portraits.py) in as /Game/Kamra/Textures/Portraits/T_Portrait_<Name>, and
build M_PortraitCanvas (texture parameter "Painting", varnished: fairly rough, a hint of sheen; no glow - keep it dark).

  UnrealEditor-Cmd.exe "<project>" -run=pythonscript -script="<project>/Tools/Portraits/import_portraits.py" -unattended -nopause -nullrhi -log
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT, "SourceAssets", "Generated", "Portraits")
DEST = "/Game/Kamra/Textures/Portraits"
MAT = "/Game/Kamra/Materials/Surfaces/M_PortraitCanvas"


def log(msg):
    unreal.log_warning(f"KAMRA_PORTRAITS: {msg}")


def import_textures():
    tasks = []
    for f in sorted(os.listdir(SRC)):
        if not (f.startswith("T_Portrait_") and f.endswith(".png")):
            continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(SRC, f)
        t.destination_path = DEST
        t.destination_name = f[:-4]
        t.replace_existing = True
        t.automated = True
        t.save = True
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    names = []
    for t in tasks:
        path = f"{DEST}/{t.destination_name}"
        tex = unreal.load_asset(path)
        if tex:
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
            tex.set_editor_property("max_texture_size", 1024)
            EAL.save_loaded_asset(tex, only_if_is_dirty=False)
            names.append(t.destination_name)
    log(f"imported {len(names)}: {', '.join(names)}")
    return names


def build_material(first):
    if EAL.does_asset_exist(MAT):
        EAL.delete_asset(MAT)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_PortraitCanvas", "/Game/Kamra/Materials/Surfaces", unreal.Material, unreal.MaterialFactoryNew())
    # UVs from the mesh's own position (the engine cube, -50..50): the painting reads upright and the right way round
    # from in front (+X), whatever the cube's face UVs are. u = 0.5 - y/100, v = 0.5 - z/100.
    try:
        lp = MEL.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -1300, 0)
    except Exception:
        wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1500, 0)
        lp = MEL.create_material_expression(mat, unreal.MaterialExpressionTransformPosition, -1300, 0)
        lp.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
        lp.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
        MEL.connect_material_expressions(wp, "", lp, "")
    yz = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1100, 0)
    yz.set_editor_property("r", False); yz.set_editor_property("g", True); yz.set_editor_property("b", True); yz.set_editor_property("a", False)
    MEL.connect_material_expressions(lp, "", yz, "")
    scale = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -900, 0)
    k = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -1100, 120)
    k.set_editor_property("r", -0.01)
    MEL.connect_material_expressions(yz, "", scale, "A")
    MEL.connect_material_expressions(k, "", scale, "B")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -700, 0)
    half = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 120)
    half.set_editor_property("r", 0.5)
    MEL.connect_material_expressions(scale, "", uv, "A")
    MEL.connect_material_expressions(half, "", uv, "B")
    tex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
    tex.set_editor_property("parameter_name", "Painting")
    MEL.connect_material_expressions(uv, "", tex, "UVs")
    if first:
        tex.set_editor_property("texture", unreal.load_asset(f"{DEST}/{first}"))
    MEL.connect_material_property(tex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 200)
    rough.set_editor_property("r", 0.42)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 280)
    spec.set_editor_property("r", 0.35)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat, only_if_is_dirty=False)
    log("built M_PortraitCanvas")


names = import_textures()
build_material(names[0] if names else None)
