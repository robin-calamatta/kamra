"""KAMRA - the figures, reworked (Robin, 9 Dec 2026): calm walks with the arms at the sides, chases with the arms
reaching out, nobody seen twice, dead faces, a voice each. Idempotent; run headless AFTER the editor target is built
(it writes the FKamraFigureVisual fields ChasePose, StalkPose, IdleVariants, bAnonymous, CastPreference, Voice, Faces):

  UnrealEditor-Cmd.exe "<project>" -run=pythonscript -script="<project>/Tools/MetaHuman/make_figure_cast.py" -unattended -nopause -nullrhi -log

1. Authors loops in /Game/Kamra/Characters/Anims from animations already in the project (nothing bought or downloaded):
   - AS_Kamra_Stalk_Reach (MetaHuman): the neutral MetaHuman walk, both arms raised and reaching forward, swaying.
   - AS_Kamra_Chase_Reach (MetaHuman): the hunched run (anim_Run_A_MH), both arms reaching forward.
   - AS_Kamra_Stand_Calm_Tilt (MetaHuman): the neutral standing idle, arms at the sides, head over on one side.
   - AS_Kamra_Nurse_Walk_Calm / _Chase_Reach (the Fab nurse): her walk with the arms down / reaching, root drift removed.
   - AS_Kamra_Clown_Walk_Calm / _Chase_Reach (the Fab clown, also the Shear): its walk with the arms down; its run reaching.
   The arms are swung in component space: each upper arm and forearm is turned (shortest arc, twist kept) until it
   points the wanted way, so the rest of the body keeps its own motion.
2. Rebuilds DA_FigureVisuals: Cast_* entries (bodies anonymous figures wear), and every role's loops and traits.
3. Imports the figure voices (SourceAssets/Generated/Audio/VO_KamraFigure_*.wav, from Tools/Voice/make_voices.py
   --ns=KamraFigure) into /Game/Kamra/Audio/SFX.
"""
import math
import os
import unreal

EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
OUT = "/Game/Kamra/Characters/Anims"
DA = "/Game/Kamra/Characters/DA_FigureVisuals"
BUILT = "/Game/Kamra/Characters/MetaHumans/Built"
LOCO = "/MetaHumanCharacter/Optional/Animation/UEFNAnimPreset/Locomotion"
MH_WALK = f"{LOCO}/AS_MH_Neutral_Walk_Loop_F"
MH_IDLE = f"{LOCO}/AS_MH_Neutral_Stand_Idle_Loop"
MH_RUN = f"{OUT}/anim_Run_A_MH"
NURSE = "/Game/ZombieFemale/Asset"
CLOWN = "/Game/clown_monster"


def log(msg):
    unreal.log_warning(f"KAMRA_CAST: {msg}")


# ---------------------------------------------------------------- quaternion maths (x, y, z, w), plain Python
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qrot(q, v):
    p = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return (p[0], p[1], p[2])


def norm(v):
    n = math.sqrt(sum(c * c for c in v)) or 1.0
    return (v[0] / n, v[1] / n, v[2] / n)


def qbetween(u, v):
    u, v = norm(u), norm(v)
    d = u[0] * v[0] + u[1] * v[1] + u[2] * v[2]
    if d < -0.9999:
        axis = norm((0.0, -u[2], u[1]) if abs(u[0]) < 0.9 else (-u[2], 0.0, u[0]))
        return (axis[0], axis[1], axis[2], 0.0)
    c = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    q = (c[0], c[1], c[2], 1.0 + d)
    n = math.sqrt(sum(x * x for x in q))
    return tuple(x / n for x in q)


def q_of(t):
    r = t.rotation
    return (r.x, r.y, r.z, r.w)


def v_of(t):
    p = t.translation
    return (p.x, p.y, p.z)


# ---------------------------------------------------------------- arm authoring
def component_rotation(seq, bone, frame, overrides):
    """Component-space rotation of a bone (overrides: bone -> local quat for this frame)."""
    path = list(AL.find_bone_path_to_root(seq, bone))
    q = (0.0, 0.0, 0.0, 1.0)
    for name in reversed([str(p) for p in path]):
        local = overrides.get(name) or q_of(AL.get_bone_pose_for_frame(seq, name, frame, False))
        q = qmul(q, local)
    return q


