"""KAMRA - M_BloodDecal: wet blood projected onto walls and floors (spatter round a wound, the pool under a bleeding
wall). Uses the T_BloodSplat_01..06 textures (RGBA splatters, made by make_loading_noir.py).

Parameters: Splat (texture), Darken (0..1, how old/dark the blood is), Opacity, Wet (0 = dried and matt, 1 = glossy).
Run headless:
  UnrealEditor-Cmd.exe "<project>" -run=pythonscript -script="<project>/Tools/Textures/make_blood_decal.py" -unattended -nopause -nullrhi -log
Re-running rebuilds it.
"""
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
PATH = "/Game/Kamra/Materials/Surfaces"
NAME = "M_BloodDecal"
SPLAT = "/Game/Kamra/Textures/T_BloodSplat_01"


def log(msg):
    unreal.log_warning(f"KAMRA_BLOODDECAL: {msg}")


def main():
    full = f"{PATH}/{NAME}"
    if EAL.does_asset_exist(full):
        EAL.delete_asset(full)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    tex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    tex.set_editor_property("parameter_name", "Splat")
    tex.set_editor_property("texture", unreal.load_asset(SPLAT))

    darken = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 260)
    darken.set_editor_property("parameter_name", "Darken")
    darken.set_editor_property("default_value", 0.45)
    # colour: the splat's red, darkened towards old blood
    one_minus = MEL.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -500, 260)
    MEL.connect_material_expressions(darken, "", one_minus, "")
    colour = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 0)
    MEL.connect_material_expressions(tex, "RGB", colour, "A")
    MEL.connect_material_expressions(one_minus, "", colour, "B")
    MEL.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)

    opacity = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 380)
    opacity.set_editor_property("parameter_name", "Opacity")
    opacity.set_editor_property("default_value", 1.0)
    alpha = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 380)
    MEL.connect_material_expressions(tex, "A", alpha, "A")
    MEL.connect_material_expressions(opacity, "", alpha, "B")
    MEL.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)

    # wet: low roughness where it is thick (strong alpha), a little rougher at the thin edges
    wet = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 520)
    wet.set_editor_property("parameter_name", "Wet")
    wet.set_editor_property("default_value", 1.0)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -300, 520)
    hi = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 600)
    hi.set_editor_property("r", 0.7)
    lo = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 660)
    lo.set_editor_property("r", 0.08)
    MEL.connect_material_expressions(hi, "", rough, "A")
    MEL.connect_material_expressions(lo, "", rough, "B")
    MEL.connect_material_expressions(wet, "", rough, "Alpha")
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    spec = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 700)
    spec.set_editor_property("r", 0.6)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat, only_if_is_dirty=False)
    log(f"saved {full}")


main()
