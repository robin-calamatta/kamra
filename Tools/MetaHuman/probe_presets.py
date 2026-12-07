"""KAMRA - list Epic's MetaHuman Creator presets with their body measurements (read-only).

Run headless with the editor closed:
  UnrealEditor-Cmd.exe "D:/Unreal Engine/Kamra/Kamra.uproject" -run=pythonscript
      -script="D:/Unreal Engine/Kamra/Tools/MetaHuman/probe_presets.py" -unattended -nopause -log
"""

import unreal

PRESETS = "/MetaHumanCharacter/Optional/Presets"
KEYS = ("height", "masculine/feminine", "muscularity", "fat", "chest", "waist", "hip")

reg = unreal.AssetRegistryHelpers.get_asset_registry()
reg.scan_paths_synchronous([PRESETS], True)
mh = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
for a in sorted(reg.get_assets_by_path(PRESETS, recursive=True), key=lambda a: str(a.asset_name)):
    if str(a.asset_class_path.asset_name) != "MetaHumanCharacter":
        continue
    ch = unreal.load_asset(str(a.package_name))
    if not mh.try_add_object_to_edit(ch):
        unreal.log(f"KAMRA_PRESET: {a.asset_name}: could not open")
        continue
    try:
        cons = {str(c.name).lower(): c for c in mh.get_body_constraints(ch)}
        parts = []
        for k in KEYS:
            c = cons.get(k)
            if c:
                parts.append(f"{k}={c.target_measurement:.1f} [{c.min_measurement:.0f}-{c.max_measurement:.0f}]")
        skin = ch.skin_settings.skin
        parts.append(f"skin u={skin.u:.2f} v={skin.v:.2f} face_tex={skin.face_texture_index}")
        unreal.log(f"KAMRA_PRESET: {a.asset_name}: " + ", ".join(parts))
    except Exception as e:
        unreal.log(f"KAMRA_PRESET: {a.asset_name}: {e}")
    finally:
        mh.remove_object_to_edit(ch)
