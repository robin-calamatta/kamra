"""KAMRA - (re)import every generated sound: existing assets keep their settings (loop, attenuation); new *_Loop sounds loop.

  UnrealEditor-Cmd.exe "D:/Unreal Engine/Kamra/Kamra.uproject" -run=pythonscript
      -script="D:/Unreal Engine/Kamra/Tools/Audio/reimport_audio.py" -unattended -nopause -nullrhi
"""
import os
import unreal

SRC = os.path.join(unreal.Paths.project_dir(), "SourceAssets", "Generated", "Audio")
DEST = "/Game/Kamra/Audio/SFX"
tasks = []
for f in sorted(os.listdir(SRC)):
    if not f.lower().endswith(".wav") or f.startswith("VO_"):
        continue
    name = f[:-4]
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, f)
    t.destination_path = DEST
    t.destination_name = name
    t.replace_existing = True
    t.replace_existing_settings = False
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
ok = sum(1 for t in tasks if list(t.imported_object_paths))
for t in tasks:
    wave = unreal.load_asset(f"{DEST}/{t.destination_name}")
    if isinstance(wave, unreal.SoundWave) and t.destination_name.endswith("_Loop") and not wave.get_editor_property("looping"):
        wave.set_editor_property("looping", True)   # new loops (existing assets keep their own settings)
        unreal.EditorAssetLibrary.save_loaded_asset(wave, only_if_is_dirty=False)
unreal.log(f"KAMRA_AUDIO: reimported {ok} / {len(tasks)}")
