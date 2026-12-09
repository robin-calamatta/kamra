"""KAMRA - three faces for the hotel's people: content, scared, scary.

Curve-only AnimSequences on the MetaHuman face skeleton, holding a set of facial-control curves
(CTRL_expressions_*). The face's post-process RigLogic turns them into the expression. They are played in the face
anim instance's DefaultSlot by UKamraFigureVisualsSubsystem, so the head still follows the body. A slow drift on
every curve keeps them alive. Output: /Game/Kamra/Characters/Anims/AS_Kamra_Face_{Content,Scared,Scary}.

  UnrealEditor-Cmd.exe "<project>" -run=pythonscript -script="<project>/Tools/MetaHuman/make_face_moods.py" -unattended -nopause -nullrhi -log
"""
import math
import unreal

EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
OUT = "/Game/Kamra/Characters/Anims"
SKELETON = "/Game/Kamra/Characters/MetaHumans/Built/Common/Face/Face_Archetype_Skeleton"
SECONDS = 4.0


def both(name, value):
    return {f"CTRL_expressions_{name}L": value, f"CTRL_expressions_{name}R": value}


MOODS = {
    # a small, private smile: corners up, cheeks lifted, eyes softened
    "Content": {**both("mouthCornerPull", 0.38), **both("mouthCheekRaise", 0.25), **both("eyeSquintInner", 0.18),
                **both("browRaiseOuter", 0.08)},
    # brows up and pinched together, eyes wide, mouth pulled back and a little open
    "Scared": {**both("browRaiseIn", 0.85), **both("browRaiseOuter", 0.45), **both("browLateral", 0.4),
               **both("eyeWiden", 0.75), **both("mouthStretch", 0.55), **both("mouthLowerLipDepress", 0.3),
               "CTRL_expressions_jawOpen": 0.22, **both("neckStretch", 0.4)},
    # too wide a smile under a hard brow, eyes staring, upper lip lifted
    "Scary": {**both("browDown", 0.75), **both("browLateral", 0.35), **both("eyeWiden", 0.9),
              **both("mouthCornerPull", 0.75), **both("mouthStretch", 0.35), **both("mouthUpperLipRaise", 0.45),
              **both("noseWrinkle", 0.35), "CTRL_expressions_jawOpen": 0.12},
    # the figures (Tools/MetaHuman/make_figure_cast.py): dead, wrong faces, one picked per figure and per comeback
    # in pain that never stopped: brows knotted up, mouth dragged down and open, neck straining
    "Agony": {**both("browRaiseIn", 1.0), **both("browLateral", 0.6), **both("eyeWiden", 0.5), **both("mouthStretch", 0.9),
              **both("mouthCornerDepress", 0.8), "CTRL_expressions_jawOpen": 0.55, **both("neckStretch", 0.8)},
    # teeth bared in far too wide a smile, eyes stretched open
    "Grin": {**both("mouthCornerPull", 1.0), **both("mouthStretch", 0.7), **both("mouthUpperLipRaise", 0.7),
             **both("mouthLowerLipDepress", 0.6), **both("eyeWiden", 1.0), **both("browRaiseOuter", 0.6),
             "CTRL_expressions_jawOpen": 0.08},
    # dead and slack, lopsided: jaw hanging, one lid half down, one corner of the mouth fallen
    "Slack": {"CTRL_expressions_jawOpen": 0.45, "CTRL_expressions_eyeBlinkL": 0.55, "CTRL_expressions_eyeWidenR": 0.6,
              "CTRL_expressions_mouthCornerDepressL": 0.7, "CTRL_expressions_browDownL": 0.4},
    # a silent scream
    "Scream": {"CTRL_expressions_jawOpen": 0.95, **both("mouthStretch", 1.0), **both("eyeWiden", 1.0), **both("browRaiseIn", 0.9),
               **both("browRaiseOuter", 0.9), **both("neckStretch", 1.0), **both("mouthLowerLipDepress", 0.8)},
    # a hard, hungry stare
    "Glare": {**both("browDown", 1.0), **both("eyeSquintInner", 0.6), **both("eyeWiden", 0.4), **both("noseWrinkle", 0.6),
              **both("mouthUpperLipRaise", 0.6), "CTRL_expressions_jawOpen": 0.05},
}


def log(msg):
    unreal.log_warning(f"KAMRA_FACE: {msg}")


def make(mood, curves, skeleton):
    name = f"AS_Kamra_Face_{mood}"
    path = f"{OUT}/{name}"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    factory = unreal.AnimSequenceFactory()
    factory.set_editor_property("target_skeleton", skeleton)
    seq = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, OUT, unreal.AnimSequence, factory)
    controller = seq.get_editor_property("controller")
    controller.set_frame_rate(unreal.FrameRate(30, 1), True)
    controller.set_number_of_frames(unreal.FrameNumber(int(SECONDS * 30)), True)
    times = [i * 0.5 for i in range(int(SECONDS / 0.5) + 1)]
    for i, (curve, value) in enumerate(curves.items()):
        AL.add_curve(seq, curve, unreal.RawCurveTrackTypes.RCT_FLOAT, False)
        # a slow drift (and back) so the face is never quite still; same at both ends so it loops
        values = [max(0.0, min(1.0, value * (1.0 + 0.12 * math.sin(2 * math.pi * t / SECONDS + i)))) for t in times]
        values[-1] = values[0]
        AL.add_float_curve_keys(seq, curve, times, values)
    EAL.save_loaded_asset(seq, only_if_is_dirty=False)
    log(f"saved {path}: {len(curves)} curves")


def main():
    skeleton = unreal.load_asset(SKELETON)
    if not skeleton:
        log(f"no face skeleton at {SKELETON}")
        return
    names = set(str(n) for n in skeleton.get_editor_property("curve_meta_data").keys()) if hasattr(skeleton, "curve_meta_data") else set()
    for mood, curves in MOODS.items():
        if names:
            missing = [c for c in curves if c not in names]
            if missing:
                log(f"{mood}: curves not on the skeleton: {missing}")
        make(mood, curves, skeleton)


main()
