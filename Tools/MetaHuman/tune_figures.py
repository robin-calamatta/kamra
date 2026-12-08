"""KAMRA - tune the realistic figures after they are built (idempotent; safe to re-run).

* Fixes the figure offset: MetaHumans face +Y like the kit, so the offset carries no turn.
  (An earlier list-form rotation was read as roll -90 and laid every figure on its side.)
* Gives each figure its walk/run loops and its "wrong" traits (see FKamraFigureVisual).
* Tints each character's outfit to period hotel colours, worn and dirty.

Run headless with the editor closed:
  UnrealEditor-Cmd.exe "D:/Unreal Engine/Kamra/Kamra.uproject" -run=pythonscript
      -script="D:/Unreal Engine/Kamra/Tools/MetaHuman/tune_figures.py" -unattended -nopause -nullrhi -log
"""

import unreal

DA = "/Game/Kamra/Characters/DA_FigureVisuals"
BUILT = "/Game/Kamra/Characters/MetaHumans/Built"
LOCO = "/MetaHumanCharacter/Optional/Animation/UEFNAnimPreset/Locomotion"
WALK = f"{LOCO}/AS_MH_Neutral_Walk_Loop_F"
RUN = f"{LOCO}/AS_MH_Neutral_Run_Loop_F"

# mesh prefix -> traits. half = half-face chance, stutter, crawl, stare, freeze (while watched), idle rate, run loop.
STAFF = dict(half=0.35, stutter=0.5, crawl=0.0, stare=True, freeze=True, idle=0.55)
GUEST = dict(half=0.3, stutter=0.45, crawl=0.35, stare=True, freeze=True, idle=0.6, run=True)
TRAITS = {
    "SM_Attendant": dict(half=0.0, stutter=0.25, stare=True, idle=0.7),
    "SM_Bellman": STAFF,
    "SM_Waitress": STAFF,
    "SM_Choir": dict(STAFF, half=0.25),
    "SM_Groundskeeper": dict(STAFF, half=0.3),
    "SM_HollowGuest": GUEST,
    "SM_Charlotte": dict(half=0.0, stutter=0.35, crawl=0.25, stare=True, freeze=True, idle=0.5),
    "SM_BathGhost": dict(half=0.5, stutter=0.6, crawl=0.4, stare=True, freeze=True, idle=0.45),
    "SM_Res_": dict(half=0.0, stutter=0.3, stare=True, idle=0.7),
    "SM_Familiar": dict(stutter=0.2, idle=0.8),
    "SM_Stiltwalker_Placeholder": dict(half=1.0, stutter=0.7, crawl=0.3, run=True, scale_from_creature=True),
    "SM_Shear_Placeholder": dict(half=0.5, stutter=0.6, crawl=0.2, run=True, scale_from_creature=True),
    "SM_Drowned": dict(half=0.5, stutter=0.5, crawl=0.3, stare=True, freeze=True, idle=0.5),
    "SM_Crawler": dict(half=0.5, stutter=0.5, crawl=1.0, freeze=True, idle=0.5),
}

# character -> (shirt, shorts) linear colours: 1960s-80s hotel staff and guests, all dimmed and grimy.
OUTFITS = {
    "Attendant": ((0.05, 0.01, 0.012), (0.012, 0.012, 0.014)),      # burgundy tunic, black
    "Bellman": ((0.09, 0.008, 0.006), (0.01, 0.01, 0.012)),         # bellhop oxblood, black
    "Waitress": ((0.008, 0.008, 0.009), (0.008, 0.008, 0.009)),     # black service dress
    "HollowGuestA": ((0.11, 0.065, 0.02), (0.035, 0.022, 0.012)),   # mustard and brown, 1970s
    "HollowGuestB": ((0.025, 0.055, 0.05), (0.02, 0.025, 0.03)),    # faded teal, slate
    "Charlotte": ((0.3, 0.27, 0.21), (0.3, 0.27, 0.21)),            # stained off-white nightdress
    "BathGhost": ((0.26, 0.25, 0.22), (0.22, 0.21, 0.19)),          # sodden bath robe
    "Groundskeeper": ((0.035, 0.04, 0.02), (0.025, 0.022, 0.015)),  # olive work shirt, drab
    "Arthur": ((0.06, 0.045, 0.03), (0.03, 0.025, 0.02)),           # tweed brown
    "Evelyn": ((0.02, 0.022, 0.045), (0.015, 0.015, 0.025)),        # navy
    "Harrow": ((0.02, 0.02, 0.022), (0.015, 0.015, 0.016)),         # charcoal
    "Daniel": ((0.015, 0.018, 0.03), (0.012, 0.012, 0.016)),        # dark coat colours
    "Stiltwalker": ((0.006, 0.006, 0.006), (0.006, 0.006, 0.006)),  # black
    "Shear": ((0.03, 0.012, 0.01), (0.012, 0.01, 0.01)),            # dried-blood brown
    "Drowned": ((0.05, 0.06, 0.055), (0.035, 0.04, 0.04)),          # pond-grey
}
COLOUR_PARAMS = ("diffuse_color_1", "diffuse_color_2", "B_diffuse_color_1", "C_color")
WEAR = {"WearMaskStrength": 1.0, "B_WearMaskStrength": 1.0, "C_roughness value": 0.9}


