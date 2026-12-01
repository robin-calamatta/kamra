# Changelog

## Unreleased

### Milestone 1 — Repository and project baseline
- Initialised the Git repository on `main` with Git LFS hooks.
- `.gitignore`: stopped ignoring `*.obj`, so OBJ models can be committed. Compiled objects stay excluded because `Intermediate/` is ignored.
- `.gitattributes`: added Git LFS rules for icons, BMP/TIFF, fonts, FLAC/AIFF and MOV.
- Installed the MCP for Blender add-on (`uvx mcp-for-blender install-addon`) to Blender 5.3's user add-ons folder, with Robin's approval.
- Added README, CHANGELOG, Docs/DECISIONS, ASSET_INVENTORY and ASSET_LICENSES.

### Asset integration (feature/asset-integration)
- `KamraImportAssets` commandlet: imports the generated SFX (looping flags from `_Loop` names), textures and FBX meshes (UCX collision, generated lightmap UVs) into `/Game/Kamra`, and builds `M_Kamra_Surface` (world-projected texture, colour, roughness, metallic, emissive) with one `MI_*` per placeholder slot, assigned to meshes by slot name.
- `UKamraFootstepComponent` on the player: random carpet footstep per stride, never the same variation twice, ±3% pitch.
- Dev map dressed with the kit: framed walnut doors with open/close/locked sounds, reception desk, key rack, bell and phone, marble columns, chandelier, armchairs, luggage cart, sconces with their lights, beds, nightstand, wardrobe, nursery cot, toy shelf and toys, brass room plaques, empty corridor frames. Walls use the wallpaper, floors the carpet and marble.
- Pickups use the real key, picture frame and music box (the noisemaker is now a music box) and play the pickup sound.
- Ambience: lobby and corridor room tone, wind gusts by the entrance, and scratching inside the Room 312 wall.
- ASSET_INVENTORY and ASSET_LICENSES list all 73 original generated assets.
- Tests: `Kamra.Audio.Footsteps.*`, `Kamra.Assets.SliceSetImported`.

### Milestone 2 — Core interaction (feature/core-interaction)
- `IInteractable` interface and `UKamraInteractionComponent` (sphere trace from the camera, focus events, `TryInteract`).
- `AKamraDoor`: hinged swing that opens away from the player, lock with a key item tag, optional key consumption, sounds, events.
- `AKamraPickup` and `UKamraInventoryComponent` with `FKamraInventoryItem`; `UKamraItemData` data asset for designer-tuned items.
- Native gameplay tags `Item.Key.Room312`, `Item.Evidence.Photograph1974`, `Item.Tool.Noisemaker`.
- `AKamraHUD` canvas HUD: focus dot, `[E]`/`[X]` prompt that follows the last input device, timed messages, inventory list (Tab / d-pad up).
- Interact (E / gamepad face-left) and Inventory actions bound in `AKamraCharacter`, with runtime defaults when no input assets are assigned.
- Checkpoint foundation: `UKamraSaveGame`, `UKamraCheckpointSubsystem` (player transform, inventory, door states, taken pickups), `AKamraCheckpointTrigger`, console commands `KamraSave` / `KamraLoad`.
- `KamraBuildDevMap` commandlet generates `/Game/Kamra/Maps/L_Dev_Interaction` (greybox lobby, corridor, rooms 310–312, key, 1974 photograph, bottle, checkpoint) and palette materials.
- Automation tests under `Kamra.*` for interaction, inventory, pickups, doors and save.

### Template cleanup (feature/remove-shooter)
- Removed the Shooter variant (source, `Lvl_Shooter`, weapons content, and its external actors/objects) and its include paths in `Kamra.Build.cs`. The brief rules out shooter combat.

### Milestone 0 — Environment audit (30 Nov 2026)
- Verified UE 5.8.4 at `D:\UE_5.8\`, VS 2026 with MSVC 14.52, Git/LFS/gh, disk space, and the Unreal MCP server on 127.0.0.1:8000.
- The project was created from the First Person C++ template and builds.
