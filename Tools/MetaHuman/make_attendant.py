"""KAMRA - build the Attendant MetaHuman headless.

Run with the editor CLOSED (the -ini switch lets the texture baker run headless, for this run only):
  UnrealEditor-Cmd.exe "D:/Unreal Engine/Kamra/Kamra.uproject" -run=pythonscript
      -script="D:/Unreal Engine/Kamra/Tools/MetaHuman/make_attendant.py" -unattended -nopause -log
      -ini:Engine:[ConsoleVariables]:TextureGraph.AllowCommandlets=1

The face is original: the default face's landmarks, moved by small mirrored fixed-seed offsets
(no scan, preset copy or likeness of any real person - brief section 3). Every stage logs "KAMRA_MH:" lines and
carries on if it fails, so one run shows everything that is missing (e.g. cloud rigging needs an Epic sign-in).
"""

import os
import random
import unreal

CHAR_PATH = "/Game/Kamra/Characters/MetaHumans/MH_Attendant"
BUILD_PATH = "/Game/Kamra/Characters/MetaHumans/Built"
COMMON_PATH = "/Game/Kamra/Characters/MetaHumans/Built/Common"
DATA_PATH = "/Game/Kamra/Characters"
DATA_NAME = "DA_FigureVisuals"
SEED = 3120  # fixed: the same Attendant every run

# Brief palette: burgundy / oxblood uniform, near-black trim, antique gold.
BURGUNDY = unreal.LinearColor(0.16, 0.012, 0.02, 1.0)
NEAR_BLACK = unreal.LinearColor(0.012, 0.010, 0.010, 1.0)
GOLD = unreal.LinearColor(0.45, 0.30, 0.09, 1.0)
HAIR_MELANIN = 0.92  # very dark brown/black

STATUS = {}
CHOSEN = []  # (slot, item key, wanted params) picked by the wardrobe stage


def log(msg):
    unreal.log(f"KAMRA_MH: {msg}")


def stage(name):
    def wrap(fn):
        def run(*a, **k):
            try:
                result = fn(*a, **k)
                STATUS[name] = "ok"
                return result
            except Exception as e:  # keep going: report everything in one run
                STATUS[name] = f"FAILED: {e}"
                unreal.log_warning(f"KAMRA_MH: {name} failed: {e}")
                return None
        return run
    return wrap


def assets_under(path):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.scan_paths_synchronous([path], True)
    return reg.get_assets_by_path(path, recursive=True)


def wardrobe_items(assets):
    return [a for a in assets if str(a.asset_class_path.asset_name) == "MetaHumanWardrobeItem"]


def pick(assets, prefer, avoid=()):
    """First asset whose name contains a preferred word (in order), else None."""
    names = [(str(a.asset_name), a) for a in assets]
    for word in prefer:
        for n, a in names:
            low = n.lower()
            if word in low and not any(x in low for x in avoid):
                return a
    return None


@stage("body")
def shape_body(mh, ch):
    cons = mh.get_body_constraints(ch)
    by = {str(c.name).lower().replace(" ", "_"): c for c in cons}
    log("body constraints: " + ", ".join(sorted(by)))
    targets = {"height": 188.0}
    for key, value in targets.items():
        if key in by:
            by[key].is_active = True
            by[key].target_measurement = value
    mh.set_body_constraints(ch, list(by.values()))
    mh.commit_body_state(ch)