def aim(seq, bone, child, frame, target_fn, overrides):
    """Turn `bone` (shortest arc, in component space) so the direction to `child` follows target_fn(current dir)."""
    path =[str(p) for p in AL.find_bone_path_to_root(seq, bone)]
    parent = path[1] if len(path) > 1 else None
    parent_q = component_rotation(seq, parent, frame, overrides) if parent else (0.0, 0.0, 0.0, 1.0)
    local = q_of(AL.get_bone_pose_for_frame(seq, bone, frame, False))
    current = qmul(parent_q, local)
    axis_local = norm(v_of(AL.get_bone_pose_for_frame(seq, child, frame, False)))
    d_now = qrot(current, axis_local)
    d_want = norm(target_fn(d_now))
    turned = qmul(qbetween(d_now, d_want), current)
    overrides[bone] = qmul(qinv(parent_q), turned)


def reach_target(side, phase, frame, frames, cycles, lift, spread):
    """Arms out in front at chest height, a slow sway (whole cycles per loop, so it loops)."""
    t = 2.0 * math.pi * cycles * frame / max(1, frames)
    sway = 0.07 * math.sin(t + phase)
    return lambda d: (side * spread + 0.03 * math.cos(t + phase), 1.0, lift + sway)


def down_target(side, keep):
    """Arms hanging at the sides: mostly straight down, keeping a little of the walk's own swing."""
    def f(d):
        down = norm((side * 0.1, 0.0, -1.0))
        return (down[0] * (1 - keep) + d[0] * keep, down[1] * (1 - keep) + d[1] * keep, down[2] * (1 - keep) + d[2] * keep)
    return f


ARM_BONES = {"l": ("upperarm_l", "lowerarm_l", "hand_l", 1.0), "r": ("upperarm_r", "lowerarm_r", "hand_r", -1.0)}


def remove_drift(seq, frames, controller):
    """A walk that moves its root forward each loop would slide and snap back on a figure moved by the game."""
    bones = [str(b) for b in AL.get_animation_track_names(seq)]
    for bone in ("root", "pelvis"):
        if bone not in bones:
            continue
        a = v_of(AL.get_bone_pose_for_frame(seq, bone, 0, False))
        b = v_of(AL.get_bone_pose_for_frame(seq, bone, frames, False))
        dx, dy = b[0] - a[0], b[1] - a[1]
        if math.hypot(dx, dy) < 15.0:
            continue
        pos, rot, scl = [], [], []
        for f in range(frames + 1):
            t = AL.get_bone_pose_for_frame(seq, bone, f, False)
            k = f / max(1, frames)
            p = t.translation
            pos.append(unreal.Vector(p.x - dx * k, p.y - dy * k, p.z))
            rot.append(t.rotation)
            scl.append(t.scale3d)
        controller.set_bone_track_keys(bone, pos, rot, scl, True)
        log(f"{seq.get_name()}: removed {math.hypot(dx, dy):.0f} cm of drift from {bone}")
        return


