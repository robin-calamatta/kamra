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
STAFF = dict(half=0.35, stutter=0.5, crawl=0.0, stare=True, freeze=True, idle=0.55, walk="am_InjuredBelly_Loco_Walk_Fwd_NoRM")
GUEST = dict(half=0.3, stutter=0.45, crawl=0.35, stare=True, freeze=True, idle=0.6, run=True, walk="anim_Walk_A",
             run_anim="anim_Run_A", idle_anim="anim_Idle_A", crawl_anim="anim_Belly_Crawling_A")
TRAITS = {
    "SM_Attendant": dict(half=0.0, stutter=0.25, stare=True, idle=0.7),
    "SM_Bellman": STAFF,
    "SM_Waitress": STAFF,
    "SM_Choir": dict(STAFF, half=0.25),
    "SM_Groundskeeper": dict(STAFF, half=0.3),
    "SM_HollowGuest": GUEST,
    "SM_Charlotte": dict(half=0.0, stutter=0.35, crawl=0.25, stare=True, freeze=True, idle=0.5),
    "SM_BathGhost": dict(half=0.5, stutter=0.6, crawl=0.4, stare=True, freeze=True, idle=0.45, walk="anim_Walk_C",
                         crawl_anim="anim_Belly_Crawling_B"),
    "SM_Res_": dict(half=0.0, stutter=0.3, stare=True, idle=0.7),
    "SM_Stiltwalker_Placeholder": dict(half=1.0, stutter=0.7, crawl=0.3, run=True, scale_from_creature=True),
    "SM_Shear_Placeholder": dict(half=0.5, stutter=0.6, crawl=0.2, run=True, scale_from_creature=True),
    "SM_Drowned": dict(half=0.5, stutter=0.5, crawl=0.3, stare=True, freeze=True, idle=0.5, walk="anim_Walk_B",
                       crawl_anim="anim_Belly_Crawling_A"),
    "SM_Crawler": dict(half=0.5, stutter=0.5, crawl=1.0, freeze=True, idle=0.5, walk="anim_Walk_B",
                       crawl_anim="anim_Belly_Crawling_B", idle_anim="anim_Laying_Idle_A"),
    "SM_Familiar": dict(stutter=0.2, idle=0.8, walk="am_Drunk_Loco_Walk_01_NoRM"),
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
    anims = "/Game/Kamra/Characters/Anims"

    def anim(name):
        path = f"{anims}/{name}_MH"
        return unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None

    for key in list(figs.keys()):
        v = figs[key]
        mesh = str(key)
        if v.get_editor_property("skeletal_mesh"):
            continue  # a creature with its own skeleton and animations (setup_creatures.py)
        t = traits_for(mesh)
        old = v.get_editor_property("offset")
        # No turn: both the kit and MetaHumans face +Y.
        v.set_editor_property("offset", unreal.Transform(old.translation, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), old.scale3d))
        if t.get("scale_from_creature"):
            v.set_editor_property("ignore_placeholder_scale", False)  # follow the creature's squash under ceilings
        # Real gaits from the free animation packs (retarget_anims.py), where a character has one.
        walk_anim = anim(t["walk"]) if t.get("walk") else None
        v.set_editor_property("walk_pose", walk_anim or walk)
        v.set_editor_property("run_pose", (anim(t["run_anim"]) if t.get("run_anim") else None) or (run if t.get("run") else None))
        if t.get("idle_anim") and anim(t["idle_anim"]):
            v.set_editor_property("pose", anim(t["idle_anim"]))
        v.set_editor_property("crawl_pose", None)
        if t.get("crawl_anim"):
            v.set_editor_property("crawl_pose", anim(t["crawl_anim"]))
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
    da.set_editor_property("max_live_figures", 8)
    unreal.EditorAssetLibrary.save_loaded_asset(da, only_if_is_dirty=False)
    unreal.log(f"KAMRA_TUNE: data saved ({len(figs)} entries)")


TIE = {"Bellman": (0.006, 0.006, 0.007), "Attendant": (0.06, 0.006, 0.01), "Harrow": (0.012, 0.016, 0.03), "HollowGuestA": (0.03, 0.02, 0.012)}
SHIRT_WHITE = {"Attendant": (0.55, 0.53, 0.48), "Harrow": (0.5, 0.48, 0.42), "HollowGuestA": (0.42, 0.38, 0.3)}