@stage("face")
def shape_face(mh, ch):
    """Original face via the supported sculpt API: move the face landmarks by small, mirrored, fixed-seed offsets.
    (The raw model coefficients are a serialized state, not sliders - editing them corrupts it.)"""
    pts = [unreal.Vector(p.x, p.y, p.z) for p in mh.get_face_landmarks(ch)]
    if not pts:
        raise RuntimeError("no face landmarks")
    comps = lambda v: (v.x, v.y, v.z)

    def mirrored(v, axis):
        c = list(comps(v)); c[axis] = -c[axis]; return c

    def nearest(c):
        best, bi = 1e18, -1
        for j, q in enumerate(pts):
            d = sum((a - b) ** 2 for a, b in zip(c, comps(q)))
            if d < best:
                best, bi = d, j
        return bi, best ** 0.5

    # The lateral axis is the one the landmark set is mirror-symmetric about.
    errs = []
    for axis in range(3):
        errs.append(sum(nearest(mirrored(v, axis))[1] for v in pts) / len(pts))
    axis = errs.index(min(errs))
    log(f"face landmarks: {len(pts)}, lateral axis {axis}, symmetry error {[round(e, 2) for e in errs]}")

    rng = random.Random(SEED)
    deltas = {}
    for i, v in enumerate(pts):
        if i in deltas:
            continue
        j, dist = nearest(mirrored(v, axis))
        d = [max(-0.8, min(0.8, rng.gauss(0.0, 0.35))) for _ in range(3)]  # cm
        if j == i or dist > 0.5 or j in deltas:
            d[axis] = 0.0  # centre-line landmark: stay on the centre line
            deltas[i] = d
        else:
            deltas[i] = d
            m = list(d); m[axis] = -m[axis]
            deltas[j] = m
    idx = sorted(deltas)
    mh.translate_face_landmarks(ch, idx, [unreal.Vector(*deltas[i]) for i in idx])
    after = list(mh.get_face_landmarks(ch))
    moved = sum(((a.x - b.x) ** 2 + (a.y - b.y) ** 2 + (a.z - b.z) ** 2) ** 0.5 for a, b in zip(after, pts)) / len(pts)
    log(f"face: mean landmark move {moved:.3f} cm")
    mh.commit_face_state(ch)


@stage("skin")
def shape_skin(mh, ch):
    skin = unreal.MetaHumanCharacterSkinProperties()
    skin.u = 0.18          # pale
    skin.v = 0.42          # cool, low red
    skin.roughness = 0.72  # a little waxy
    skin.face_texture_index = 5
    skin.body_texture_index = 5
    freckles = unreal.MetaHumanCharacterFrecklesProperties()
    freckles.density = 0.0
    freckles.strength = 0.0
    region = unreal.MetaHumanCharacterAccentRegionProperties()
    region.lightness = 0.45
    region.redness = 0.15
    region.saturation = 0.2
    accents = unreal.MetaHumanCharacterAccentRegions()
    for part in ("cheeks", "chin", "ears", "forehead", "lips", "nose", "scalp", "under_eye"):
        setattr(accents, part, region)
    settings = unreal.MetaHumanCharacterSkinSettings()
    settings.skin = skin
    settings.freckles = freckles
    settings.accents = accents
    mh.commit_skin_settings(ch, settings)


def selected_slots(ch):
    return {str(d.selection.slot_name) for d in ch.internal_collection.default_instance.get_slot_selection_data()}


def add_item(ch, slot, item_asset):
    key = ch.internal_collection.try_add_item_from_wardrobe_item(slot, item_asset)
    sel = unreal.MetaHumanPipelineSlotSelection(slot_name=slot, selected_item=key)
    ch.internal_collection.default_instance.try_add_slot_selection(sel)
    return key


def set_params(ch, key, wanted):
    params = ch.internal_collection.default_instance.get_instance_parameters(
        item_path=unreal.MetaHumanPaletteItemPath(item_key=key))
    log("  params: " + ", ".join(str(p.name) for p in params))
    count = 0
    for p in params:
        name = str(p.name)
        for match, value in wanted:
            if match(name):
                try:
                    if isinstance(value, unreal.LinearColor):
                        p.set_color(value=value)
                    else:
                        p.set_float(value=value)
                    log(f"  set {name}")
                    count += 1
                except Exception as e:
                    log(f"  could not set {name}: {e}")
                break
    return count


