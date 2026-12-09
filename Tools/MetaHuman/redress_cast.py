"""KAMRA - dress the cast in the free period-ish clothes Robin added (replacing MetaHuman's one shirt-and-shorts).

Headless: changes each character's wardrobe selection (Outfits slot), then rebuild them with make_cast.py in build mode
(KAMRA_MH_MODE=build KAMRA_MH_REBUILD=1 KAMRA_MH_ONLY=...), then re-run tune_figures.py and setup_creatures.py.
Colours and stains are applied afterwards to the built clothing materials by tune_figures.py.
"""
import unreal

ROOT = "/Game/Kamra/Characters/MetaHumans"
WARD = "/Game/Kamra/Characters/Wardrobe"

SHIRT = "WI_OA_TshirtTkLngCufSlv"      # long cuffed sleeves, tucked: reads as a dress shirt
SHIRT_PLAIN = "WI_OA_TshirtTkLngSlv"
SHIRT_ROLLED = "WI_OA_TshirtTkPushCufSlv"
SHIRT_34 = "WI_OA_TshirtTk3QSlv"
CREW = "WI_OA_CrewnecktTk"
TURTLE = "WI_SleevelessTurtleneck"
JUMP = "WI_KhaosMDF255"                # the Vernal jumpsuit
TIE = "WI_School_Tie"
JEANS = "WI_OA_Jeans_slm"              # full length
OXF, LOAF, CHEL, FLAT = "WI_OA_Oxfords", "WI_OA_Loafers", "WI_OA_Chelseaboots", "WI_OA_Flats"
PEND = "WI_clothing_XiquJewelry"

OUTFIT = {
    "Attendant": [SHIRT, TIE, JEANS, OXF],
    "Bellman": [SHIRT, TIE, JEANS, OXF],
    "Harrow": [SHIRT, TIE, JEANS, OXF],
    "Waitress": [TURTLE, JEANS, FLAT],
    "HollowGuestA": [SHIRT_PLAIN, TIE, JEANS, LOAF],
    "HollowGuestB": [JUMP, FLAT],
    "Evelyn": [TURTLE, JEANS, FLAT],   # the pendant broke the cloth fit on her body (solver failure, editor crash)
    "Charlotte": [CREW, FLAT],
    "BathGhost": [JUMP],
    "Groundskeeper": [SHIRT_ROLLED, JEANS, CHEL],
    "Arthur": [CREW, JEANS, CHEL],
    "Daniel": [CREW, JEANS, CHEL],
    "Drowned": [SHIRT_34, JEANS],
}


def find_item(prefix):
    best = None
    for path in unreal.EditorAssetLibrary.list_assets(WARD, recursive=True):
        name = path.split(".")[-1]
        if name.lower().startswith(prefix.lower()) and name.startswith("WI_"):
            a = unreal.load_asset(path.split(".")[0])
            if isinstance(a, unreal.MetaHumanWardrobeItem):
                # among variants prefer the full-length / plain one
                score = 0 if ("full" in name.lower() or name.lower() == prefix.lower()) else 1
                if best is None or score < best[0]:
                    best = (score, a)
    return best[1] if best else None


import os
ONLY = [n.strip() for n in os.environ.get("KAMRA_MH_ONLY", "").split(",") if n.strip()]
mh = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
for name, pieces in OUTFIT.items():
    if ONLY and name not in ONLY:
        continue
    ch = unreal.load_asset(f"{ROOT}/MH_{name}")
    if ch is None:
        unreal.log_warning(f"KAMRA_DRESS: {name}: no character")
        continue
    if not mh.try_add_object_to_edit(ch):
        unreal.log_warning(f"KAMRA_DRESS: {name}: could not open")
        continue
    try:
        coll = ch.internal_collection
        inst = coll.default_instance
        before = [(str(d.selection.slot_name), str(d.selection.selected_item)) for d in inst.get_slot_selection_data()]
        added = []
        first = True
        for prefix in pieces:
            item = find_item(prefix)
            if item is None:
                unreal.log_warning(f"KAMRA_DRESS: {name}: no wardrobe item for {prefix}")
                continue
            key = coll.try_add_item_from_wardrobe_item("Outfits", item)
            if first:
                inst.set_single_slot_selection("Outfits", key)   # replaces the old outfit (shirt and shorts)
                first = False
            else:
                inst.try_add_slot_selection(unreal.MetaHumanPipelineSlotSelection(slot_name="Outfits", selected_item=key))
            added.append(item.get_name())
        after = [(str(d.selection.slot_name), str(d.selection.selected_item)) for d in inst.get_slot_selection_data()]
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
        unreal.log(f"KAMRA_DRESS: {name}: {added}; {sum(1 for a in after if a[0] == 'Outfits')} outfit selections")
    finally:
        mh.remove_object_to_edit(ch)
unreal.log("KAMRA_DRESS: RESULT done")