def piece_of(name):
    n = name.lower()
    if "tie" in n:
        return "tie"
    if any(k in n for k in ("jean", "pant", "trouser", "short")):
        return "bottom"
    if any(k in n for k in ("oxford", "loafer", "chelsea", "flat", "boot", "shoe")):
        return "shoes"
    return "top"   # shirts, turtleneck, crewneck, jumpsuit, dress


def tune_outfits():
    mel = unreal.MaterialEditingLibrary
    for name, (shirt, shorts) in OUTFITS.items():
        folder = f"{BUILT}/MH_{name}/Clothing"
        if not unreal.EditorAssetLibrary.does_directory_exist(folder):
            continue
        n = 0
        for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=True):
            mi = unreal.load_asset(path.split(".")[0])
            if not isinstance(mi, unreal.MaterialInstanceConstant):
                continue
            vec = [str(p) for p in mel.get_vector_parameter_names(mi)]
            if "diffuse_color_1" in vec:
                # MetaHuman's default garment
                c = shirt if "Shirt" in mi.get_name() else shorts
                targets = [p for p in COLOUR_PARAMS if p in vec]
            else:
                # the free Fab clothes: colour every colour parameter by what the piece is
                piece = piece_of(mi.get_name() + " " + path)
                c = {"top": SHIRT_WHITE.get(name, shirt), "bottom": shorts, "tie": TIE.get(name, (0.02, 0.008, 0.01)),
                     "shoes": (0.012, 0.01, 0.009)}[piece]
                targets = [p for p in vec if any(k in p.lower() for k in ("color", "colour", "tint", "albedo"))]
            for p in targets:
                mel.set_material_instance_vector_parameter_value(mi, p, unreal.LinearColor(c[0], c[1], c[2], 1.0))
            for p, val in WEAR.items():
                if p in [str(x) for x in mel.get_scalar_parameter_names(mi)]:
                    mel.set_material_instance_scalar_parameter_value(mi, p, val)
            mel.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
            n += 1
        unreal.log(f"KAMRA_TUNE: {name}: {n} outfit materials tinted")


# ---------------------------------------------------------------- condition: who is clean, who is dead
# Clothes get blood (fresh, old), grime and tears through the garment's print slots (masks from
# Tools/Textures/make_cloth_stains.py: R fresh blood, G old blood / grime, B tears); skin gets a pallor.
STAINS = "/Game/Kamra/Textures"
SKIN = {  # Basecolor multiply, scatter (blood flush) multiply
    "clean": ((1.0, 1.0, 1.0), (1.0, 1.0, 1.0)),
    "pallid": ((0.9, 0.9, 0.92), (0.75, 0.75, 0.8)),
    "dead": ((0.7, 0.74, 0.8), (0.35, 0.35, 0.45)),
    "drowned": ((0.6, 0.72, 0.8), (0.3, 0.4, 0.55)),
}
# character -> skin, graphic stain no. (0 none), graphic strength, tile no. (0 none), tile strength, wet
CONDITION = {
    "Attendant": ("pallid", 0, 0.0, 0, 0.0, False),      # unnervingly pristine
    "Bellman": ("dead", 1, 1.0, 1, 0.6, False),          # sprayed, dirty cuffs
    "Waitress": ("dead", 2, 1.0, 0, 0.0, False),         # blood down the front
    "HollowGuestA": ("dead", 0, 0.0, 2, 0.9, False),     # 1955: ballroom dust and soot
    "HollowGuestB": ("pallid", 3, 0.7, 1, 0.4, False),
    "Charlotte": ("pallid", 0, 0.0, 2, 0.35, False),     # a clean nightdress, dirt at the hem
    "BathGhost": ("drowned", 0, 0.0, 0, 0.0, True),
    "Groundskeeper": ("clean", 2, 0.5, 2, 1.0, False),   # mud, and something on his hands
    "Arthur": ("clean", 0, 0.0, 2, 0.3, False),
    "Evelyn": ("clean", 0, 0.0, 0, 0.0, False),
    "Harrow": ("pallid", 0, 0.0, 0, 0.0, False),
    "Daniel": ("clean", 0, 0.0, 0, 0.0, False),
    "Stiltwalker": ("dead", 3, 1.0, 1, 1.0, False),
    "Shear": ("dead", 1, 1.0, 1, 1.0, False),            # soaked
    "Drowned": ("drowned", 0, 0.0, 2, 0.6, True),
}
FRESH, OLD, TORN, GRIME = (0.16, 0.004, 0.004), (0.06, 0.022, 0.01), (0.008, 0.006, 0.006), (0.035, 0.028, 0.02)