@stage("wardrobe")
def dress(mh, ch):
    base = "/MetaHumanCharacter/Optional"
    hair_all = wardrobe_items(assets_under(f"{base}/Grooms/Bindings/Hair"))
    brows_all = wardrobe_items(assets_under(f"{base}/Grooms/Bindings/Eyebrows"))
    outfits_all = wardrobe_items(assets_under(f"{base}/Clothing"))
    log(f"hair options: {[str(a.asset_name) for a in hair_all][:40]}")
    log(f"outfit options: {[str(a.asset_name) for a in outfits_all][:40]}")
    if not hair_all and not outfits_all:
        raise RuntimeError("MetaHuman Creator Core Data (optional content) is not installed")

    hair = pick(hair_all, ["slick", "sidepart", "side_part", "classic", "s_short", "_s_", "short", "buzz"],
                avoid=("bang", "long", "afro", "bun", "pony", "braid"))
    brows = pick(brows_all, ["thin", "fine", "s_", "medium"])
    outfit = pick(outfits_all, ["suit", "formal", "blazer", "tux", "jacket", "coat", "shirt"], avoid=("hood",))
    if outfit is None and outfits_all:
        outfit = outfits_all[0]

    for slot, choice, wanted in (
        ("Hair", hair, [(lambda n: "melanin" in n.lower(), HAIR_MELANIN)]),
        ("Eyebrows", brows, [(lambda n: "melanin" in n.lower(), HAIR_MELANIN)]),
        ("Outfits", outfit, [
            (lambda n: "primary" in n.lower() and "color" in n.lower(), BURGUNDY),
            (lambda n: "secondary" in n.lower() and "color" in n.lower(), NEAR_BLACK),
            (lambda n: "tertiary" in n.lower() and "color" in n.lower(), GOLD),
        ]),
    ):
        if choice is None:
            log(f"{slot}: nothing suitable found")
            continue
        if slot in selected_slots(ch):
            log(f"{slot}: already chosen, keeping it")
            continue
        item = unreal.load_asset(str(choice.package_name))
        key = add_item(ch, slot, item)
        log(f"{slot}: {choice.asset_name}")
        CHOSEN.append((slot, key, wanted))


def apply_colours(ch):
    """Item parameters only exist once the collection is built, so this runs after the first build."""
    count = 0
    for slot, key, wanted in CHOSEN:
        log(f"{slot} colours:")
        count += set_params(ch, key, wanted)
    return count


@stage("auto_rig")
def rig(mh, ch):
    p = unreal.MetaHumanCharacterAutoRiggingRequestParams()
    p.blocking = True
    p.report_progress = False
    p.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
    mh.request_auto_rigging(character=ch, params=p)


@stage("textures")
def textures(mh, ch):
    p = unreal.MetaHumanCharacterTextureRequestParams()
    p.blocking = True
    p.report_progress = False
    mh.request_texture_sources(character=ch, params=p)
    if not ch.has_high_resolution_textures:
        raise RuntimeError("no high-resolution textures after request (Epic sign-in needed?)")


@stage("build")
def build(mh, ch):
    if not mh.can_build_meta_human(character=ch):
        raise RuntimeError("can_build_meta_human is False (needs auto-rig + textures)")
    p = unreal.MetaHumanCharacterEditorBuildParameters()
    p.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
    p.pipeline_quality = unreal.MetaHumanQualityLevel.MEDIUM
    p.absolute_build_path = BUILD_PATH
    p.common_folder_path = COMMON_PATH
    p.enable_wardrobe_item_validation = False
    run_build(mh, ch, p)
    if CHOSEN and apply_colours(ch) > 0:
        log("rebuilding with uniform colours")
        run_build(mh, ch, p)


def run_build(mh, ch, p):
    """Copying Epic's shared face control rigs logs 'Cannot break link' errors, which Python raises as exceptions
    even though the assembly succeeds. Judge the build by its output Blueprint instead."""
    bp = f"{BUILD_PATH}/MH_Attendant/BP_MH_Attendant"
    try:
        mh.build_meta_human(character=ch, params=p)
    except Exception as e:
        if "Cannot break link" in str(e) and unreal.EditorAssetLibrary.does_asset_exist(bp):
            log("build: ignored control-rig link messages (assembly succeeded)")
        else:
            raise


