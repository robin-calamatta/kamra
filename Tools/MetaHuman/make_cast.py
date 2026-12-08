"""KAMRA - build the human cast as MetaHumans (the Attendant has its own script, make_attendant.py).

Each character starts as a copy of one of Epic's MetaHuman Creator presets (for sex and build), then gets its own
face (mirrored fixed-seed landmark sculpt, so it is not the stock preset face), height, skin and hair.

Two passes, same as the Attendant:
  1. Headless, editor CLOSED - shape, Epic auto-rig and texture download (needs Robin's Epic sign-in):
       UnrealEditor-Cmd.exe "D:/Unreal Engine/Kamra/Kamra.uproject" -run=pythonscript
           -script="D:/Unreal Engine/Kamra/Tools/MetaHuman/make_cast.py" -unattended -nopause -log
  2. Build in the full editor (the texture baker refuses to run in a commandlet), which quits when done:
       set KAMRA_MH_MODE=build, then UnrealEditor.exe "<uproject>" -ExecutePythonScript="<this file>"
Optional: KAMRA_MH_ONLY=Waitress,Charlotte limits a run to those characters.
"""

import os
import random
import unreal

ROOT = "/Game/Kamra/Characters/MetaHumans"
BUILD_PATH = f"{ROOT}/Built"
COMMON_PATH = f"{ROOT}/Built/Common"
PRESETS = "/MetaHumanCharacter/Optional/Presets"
DATA = "/Game/Kamra/Characters/DA_FigureVisuals"

# name: preset, placeholder meshes it replaces, seed, body targets (cm), skin (u, v, roughness), hair words, melanin,
#       world scale (1 = as built), face sculpt strength (cm).
# Skin u: 0 pale .. 1 dark. v: 0 cool/grey .. 1 warm/red. The dead and the drowned are grey and cool.
CAST = {
    "Bellman": dict(preset="Victor", meshes=["SM_Bellman"], seed=1955, body={"height": 200},
                    skin=(0.16, 0.30, 0.75), hair=["slick", "pulledback", "clean"], melanin=0.85, scale=1.2, face=0.55),
    "HollowGuestA": dict(preset="Lorenzo", meshes=["SM_HollowGuest_A", "SM_HollowGuest_A_Raised"], seed=4101,
                         body={"height": 180}, skin=(0.12, 0.22, 0.82), hair=["sidesweptfringe", "slick", "clean"],
                         melanin=0.6, scale=1.0, face=0.5),
    "HollowGuestB": dict(preset="Vivian", meshes=["SM_HollowGuest_B", "SM_HollowGuest_B_Raised"], seed=4102,
                         body={"height": 166}, skin=(0.12, 0.22, 0.82), hair=["updo", "sweptup", "bob"],
                         melanin=0.5, scale=1.0, face=0.5),
    "Waitress": dict(preset="Ada", meshes=["SM_Waitress", "SM_Waitress_Raised"], seed=4210, body={"height": 165},
                     skin=(0.15, 0.35, 0.7), hair=["pulledback", "lowponytail", "updo"], melanin=0.7, scale=1.0, face=0.45),
    "Charlotte": dict(preset="Tuya", meshes=["SM_Charlotte", "SM_Charlotte_Raised"], seed=1976, body={"height": "min"},
                      skin=(0.14, 0.40, 0.6), hair=["bobstraight", "bobbangs", "bob"], melanin=0.55, scale=0.85, face=0.35),
    "BathGhost": dict(preset="Sook-ja", meshes=["SM_BathGhost", "SM_BathGhost_Raised", "SM_BathGhost_B", "SM_BathGhost_B_Raised"],
                      seed=4330, body={"height": 162}, skin=(0.08, 0.15, 0.35), hair=["l_straight", "messyclumps", "l_"],
                      melanin=0.45, scale=1.0, face=0.5),
    "Groundskeeper": dict(preset="Bruce", meshes=["SM_Groundskeeper"], seed=4440, body={"height": 186},
                          skin=(0.2, 0.45, 0.8), hair=["baldingstubble", "hairloss", "recede"], melanin=0.4, scale=1.0, face=0.5),
    "Arthur": dict(preset="Dominic", meshes=["SM_Res_Arthur"], seed=1999, body={"height": 178},
                   skin=(0.2, 0.42, 0.7), hair=["brushcut", "buzz", "clean"], melanin=0.75, scale=1.0, face=0.5),
    "Evelyn": dict(preset="Jelena", meshes=["SM_Res_Evelyn"], seed=1998, body={"height": 167},
                   skin=(0.15, 0.38, 0.62), hair=["boblayered", "bobstraight", "pulledback"], melanin=0.65, scale=1.0, face=0.45),
    "Harrow": dict(preset="Walter", meshes=["SM_Res_Harrow"], seed=1922, body={"height": 176},
                   skin=(0.14, 0.32, 0.78), hair=["slick", "hairloss", "clean"], melanin=0.2, scale=1.0, face=0.45),
    "Daniel": dict(preset="Mikel", meshes=["SM_Familiar", "SM_Familiar_Raised"], seed=14, body={"height": 182},
                   skin=(0.18, 0.40, 0.68), hair=["casual", "messy", "clean"], melanin=0.8, scale=1.0, face=0.5),
    # The creatures are the same people, corrupted (Docs/STORY.md): realistic skin and bodies pushed past human.
    "Stiltwalker": dict(preset="Victor", meshes=["SM_Stiltwalker_Placeholder"], seed=317,
                        body={"height": 221, "fat": -3, "muscularity": -2}, skin=(0.05, 0.08, 0.55),
                        hair=["hairloss", "baldingstubble"], melanin=0.3, scale=(0.92, 0.92, 1.22), face=0.8, pose="walk"),
    "Shear": dict(preset="Bruce", meshes=["SM_Shear_Placeholder"], seed=666,
                  body={"height": 205, "muscularity": 2, "fat": 1}, skin=(0.1, 0.12, 0.85),
                  hair=["baldingstubble", "hairloss"], melanin=0.3, scale=1.0, face=0.8, pose="walk",
                  props=[("/Game/Kamra/Meshes/Characters/SM_Shear_Blade", "hand_r", (0, 0, 0)),
                         ("/Game/Kamra/Meshes/Characters/SM_Shear_Blade", "hand_l", (0, 180, 0))]),
    "Drowned": dict(preset="Aera", meshes=["SM_Drowned", "SM_Crawler"], seed=4040,
                    body={"height": 170, "fat": -2}, skin=(0.04, 0.02, 0.18),
                    hair=["l_messyclumps", "l_straight"], melanin=0.35, scale=1.0, face=0.6),
}