def author(source, name, mode, *, cycles=1, lift=0.18, spread=0.22, keep=0.3, drift=False):
    src = unreal.load_asset(source)  # plugin content is not always in the registry yet: load it, then copy it
    if not src:
        log(f"{name}: source {source} missing; skipped")
        return None
    target = f"{OUT}/{name}"
    if EAL.does_asset_exist(target):
        EAL.delete_asset(target)
    seq = EAL.duplicate_loaded_asset(src, target)
    bones = [str(b) for b in AL.get_animation_track_names(seq)]
    if not all(b in bones for side in ARM_BONES.values() for b in side[:3]):
        log(f"{name}: arm bones not found in {bones[:12]}...; skipped")
        EAL.delete_asset(target)
        return None
    frames = AL.get_num_frames(seq)
    controller = seq.get_editor_property("controller")
    controller.open_bracket(unreal.Text("Kamra arms"), True)
    if drift:
        remove_drift(seq, frames, controller)
    keys = {b: ([], [], []) for side in ARM_BONES.values() for b in side[:2]}
    for f in range(frames + 1):
        fr = min(f, frames)
        overrides = {}
        for key, (upper, lower, hand, side) in ARM_BONES.items():
            if mode == "reach":
                phase = 0.0 if key == "l" else math.pi * 0.7
                aim(seq, upper, lower, fr, reach_target(side, phase, f, frames, cycles, lift, spread), overrides)
                aim(seq, lower, hand, fr, reach_target(side, phase + 0.4, f, frames, cycles, lift + 0.08, spread * 0.4), overrides)
            else:
                aim(seq, upper, lower, fr, down_target(side, keep), overrides)
                aim(seq, lower, hand, fr, lambda d, s=side: (s * 0.05 + d[0] * 0.2, 0.12 + d[1] * 0.2, -1.0), overrides)
        for bone in keys:
            t = AL.get_bone_pose_for_frame(seq, bone, fr, False)
            q = overrides[bone]
            keys[bone][0].append(t.translation)
            keys[bone][1].append(unreal.Quat(q[0], q[1], q[2], q[3]))
            keys[bone][2].append(t.scale3d)
    for bone, (pos, rot, scl) in keys.items():
        controller.set_bone_track_keys(bone, pos, rot, scl, True)
    controller.close_bracket(True)
    EAL.save_loaded_asset(seq, only_if_is_dirty=False)
    # Check: where are the hands now, against the head and pelvis?
    try:
        def comp(bone, fr):
            path = [str(p) for p in AL.find_bone_path_to_root(seq, bone)]
            t = unreal.Transform()
            for n in reversed(path):
                t = AL.get_bone_pose_for_frame(seq, n, fr, False).multiply(t)
            return t.translation
        mid = frames // 2
        hl, pe, hd = comp("hand_l", mid), comp("pelvis", mid), comp("head", mid)
        log(f"{name}: {frames} frames; mid hand_l ({hl.x:.0f},{hl.y:.0f},{hl.z:.0f}) pelvis z {pe.z:.0f} head ({hd.y:.0f},{hd.z:.0f})")
    except Exception as e:
        log(f"{name}: check failed {e}")
    return seq


TILT = {"neck_01": (8.0, 4.0), "neck_02": (10.0, 4.0), "head": (14.0, 6.0)}


def author_tilt(source, name):
    target = f"{OUT}/{name}"
    if EAL.does_asset_exist(target):
        EAL.delete_asset(target)
    seq = EAL.duplicate_loaded_asset(unreal.load_asset(source), target)
    controller = seq.get_editor_property("controller")
    frames = AL.get_num_frames(seq)
    controller.open_bracket(unreal.Text("Kamra head tilt"), True)
    for bone, (roll, pitch) in TILT.items():
        pos, rot, scl = [], [], []
        extra = unreal.Rotator(roll=roll, pitch=pitch, yaw=0.0).quaternion()
        for f in range(frames + 1):
            local = AL.get_bone_pose_for_frame(seq, bone, min(f, frames), False)
            pos.append(local.translation)
            rot.append(local.rotation * extra)
            scl.append(local.scale3d)
        controller.set_bone_track_keys(bone, pos, rot, scl, True)
    controller.close_bracket(True)
    EAL.save_loaded_asset(seq, only_if_is_dirty=False)
    log(f"{name}: {frames} frames")
    return seq


def load(path):
    return unreal.load_asset(path) if path else None


# ---------------------------------------------------------------- 1. loops
author(MH_WALK, "AS_Kamra_Stalk_Reach", "reach", cycles=1, lift=0.16)
author(MH_RUN, "AS_Kamra_Chase_Reach", "reach", cycles=2, lift=0.04, spread=0.26)  # a hunched run: arms level
author_tilt(MH_IDLE, "AS_Kamra_Stand_Calm_Tilt")
author(f"{NURSE}/Animations/ANMS_ZombieFemaleWalk01Forward", "AS_Kamra_Nurse_Walk_Calm", "down", drift=True)
author(f"{NURSE}/Animations/ANMS_ZombieFemaleWalk01Forward", "AS_Kamra_Nurse_Chase_Reach", "reach", cycles=1, drift=True)
author(f"{CLOWN}/demo/animation/anim_Walk_2", "AS_Kamra_Clown_Walk_Calm", "down", keep=0.35)
author(f"{CLOWN}/demo/animation/anim_run_2", "AS_Kamra_Clown_Chase_Reach", "reach", cycles=1, lift=0.2)

