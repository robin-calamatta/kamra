"""KAMRA - the creatures Robin added from Fab, put to work (idempotent).

  Whisper (Leks)            -> the Stiltwalker: an emaciated grey thing about 2.7 m tall, its own idle/walk/run.
  Free clown monster        -> the Shear (blades in both hands), Mister Pockets in Room 320, and a hallway runner.
  Zombie Female: Nurse      -> the night nurses of Room 324 (Ward C) and a hallway runner.

Placeholders SM_Clown / SM_Nurse are copies of a kit figure mesh: the game places them, DA_FigureVisuals swaps them
for the real thing (UKamraFigureVisualsSubsystem). Run headless after tune_figures.py.
"""
import unreal

DA = "/Game/Kamra/Characters/DA_FigureVisuals"
MESHES = "/Game/Kamra/Meshes/Characters"
EAL = unreal.EditorAssetLibrary


def ensure_placeholder(name):
    path = f"{MESHES}/{name}"
    if not EAL.does_asset_exist(path):
        EAL.duplicate_asset(f"{MESHES}/SM_HollowGuest_A", path)
        EAL.save_asset(path)
    return path


def height_of(mesh_path):
    m = unreal.load_asset(mesh_path)
    b = m.get_bounds()
    return b.origin.z + b.box_extent.z


def visual(skel, parts, idle, walk, run, height, *, walk_speed=140.0, run_speed=380.0, stutter=0.0, stare=False,
           freeze=False, idle_rate=1.0, scale_from_creature=False, yaw=0.0):
    v = unreal.KamraFigureVisual()
    v.set_editor_property("actor_class", None)
    v.set_editor_property("skeletal_mesh", unreal.load_asset(skel))
    v.set_editor_property("skeletal_parts", [unreal.load_asset(p) for p in parts])
    s = height / max(height_of(skel), 1.0)
    v.set_editor_property("offset", unreal.Transform([0, 0, 0], unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw), [s, s, s]))
    v.set_editor_property("ignore_placeholder_scale", not scale_from_creature)
    v.set_editor_property("pose", unreal.load_asset(idle))
    v.set_editor_property("walk_pose", unreal.load_asset(walk))
    v.set_editor_property("run_pose", unreal.load_asset(run) if run else None)
    v.set_editor_property("walk_loop_speed", walk_speed)
    v.set_editor_property("run_loop_speed", run_speed)
    v.set_editor_property("stutter_chance", stutter)
    v.set_editor_property("stare_when_unseen", stare)
    v.set_editor_property("freeze_when_watched", freeze)
    v.set_editor_property("idle_rate", idle_rate)
    return v


ensure_placeholder("SM_Clown")
ensure_placeholder("SM_Nurse")

WH = "/Game/Whisper"
CL = "/Game/clown_monster"
NU = "/Game/ZombieFemale/Asset"
da = unreal.load_asset(DA)
figs = da.get_editor_property("figures")

# The Stiltwalker: Whisper, stretched to about 2.7 m (the creature's own body squashes it under low ceilings).
figs[unreal.Name("SM_Stiltwalker_Placeholder")] = visual(
    f"{WH}/Base_Mesh/SK_Whisper", [], f"{WH}/Animations/Anim_Whisper_Idle1", f"{WH}/Animations/Anim_Whisper_Walk1",
    f"{WH}/Animations/Anim_Whisper_Run", 270.0, walk_speed=120.0, run_speed=420.0, stutter=0.5, scale_from_creature=True)

# The clown: the Shear (its creature body is scaled to 0.72, so build it tall) keeps its blades; in rooms it stares.
clown = (f"{CL}/Meshes/base_mesh/SKM_base_mesh", [], f"{CL}/demo/animation/anim_idle_1", f"{CL}/demo/animation/anim_Walk",
         f"{CL}/demo/animation/anim_run_1")
shear = visual(*clown, 250.0, run_speed=450.0, stutter=0.4, scale_from_creature=True)
old = figs[unreal.Name("SM_Shear_Placeholder")] if unreal.Name("SM_Shear_Placeholder") in figs else None
if old:
    shear.set_editor_property("attachments", old.get_editor_property("attachments"))
figs[unreal.Name("SM_Shear_Placeholder")] = shear
figs[unreal.Name("SM_Clown")] = visual(*clown, 185.0, stutter=0.45, stare=True, freeze=True, idle_rate=0.7)

# The night nurse (Ward C).
figs[unreal.Name("SM_Nurse")] = visual(
    f"{NU}/Meshes/ZombieFemale_NurseOutfit", [], f"{NU}/Animations/ANMS_ZombieFemaleIdle05",
    f"{NU}/Animations/ANMS_ZombieFemaleWalk01Forward", None, 168.0, stutter=0.5, stare=True, freeze=True, idle_rate=0.8)

da.set_editor_property("figures", figs)
EAL.save_loaded_asset(da, only_if_is_dirty=False)
for k in ("SM_Stiltwalker_Placeholder", "SM_Shear_Placeholder", "SM_Clown", "SM_Nurse"):
    v = figs[unreal.Name(k)]
    unreal.log(f"KAMRA_CREATURES: {k} -> {v.get_editor_property('skeletal_mesh').get_name()} scale {v.get_editor_property('offset').scale3d.z:.2f}")
unreal.log("KAMRA_CREATURES: RESULT ok")