# The Choir is the Waitress (Docs/STORY.md).
CAST["Waitress"]["meshes"].append("SM_Choir")

ANIM = "/MetaHumanCharacter/Optional/Animation/UEFNAnimPreset/Locomotion"
POSES = {"idle": f"{ANIM}/AS_MH_Neutral_Stand_Idle_Loop", "walk": f"{ANIM}/AS_MH_Neutral_Walk_Loop_F"}

STATUS = {}


def log(msg):
    unreal.log(f"KAMRA_MH: {msg}")


def step(name, fn, *a):
    try:
        fn(*a)
        STATUS[name] = "ok"
        return True
    except Exception as e:
        STATUS[name] = f"FAILED: {e}"
        unreal.log_warning(f"KAMRA_MH: {name} failed: {e}")
        return False


def assets_under(path):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.scan_paths_synchronous([path], True)
    return reg.get_assets_by_path(path, recursive=True)


def wardrobe_items(path):
    return [a for a in assets_under(path) if str(a.asset_class_path.asset_name) == "MetaHumanWardrobeItem"]


def pick(assets, prefer):
    for word in prefer:
        for a in assets:
            if word in str(a.asset_name).lower():
                return a
    return None


# --- pass 1: shape, rig, textures -----------------------------------------------------------------------------------

def character_asset(name, spec):
    path = f"{ROOT}/MH_{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path), False
    src = f"{PRESETS}/{spec['preset']}"
    assets_under(PRESETS)  # plugin content is not in the asset registry until scanned
    if unreal.load_asset(src) is None:
        raise RuntimeError(f"preset {src} not found")
    ch = unreal.EditorAssetLibrary.duplicate_asset(src, path)
    if ch is None:
        raise RuntimeError(f"could not copy {src}")
    log(f"{name}: new character from preset {spec['preset']}")
    return ch, True


def shape_body(mh, ch, spec):
    cons = mh.get_body_constraints(ch)
    by = {str(c.name).lower(): c for c in cons}
    for key, value in spec["body"].items():
        c = by.get(key)
        if c is None:
            continue
        target = c.min_measurement if value == "min" else value  # "min" = as small as the model allows (Charlotte)
        c.is_active = True
        c.target_measurement = max(c.min_measurement, min(c.max_measurement, target))
        log(f"  {key}: {c.target_measurement:.1f} -> {c.target_measurement:.1f} (range {c.min_measurement:.0f}-{c.max_measurement:.0f})")
    mh.set_body_constraints(ch, list(by.values()))
    mh.commit_body_state(ch)