A = lambda n: load(f"{OUT}/{n}")
walk, idle, tilt = load(MH_WALK), load(MH_IDLE), A("AS_Kamra_Stand_Calm_Tilt")
stalk, chase = A("AS_Kamra_Stalk_Reach"), A("AS_Kamra_Chase_Reach")
crawl = A("anim_Belly_Crawling_B_MH")
nurse_walk, nurse_chase = A("AS_Kamra_Nurse_Walk_Calm"), A("AS_Kamra_Nurse_Chase_Reach")
clown_walk, clown_chase = A("AS_Kamra_Clown_Walk_Calm"), A("AS_Kamra_Clown_Chase_Reach")
SCARY_FACES = ["Scary", "Agony", "Grin", "Slack", "Scream", "Glare"]

# ---------------------------------------------------------------- 2. the data asset
da = unreal.load_asset(DA)
figs = da.get_editor_property("figures")
N = unreal.Name


def mh_loops(v, *, reach=True, idles=True):
    v.set_editor_property("pose", idle)
    v.set_editor_property("walk_pose", walk)
    v.set_editor_property("walk_loop_speed", 140.0)
    v.set_editor_property("idle_variants", [tilt] if (idles and tilt) else [])
    v.set_editor_property("stalk_pose", stalk if reach else None)
    v.set_editor_property("chase_pose", chase if reach else None)
    v.set_editor_property("run_pose", chase if reach else None)
    v.set_editor_property("run_loop_speed", 380.0)


# Cast: the bodies anonymous figures wear. Named people (Attendant, Waitress/Choir, Charlotte, the residents, Daniel and
# his double, the Groundskeeper) are not in it, so they are never seen as someone else.
CAST = {  # key: (MetaHuman folder, voice)
    "Cast_Porter": ("MH_Bellman", "Porter"),
    "Cast_Dancer": ("MH_HollowGuestA", "Dancer"),
    "Cast_Partygoer": ("MH_HollowGuestB", "Partygoer"),
    "Cast_Bather": ("MH_BathGhost", "Bather"),
    "Cast_Drowned": ("MH_Drowned", "Drowned"),
    "Cast_Butcher": ("MH_Shear", "Butcher"),
    "Cast_Tall": ("MH_Stiltwalker", "Tall"),
}
cast_keys = []
for key, (folder, voice) in CAST.items():
    cls = unreal.EditorAssetLibrary.load_blueprint_class(f"{BUILT}/{folder}/BP_{folder}") if EAL.does_asset_exist(f"{BUILT}/{folder}/BP_{folder}") else None
    if not cls:
        log(f"{key}: no blueprint in {folder}; left out")
        continue
    v = unreal.KamraFigureVisual()
    v.set_editor_property("actor_class", cls)
    v.set_editor_property("offset", unreal.Transform([0, 0, 0], unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0), [1, 1, 1]))
    v.set_editor_property("ignore_placeholder_scale", True)
    mh_loops(v)
    v.set_editor_property("crawl_pose", crawl)
    v.set_editor_property("voice", N(voice))
    v.set_editor_property("faces", [N(f) for f in SCARY_FACES])
    figs[N(key)] = v
    cast_keys.append(key)

# The night nurse (Fab): her own body, so she is one more face in the cast.
if load(f"{NURSE}/Meshes/ZombieFemale_NurseOutfit"):
    old = figs[N("SM_Nurse")] if N("SM_Nurse") in figs else None
    v = unreal.KamraFigureVisual()
    v.set_editor_property("skeletal_mesh", load(f"{NURSE}/Meshes/ZombieFemale_NurseOutfit"))
    v.set_editor_property("offset", old.get_editor_property("offset") if old else unreal.Transform())
    v.set_editor_property("ignore_placeholder_scale", True)
    v.set_editor_property("pose", load(f"{NURSE}/Animations/ANMS_ZombieFemaleIdle05"))
    v.set_editor_property("walk_pose", nurse_walk or load(f"{NURSE}/Animations/ANMS_ZombieFemaleWalk01Forward"))
    v.set_editor_property("stalk_pose", nurse_chase)
    v.set_editor_property("chase_pose", nurse_chase)
    v.set_editor_property("run_pose", nurse_chase)
    v.set_editor_property("run_loop_speed", 240.0)   # a lurching walk, played fast
    v.set_editor_property("voice", N("Nurse"))
    figs[N("Cast_Nurse")] = v
    cast_keys.append("Cast_Nurse")