def _set(mi, kind, name, value):
    mel = unreal.MaterialEditingLibrary
    try:
        if kind == "V":
            mel.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(value[0], value[1], value[2], 1.0))
        elif kind == "S":
            mel.set_material_instance_scalar_parameter_value(mi, name, float(value))
        else:
            mel.set_material_instance_texture_parameter_value(mi, name, value)
    except Exception as e:
        unreal.log_warning(f"KAMRA_TUNE: {mi.get_name()} {name}: {e}")


def _instances(folder):
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        return []
    out = []
    for path in unreal.EditorAssetLibrary.list_assets(folder, recursive=True):
        a = unreal.load_asset(path.split(".")[0])
        if isinstance(a, unreal.MaterialInstanceConstant):
            out.append(a)
    return out


def tune_condition():
    mel = unreal.MaterialEditingLibrary
    for name, (skin, gfx, gstr, tile, tstr, wet) in CONDITION.items():
        base = f"{BUILT}/MH_{name}"
        n = 0
        for mi in _instances(f"{base}/Clothing"):
            names = [str(p) for p in mel.get_texture_parameter_names(mi)]
            if "PrintGraphicMap" in names:
                if gfx:
                    _set(mi, "T", "PrintGraphicMap", unreal.load_asset(f"{STAINS}/T_Stain_Graphic_{gfx:02d}"))
                _set(mi, "S", "PrintGraphicStrength", gstr)
                _set(mi, "V", "PrintGraphicColorA", FRESH)
                _set(mi, "V", "PrintGraphicColorB", OLD)
                _set(mi, "V", "PrintGraphicColorC", TORN)
            if "Print1Map" in names:
                if tile:
                    _set(mi, "T", "Print1Map", unreal.load_asset(f"{STAINS}/T_Stain_Tile_{tile:02d}"))
                _set(mi, "S", "Print1Strength", tstr)
                _set(mi, "S", "Print1Tiling", 2.0)
                _set(mi, "V", "Print1ColorA", OLD)
                _set(mi, "V", "Print1ColorB", GRIME)
                _set(mi, "V", "Print1ColorC", TORN)
            if wet:
                _set(mi, "S", "C_roughness value", 0.3)
                _set(mi, "S", "RoughnessMap_MultValue", 0.45)
            mel.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
            n += 1
        k = 0
        colour, scatter = SKIN[skin]
        for folder in (f"{base}/Body/Materials", f"{base}/Face/Materials"):
            for mi in _instances(folder):
                vec = [str(p) for p in mel.get_vector_parameter_names(mi)]
                if "Basecolor Global Multiply Post-Bake" in vec:
                    _set(mi, "V", "Basecolor Global Multiply Post-Bake", colour)
                    if "Scatter Color Global Multiply (PT) Post-Bake" in vec:
                        _set(mi, "V", "Scatter Color Global Multiply (PT) Post-Bake", scatter)
                    mel.update_material_instance(mi)
                    unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
                    k += 1
        unreal.log(f"KAMRA_TUNE: {name}: condition {skin}, {n} clothing / {k} skin materials")


def import_stains():
    import os
    src = os.path.join(unreal.Paths.project_dir(), "SourceAssets", "Generated", "Textures")
    names = [f"T_Stain_Graphic_{i:02d}" for i in range(1, 4)] + [f"T_Stain_Tile_{i:02d}" for i in range(1, 3)]
    tasks = []
    for n in names:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(src, n + ".png")
        t.destination_path = STAINS
        t.destination_name = n
        t.replace_existing = True
        t.automated = True
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for n in names:
        tex = unreal.load_asset(f"{STAINS}/{n}")
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        unreal.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)


tune_data()
tune_outfits()
import_stains()
tune_condition()
unreal.log("KAMRA_TUNE: RESULT ok")
