"""KAMRA - install the free MetaHuman clothing packages (.mhpkg) Robin added from Fab into /Game/Kamra/Characters/Wardrobe.

The Epic Games Launcher downloads MetaHuman-format items to its vault cache instead of the project, so this imports
each package with the MetaHuman package factory (what "Add to project" does in the editor's Fab window).
Already-installed packages are skipped. Licences: see ASSET_LICENSES.md.
"""
import glob
import os
import unreal

VAULT = "C:/ProgramData/Epic/EpicGamesLauncher/VaultCache/FabLibrary"
DEST = "/Game/Kamra/Characters/Wardrobe"
SKIP_DONE = {"oa_tuckedtshirtvariants"}

for path in sorted(glob.glob(f"{VAULT}/*/metahuman/*/*.mhpkg")):
    name = os.path.splitext(os.path.basename(path))[0].lower()
    if name in SKIP_DONE:
        continue
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = DEST
    t.automated = True
    t.replace_existing = True
    t.save = True
    t.factory = unreal.MetaHumanPackageFactory()
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    unreal.log(f"KAMRA_WARDROBE: {name}: {[p.split('.')[-1] for p in t.imported_object_paths]}")
unreal.log("KAMRA_WARDROBE: RESULT done")