da.set_editor_property("cast", [N(k) for k in cast_keys])

# Roles: what each placeholder does. Anonymous ones draw a body from the cast.
ANON = {
    "SM_HollowGuest_A": [], "SM_HollowGuest_A_Raised": [], "SM_HollowGuest_B": [], "SM_HollowGuest_B_Raised": [],
    "SM_Bellman": [],
    "SM_BathGhost": ["Cast_Bather", "Cast_Drowned"], "SM_BathGhost_Raised": ["Cast_Bather", "Cast_Drowned"],
    "SM_BathGhost_B": ["Cast_Drowned", "Cast_Bather"], "SM_BathGhost_B_Raised": ["Cast_Drowned", "Cast_Bather"],
    "SM_Drowned": ["Cast_Drowned", "Cast_Bather"], "SM_Crawler": ["Cast_Drowned"],
    "SM_Nurse": ["Cast_Nurse"],
}
QUIET = ("SM_Res_", "SM_Daniel_Head")   # the residents talk to you: they never reach for you
for k in list(figs.keys()):
    key = str(k)
    if key.startswith("Cast_"):
        continue
    v = figs[k]
    mh = v.get_editor_property("actor_class") is not None
    if key in ANON:
        v.set_editor_property("anonymous", True)
        v.set_editor_property("cast_preference", [N(c) for c in ANON[key] if c in cast_keys])
    else:
        v.set_editor_property("anonymous", False)
    # Calm: nobody limps, sways drunk or shambles any more; nobody stutters or drops to crawl unless it is a crawler.
    v.set_editor_property("stutter_chance", 0.0)
    if key != "SM_Crawler":
        v.set_editor_property("crawl_chance", 0.0)
    if mh:
        mh_loops(v, reach=not key.startswith(QUIET), idles=not key.startswith(QUIET))
        if key == "SM_Crawler":
            v.set_editor_property("pose", A("anim_Laying_Idle_A_MH"))
            v.set_editor_property("crawl_pose", crawl)
            v.set_editor_property("idle_variants", [])
    elif key in ("SM_Clown", "SM_Shear_Placeholder") and clown_walk:
        v.set_editor_property("walk_pose", clown_walk)
        v.set_editor_property("chase_pose", clown_chase)
        v.set_editor_property("stalk_pose", clown_chase)
        if key == "SM_Clown":
            v.set_editor_property("voice", N("Clown"))
    if key in ANON or key in ("SM_Waitress", "SM_Waitress_Raised", "SM_Choir", "SM_Familiar", "SM_Familiar_Raised", "SM_Groundskeeper"):
        v.set_editor_property("faces", [N(f) for f in SCARY_FACES])
    figs[k] = v
    log(f"role {key}: anonymous={key in ANON} walk={v.get_editor_property('walk_pose').get_name() if v.get_editor_property('walk_pose') else None} "
        f"chase={v.get_editor_property('chase_pose').get_name() if v.get_editor_property('chase_pose') else None}")
da.set_editor_property("figures", figs)
EAL.save_loaded_asset(da, only_if_is_dirty=False)
log(f"data saved: {len(figs)} entries, cast {cast_keys}")

# ---------------------------------------------------------------- 3. voices
src = os.path.join(unreal.Paths.project_dir(), "SourceAssets", "Generated", "Audio")
tasks = []
for f in sorted(os.listdir(src)):
    if not (f.startswith("VO_KamraFigure_") and f.lower().endswith(".wav")):
        continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(src, f)
    t.destination_path = "/Game/Kamra/Audio/SFX"
    t.destination_name = f[:-4]
    t.replace_existing = True
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
log(f"voices imported: {sum(1 for t in tasks if list(t.imported_object_paths))} / {len(tasks)}")
log("RESULT ok")