def shape_face(mh, ch, spec, seed):
    pts = [unreal.Vector(p.x, p.y, p.z) for p in mh.get_face_landmarks(ch)]
    if not pts:
        raise RuntimeError("no face landmarks")
    comps = lambda v: (v.x, v.y, v.z)

    def nearest(c):
        best, bi = 1e18, -1
        for j, q in enumerate(pts):
            d = sum((x - y) ** 2 for x, y in zip(c, comps(q)))
            if d < best:
                best, bi = d, j
        return bi, best ** 0.5

    def mirrored(v, axis):
        c = list(comps(v)); c[axis] = -c[axis]; return c

    errs = [sum(nearest(mirrored(v, axis))[1] for v in pts) / len(pts) for axis in range(3)]
    axis = errs.index(min(errs))
    rng = random.Random(seed)
    sigma, clip = spec["face"], spec["face"] * 2.2
    deltas = {}
    for i, v in enumerate(pts):
        if i in deltas:
            continue
        j, dist = nearest(mirrored(v, axis))
        d = [max(-clip, min(clip, rng.gauss(0.0, sigma))) for _ in range(3)]
        if j == i or dist > 0.5 or j in deltas:
            d[axis] = 0.0
            deltas[i] = d
        else:
            deltas[i] = d
            m = list(d); m[axis] = -m[axis]
            deltas[j] = m
    idx = sorted(deltas)
    mh.translate_face_landmarks(ch, idx, [unreal.Vector(*deltas[i]) for i in idx])
    after = list(mh.get_face_landmarks(ch))
    moved = sum(((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2) ** 0.5 for a, b in zip(after, pts)) / len(pts)
    log(f"  face: mean landmark move {moved:.3f} cm")
    mh.commit_face_state(ch)


def shape_skin(mh, ch, spec):
    settings = ch.skin_settings
    skin = settings.skin
    skin.u, skin.v, skin.roughness = spec["skin"]
    settings.skin = skin
    freckles = settings.freckles
    freckles.density = 0.0
    freckles.strength = 0.0
    settings.freckles = freckles
    mh.commit_skin_settings(ch, settings)


def dress(ch, spec):
    base = "/MetaHumanCharacter/Optional"
    have = {str(d.selection.slot_name) for d in ch.internal_collection.default_instance.get_slot_selection_data()}
    for slot, folder, words in (("Hair", "Grooms/Bindings/Hair", spec["hair"]),
                                ("Eyebrows", "Grooms/Bindings/Eyebrows", ["thin", "fine", "s_"]),
                                ("Outfits", "Clothing", ["defaultgarment"])):
        if slot in have:
            log(f"  {slot}: keeping the preset's choice")
            continue
        choice = pick(wardrobe_items(f"{base}/{folder}"), words)
        if choice is None:
            log(f"  {slot}: nothing suitable")
            continue
        item = unreal.load_asset(str(choice.package_name))
        key = ch.internal_collection.try_add_item_from_wardrobe_item(slot, item)
        sel = unreal.MetaHumanPipelineSlotSelection(slot_name=slot, selected_item=key)
        ch.internal_collection.default_instance.try_add_slot_selection(sel)
        log(f"  {slot}: {choice.asset_name}")


def replace_hair(ch, spec):
    """Presets come with their own hair; swap it for this character's period style."""
    inst = ch.internal_collection.default_instance
    sels = [d.selection for d in inst.get_slot_selection_data()]
    if not any(str(s.slot_name) == "Hair" for s in sels):
        return
    choice = pick(wardrobe_items("/MetaHumanCharacter/Optional/Grooms/Bindings/Hair"), spec["hair"])
    if choice is None:
        return
    item = unreal.load_asset(str(choice.package_name))
    key = ch.internal_collection.try_add_item_from_wardrobe_item("Hair", item)
    inst.set_single_slot_selection("Hair", key)
    log(f"  Hair: {choice.asset_name}")


def rig_and_textures(mh, ch):
    p = unreal.MetaHumanCharacterAutoRiggingRequestParams()
    p.blocking = True
    p.report_progress = False
    p.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
    mh.request_auto_rigging(character=ch, params=p)
    t = unreal.MetaHumanCharacterTextureRequestParams()
    t.blocking = True
    t.report_progress = False
    mh.request_texture_sources(character=ch, params=t)
    if not ch.has_high_resolution_textures:
        raise RuntimeError("no high-resolution textures (Epic sign-in?)")


def prepare(mh, name, spec):
    ch, _ = character_asset(name, spec)
    if not mh.try_add_object_to_edit(ch):
        raise RuntimeError("could not open for editing")
    try:
        step(f"{name}.body", shape_body, mh, ch, spec)
        step(f"{name}.face", shape_face, mh, ch, spec, spec["seed"])
        step(f"{name}.skin", shape_skin, mh, ch, spec)
        step(f"{name}.hair", replace_hair, ch, spec)
        step(f"{name}.wardrobe", dress, ch, spec)
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
        step(f"{name}.rig_textures", rig_and_textures, mh, ch)
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    finally:
        mh.remove_object_to_edit(ch)


# --- pass 2: build and register -------------------------------------------------------------------------------------

def build(mh, name):
    ch = unreal.load_asset(f"{ROOT}/MH_{name}")
    if ch is None:
        raise RuntimeError("character not prepared")
    if not mh.try_add_object_to_edit(ch):
        raise RuntimeError("could not open for editing")
    try:
        if not mh.can_build_meta_human(character=ch):
            raise RuntimeError("not ready to build (needs auto-rig + textures)")
        p = unreal.MetaHumanCharacterEditorBuildParameters()
        p.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        p.pipeline_quality = unreal.MetaHumanQualityLevel.MEDIUM
        p.absolute_build_path = BUILD_PATH
        p.common_folder_path = COMMON_PATH
        p.enable_wardrobe_item_validation = False
        bp = f"{BUILD_PATH}/MH_{name}/BP_MH_{name}"
        try:
            mh.build_meta_human(character=ch, params=p)
        except Exception as e:
            # Copying Epic's shared face rigs logs "Cannot break link"; the assembly still succeeds.
            if not ("Cannot break link" in str(e) and unreal.EditorAssetLibrary.does_asset_exist(bp)):
                raise
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
        # Save the build now: a later build can run out of video memory and take the editor down.
        unreal.EditorAssetLibrary.save_directory(f"{BUILD_PATH}/MH_{name}", only_if_is_dirty=False, recursive=True)
        unreal.EditorAssetLibrary.save_directory(COMMON_PATH, only_if_is_dirty=True, recursive=True)
        log(f"{name}: built and saved")
    finally:
        mh.remove_object_to_edit(ch)


def register(names):
    data = unreal.load_asset(DATA)
    if data is None:
        raise RuntimeError(f"{DATA} missing (run make_attendant.py first)")
    figures = data.get_editor_property("figures")
    for name in names:
        bp_path = f"{BUILD_PATH}/MH_{name}/BP_MH_{name}"
        if not unreal.EditorAssetLibrary.does_asset_exist(bp_path):
            log(f"{name}: not built, not registered")
            continue
        bp = unreal.load_asset(bp_path)
        spec = CAST[name]
        s = spec["scale"]
        s3 = list(s) if isinstance(s, (tuple, list)) else [s, s, s]
        pose = unreal.load_asset(POSES[spec.get("pose", "idle")])
        for mesh in spec["meshes"]:
            v = unreal.KamraFigureVisual()
            v.actor_class = bp.generated_class()
            v.offset = unreal.Transform(location=[0, 0, 0], rotation=unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), scale=s3)
            v.ignore_placeholder_scale = True
            if pose:
                v.pose = pose
            props = []
            for path, socket, rot in spec.get("props", []):
                prop = unreal.load_asset(path)
                if prop is None:
                    log(f"{name}: prop {path} missing")
                    continue
                a = unreal.KamraFigureAttachment()
                a.mesh = prop
                a.socket = socket
                a.offset = unreal.Transform(location=[0, 0, 0], rotation=unreal.Rotator(roll=rot[2], pitch=rot[0], yaw=rot[1]), scale=[1, 1, 1])  # rot is (pitch, yaw, roll)
                props.append(a)
            v.attachments = props
            figures[mesh] = v
        log(f"{name}: registered for {', '.join(spec['meshes'])}")
    idle = unreal.load_asset(POSES["idle"])
    if idle and "SM_Attendant" in figures:
        v = figures["SM_Attendant"]
        v.pose = idle
        figures["SM_Attendant"] = v
    data.set_editor_property("figures", figures)
    unreal.EditorAssetLibrary.save_loaded_asset(data, only_if_is_dirty=False)


def main():
    only = [n.strip() for n in os.environ.get("KAMRA_MH_ONLY", "").split(",") if n.strip()]
    names = [n for n in CAST if not only or n in only]
    build_mode = os.environ.get("KAMRA_MH_MODE", "").lower() == "build"
    mh = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
    for name in names:
        log(f"=== {name} ===")
        if build_mode:
            built = unreal.EditorAssetLibrary.does_asset_exist(f"{BUILD_PATH}/MH_{name}/BP_MH_{name}")
            if built and not os.environ.get("KAMRA_MH_REBUILD"):
                log(f"{name}: already built (set KAMRA_MH_REBUILD=1 to rebuild)")
                continue
            step(f"{name}.build", build, mh, name)
        else:
            step(f"{name}.prepare", prepare, mh, name, CAST[name])
        unreal.SystemLibrary.collect_garbage()
    if build_mode:
        step("register", register, names)
    unreal.EditorAssetLibrary.save_directory("/Game/Kamra/Characters", only_if_is_dirty=True, recursive=True)
    for k, v in STATUS.items():
        log(f"RESULT {k}: {v}")
    if build_mode:
        unreal.SystemLibrary.quit_editor()


main()
