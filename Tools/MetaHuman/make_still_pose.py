"""KAMRA - the still pose for Agnes (room 313) and anyone else told to stand still: arms hanging at the sides and the
head tilted over to one side, the way a drowned woman might stand in the doorway of a bathroom.

Takes the calmest standing idle we have on the MetaHuman skeleton (the one whose hands hang lowest and closest to the
thighs), duplicates it to /Game/Kamra/Characters/Anims/AS_Kamra_Stand_HeadTilt, and rolls the neck and head over on
every key. Run headless:
  UnrealEditor-Cmd.exe "<project>" -run=pythonscript -script="<project>/Tools/MetaHuman/make_still_pose.py" -unattended -nopause -nullrhi -log
Re-running rebuilds it.
"""
import unreal

EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
OUT = "/Game/Kamra/Characters/Anims"
NAME = "AS_Kamra_Stand_HeadTilt"
CANDIDATES = ["am_Stand_Emotion_Sad_01_MH", "anim_Idle_A_MH", "anim_Idle_B_MH", "am_Stand_Idle_03_LookAround_MH",
              "am_StandDrunk_Idle_01_MH"]
# degrees of roll (towards the right shoulder) and a little nod, shared down the neck
TILT = {"neck_01": (8.0, 4.0), "neck_02": (10.0, 4.0), "head": (14.0, 6.0)}


def log(msg):
    unreal.log_warning(f"KAMRA_STILL: {msg}")


def component_pos(seq, bone, frame):
    """Component-space position of a bone at a frame (composes the local poses up the bone path)."""
    path = list(AL.find_bone_path_to_root(seq, bone))  # bone ... root
    t = unreal.Transform()
    for name in reversed(path):
        local = AL.get_bone_pose_for_frame(seq, name, frame, False)
        t = local.multiply(t) if hasattr(local, "multiply") else unreal.MathLibrary.compose_transforms(local, t)
    return t.translation


def hands_score(seq):
    """Lower is better: hands low (near the thighs) and close to the body's sides, and little movement."""
    frames = max(1, AL.get_num_frames(seq))
    score = 0.0
    for f in (0, frames // 2):
        pelvis = component_pos(seq, "pelvis", f)
        for side in ("l", "r"):
            hand = component_pos(seq, f"hand_{side}", f)
            thigh = component_pos(seq, f"thigh_{side}", f)
            up = hand.z - (pelvis.z - 15.0)            # hands should hang a hand's length below the hips
            out = abs(hand.y - thigh.y) + abs(hand.x - thigh.x)  # beside the thighs, not in front or reaching
            score += max(0.0, up) * 2.0 + out * 0.5
    return score


def main():
    best, best_score = None, None
    for c in CANDIDATES:
        path = f"{OUT}/{c}"
        if not EAL.does_asset_exist(path):
            continue
        seq = unreal.load_asset(path)
        try:
            s = hands_score(seq)
        except Exception as e:
            log(f"{c}: could not measure ({e})")
            continue
        log(f"{c}: hands score {s:.1f}")
        if best_score is None or s < best_score:
            best, best_score = path, s
    if not best:
        log("no candidate idle found")
        return
    log(f"base: {best}")
    target = f"{OUT}/{NAME}"
    if EAL.does_asset_exist(target):
        EAL.delete_asset(target)
    seq = EAL.duplicate_asset(best, target)
    controller = seq.get_editor_property("controller")
    frames = AL.get_num_frames(seq)
    controller.open_bracket(unreal.Text("Kamra head tilt"), True)
    for bone, (roll, pitch) in TILT.items():
        pos, rot, scl = [], [], []
        for f in range(frames + 1):
            local = AL.get_bone_pose_for_frame(seq, bone, min(f, frames), False)
            q = local.rotation
            extra = unreal.Rotator(roll=roll, pitch=pitch, yaw=0.0).quaternion()
            pos.append(local.translation)
            rot.append(q * extra if hasattr(q, "__mul__") else unreal.MathLibrary.multiply_quat_quat(q, extra))
            scl.append(local.scale3d)
        ok = controller.set_bone_track_keys(bone, pos, rot, scl, True)
        log(f"{bone}: {len(rot)} keys, ok={ok}")
    controller.close_bracket(True)
    EAL.save_loaded_asset(seq, only_if_is_dirty=False)
    log(f"saved {target} ({frames} frames)")


main()