def traits_for(mesh):
    best = None
    for prefix, t in TRAITS.items():
        if mesh.startswith(prefix) and (best is None or len(prefix) > len(best[0])):
            best = (prefix, t)
    return best[1] if best else {}


def tune_data():
    da = unreal.load_asset(DA)
    figs = da.get_editor_property("figures")
    walk, run = unreal.load_asset(WALK), unreal.load_asset(RUN)
    for key in list(figs.keys()):
        v = figs[key]
        mesh = str(key)
        t = traits_for(mesh)
        old = v.get_editor_property("offset")
        # No turn: both the kit and MetaHumans face +Y.
        v.set_editor_property("offset", unreal.Transform(old.translation, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), old.scale3d))
        if t.get("scale_from_creature"):
            v.set_editor_property("ignore_placeholder_scale", False)  # follow the creature's squash under ceilings
        v.set_editor_property("walk_pose", walk)
        v.set_editor_property("run_pose", run if t.get("run") else None)
        v.set_editor_property("half_face_chance", t.get("half", 0.0))
        v.set_editor_property("stutter_chance", t.get("stutter", 0.0))
        v.set_editor_property("crawl_chance", t.get("crawl", 0.0))
        v.set_editor_property("stare_when_unseen", t.get("stare", False))
        v.set_editor_property("freeze_when_watched", t.get("freeze", False))
        v.set_editor_property("idle_rate", t.get("idle", 1.0))
        # Prop turns were also written as lists (read as roll): rebuild them as (pitch, yaw, roll) = (0, 0|180, 0).
        atts = list(v.get_editor_property("attachments"))
        for a in atts:
            r = a.offset.rotation.rotator()
            yaw = 180.0 if abs(abs(r.pitch) - 180.0) < 1.0 or abs(abs(r.yaw) - 180.0) < 1.0 else 0.0
            a.offset = unreal.Transform(a.offset.translation, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), a.offset.scale3d)
        v.set_editor_property("attachments", atts)
        figs[key] = v
        unreal.log(f"KAMRA_TUNE: {mesh}: {t}")
    # The player's mirror head (old kit head) would sit on the realistic mirror body: map it to nothing = hidden.
    if "SM_Daniel_Head" not in [str(k) for k in figs.keys()]:
        figs[unreal.Name("SM_Daniel_Head")] = unreal.KamraFigureVisual()
    da.set_editor_property("figures", figs)
    da.set_editor_property("max_live_figures", 16)
    unreal.EditorAssetLibrary.save_loaded_asset(da, only_if_is_dirty=False)
    unreal.log(f"KAMRA_TUNE: data saved ({len(figs)} entries)")


def tune_outfits():
    mel = unreal.MaterialEditingLibrary
    for name, (shirt, shorts) in OUTFITS.items():
        folder = f"{BUILT}/MH_{name}/Clothing"
        if not unreal.EditorAssetLibrary.does_directory_exist(folder):
            unreal.log_warning(f"KAMRA_TUNE: {name}: no clothing folder")
            continue
        n = 0
        for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=False):
            mi = unreal.load_asset(path.split(".")[0])
            if not isinstance(mi, unreal.MaterialInstanceConstant):
                continue
            c = shirt if "Shirt" in mi.get_name() else shorts
            for p in COLOUR_PARAMS:
                mel.set_material_instance_vector_parameter_value(mi, p, unreal.LinearColor(c[0], c[1], c[2], 1.0))
            for p, val in WEAR.items():
                mel.set_material_instance_scalar_parameter_value(mi, p, val)
            mel.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
            n += 1
        unreal.log(f"KAMRA_TUNE: {name}: {n} outfit materials tinted")


tune_data()
tune_outfits()
unreal.log("KAMRA_TUNE: RESULT ok")