@stage("figure_data")
def register_figure():
    bps = [a for a in assets_under(BUILD_PATH)
           if str(a.asset_class_path.asset_name) == "Blueprint" and "attendant" in str(a.asset_name).lower()]
    if not bps:
        raise RuntimeError(f"no assembled Attendant Blueprint under {BUILD_PATH}")
    bp = unreal.load_asset(str(bps[0].package_name))
    log(f"assembled blueprint: {bps[0].package_name}")

    full = f"{DATA_PATH}/{DATA_NAME}"
    data = unreal.load_asset(full) if unreal.EditorAssetLibrary.does_asset_exist(full) else None
    if data is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.KamraFigureVisualsData)
        data = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            DATA_NAME, DATA_PATH, unreal.KamraFigureVisualsData, factory)

    visual = unreal.KamraFigureVisual()
    visual.actor_class = bp.generated_class()
    # Placeholders face +X; MetaHumans face +Y. Both stand on their pivot.
    visual.offset = unreal.Transform(location=[0, 0, 0], rotation=unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), scale=[1, 1, 1])
    visual.ignore_placeholder_scale = True
    figures = data.get_editor_property("figures")
    figures["SM_Attendant"] = visual
    data.set_editor_property("figures", figures)
    unreal.EditorAssetLibrary.save_loaded_asset(data, only_if_is_dirty=False)


def main():
    # KAMRA_MH_MODE=build: only build + register. The texture baker needs the full editor (it refuses, or crashes,
    # in a commandlet), so the build runs via UnrealEditor.exe -ExecutePythonScript and the editor quits afterwards.
    build_only = os.environ.get("KAMRA_MH_MODE", "").lower() == "build"
    ch = unreal.load_asset(CHAR_PATH)
    if ch is None:
        raise RuntimeError(f"{CHAR_PATH} not found")
    mh = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
    if not mh.try_add_object_to_edit(ch):
        raise RuntimeError("could not edit MH_Attendant (is it open somewhere?)")
    try:
        if build_only:
            remember_chosen(ch)
        else:
            shape_body(mh, ch)
            shape_face(mh, ch)
            shape_skin(mh, ch)
            dress(mh, ch)
            unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
            rig(mh, ch)
            textures(mh, ch)
            unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
        if build_only:
            build(mh, ch)
            unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    finally:
        if mh.is_object_added_for_editing(ch):
            mh.remove_object_to_edit(ch)
    if STATUS.get("build") == "ok":
        register_figure()
    unreal.EditorAssetLibrary.save_directory("/Game/Kamra/Characters", only_if_is_dirty=True, recursive=True)
    for k, v in STATUS.items():
        log(f"RESULT {k}: {v}")
    if build_only:
        unreal.SystemLibrary.quit_editor()


def remember_chosen(ch):
    """Rebuild CHOSEN from the character's saved slot selections (build-only mode)."""
    wanted = {
        "Hair": [(lambda n: "melanin" in n.lower(), HAIR_MELANIN)],
        "Eyebrows": [(lambda n: "melanin" in n.lower(), HAIR_MELANIN)],
        "Outfits": [
            (lambda n: "primary" in n.lower() and "color" in n.lower(), BURGUNDY),
            (lambda n: "secondary" in n.lower() and "color" in n.lower(), NEAR_BLACK),
            (lambda n: "tertiary" in n.lower() and "color" in n.lower(), GOLD),
        ],
    }
    try:
        sels = [d.selection for d in ch.internal_collection.default_instance.get_slot_selection_data()]
    except Exception as e:
        log(f"could not read slot selections: {e}")
        return
    for sel in sels:
        slot = str(sel.get_editor_property("slot_name"))
        if slot in wanted and slot not in [c[0] for c in CHOSEN]:
            CHOSEN.append((slot, sel.get_editor_property("selected_item"), wanted[slot]))
            log(f"saved selection: {slot}")


main()
