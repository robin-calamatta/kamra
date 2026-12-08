"""KAMRA - retarget the free mannequin animations Robin added (Zombie Animation Pack, MC Sample) onto the MetaHumans,
so figures can shamble, limp, sway, crawl on their bellies and lie twitching with real animations.

Builds RTG_Mannequin_To_MetaHuman (source: the UE5 mannequin IK rig shipped with the nurse pack; target: the engine's
MetaHuman IK rig), then duplicates and retargets the chosen animations into /Game/Kamra/Characters/Anims.
Run headless; idempotent (existing outputs are kept).
"""
import unreal

EAL = unreal.EditorAssetLibrary
OUT = "/Game/Kamra/Characters/Anims"
RTG = f"{OUT}/RTG_Mannequin_To_MetaHuman"
SRC_RIG = "/Game/ZombieFemale/Demo/Characters/Mannequins/Rigs/IK_Mannequin"
TGT_RIG = "/MetaHumanCharacter/Animation/Retargeting/IK_MH_IKRig"
TARGET_MESH = "/Game/Kamra/Characters/MetaHumans/Built/MH_Bellman/Body/SKM_MH_Bellman_BodyMesh"

ZA = "/Game/ZombieAnimationPack/Animations/Mannequin_UE5"
MC = "/Game/MC_Sample/Animations"
ANIMS = [
    f"{ZA}/anim_Idle_A", f"{ZA}/anim_Idle_B", f"{ZA}/anim_Walk_A", f"{ZA}/anim_Walk_B", f"{ZA}/anim_Walk_C",
    f"{ZA}/anim_Run_A", f"{ZA}/anim_Belly_Crawling_A", f"{ZA}/anim_Belly_Crawling_B", f"{ZA}/anim_Laying_Idle_A",
    f"{ZA}/anim_Laying_Idle_B",
    f"{MC}/Injured/am_InjuredBelly_Loco_Walk_Fwd_NoRM", f"{MC}/Injured/am_InjuredBelly_Idle_01",
    f"{MC}/Drunk/am_Drunk_Loco_Walk_01_NoRM", f"{MC}/Drunk/am_StandDrunk_Idle_01",
    f"{MC}/Idle/am_Stand_Idle_03_LookAround", f"{MC}/Emotions/am_Stand_Emotion_Sad_01",
    f"{MC}/Piano/am_SitPiano_Play_01",
]


def find_mesh_for(skeleton):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for a in reg.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Engine", "SkeletalMesh")):
        m = a.get_asset()
        if m and m.skeleton == skeleton:
            return m
    return None


def make_retargeter():
    if EAL.does_asset_exist(RTG):
        return unreal.load_asset(RTG)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    rtg = tools.create_asset("RTG_Mannequin_To_MetaHuman", OUT, unreal.IKRetargeter, unreal.IKRetargetFactory())
    c = unreal.IKRetargeterController.get_controller(rtg)
    c.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, unreal.load_asset(SRC_RIG))
    c.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, unreal.load_asset(TGT_RIG))
    for fn in ("add_default_ops", "assign_ik_rig_to_all_ops"):
        if hasattr(c, fn):
            try:
                getattr(c, fn)() if fn == "add_default_ops" else c.assign_ik_rig_to_all_ops(unreal.RetargetSourceOrTarget.TARGET, unreal.load_asset(TGT_RIG))
            except Exception as e:
                unreal.log_warning(f"KAMRA_RETARGET: {fn}: {e}")
    try:
        c.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    except Exception as e:
        unreal.log_warning(f"KAMRA_RETARGET: auto map: {e}")
    EAL.save_loaded_asset(rtg, only_if_is_dirty=False)
    return rtg


rtg = make_retargeter()
target = unreal.load_asset(TARGET_MESH)
unreal.log(f"KAMRA_RETARGET: target skeleton {target.skeleton.get_path_name()}")
groups = {}
for path in ANIMS:
    if not EAL.does_asset_exist(path):
        unreal.log_warning(f"KAMRA_RETARGET: missing {path}")
        continue
    name = path.split("/")[-1]
    if EAL.does_asset_exist(f"{OUT}/{name}_MH"):
        continue
    anim = unreal.load_asset(path)
    groups.setdefault(anim.get_editor_property("skeleton"), []).append(unreal.AssetRegistryHelpers.create_asset_data(anim))
for skel, datas in groups.items():
    src = find_mesh_for(skel)
    if not src:
        unreal.log_warning(f"KAMRA_RETARGET: no mesh for skeleton {skel.get_path_name()}")
        continue
    made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(datas, src, target, rtg, "", "", "", "_MH")
    for d in made:
        a = d.get_asset()
        if isinstance(a, unreal.AnimSequence):
            dest = f"{OUT}/{a.get_name()}"
            if a.get_path_name().split(".")[0] != dest:
                EAL.rename_asset(a.get_path_name().split(".")[0], dest)
    unreal.log(f"KAMRA_RETARGET: {len(datas)} from {src.get_name()}")
for path in ANIMS:
    name = path.split("/")[-1] + "_MH"
    unreal.log(f"KAMRA_RETARGET: {name}: {'ok' if EAL.does_asset_exist(f'{OUT}/{name}') else 'MISSING'}")
EAL.save_directory(OUT)
unreal.log("KAMRA_RETARGET: RESULT done")
