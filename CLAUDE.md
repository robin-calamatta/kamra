# CLAUDE.md — KAMRA

KAMRA (formerly "The Last Check-In"): original first-person survival-horror game. A late-1960s–1980s luxury mountain hotel trapped in a perpetual blizzard. ("Kamra" = "room".)
Unreal Engine 5.8.4 (C++ base + Blueprints), PC first. Solo developer: Robin.

**The full authoritative brief is `Docs/BRIEF.md`. Read it before any non-trivial task.** If this file and the brief disagree, the brief wins. Tell Robin about the conflict.

## Current phase

- [x] Milestone 0 — Environment audit (read-only). Accepted 30 Nov 2026.
- [ ] Milestone 1 — Repo + project baseline
- [ ] Milestone 2 — Core interaction
- [ ] Milestone 3 — Greybox lobby + corridor
- [ ] Milestone 4 — Art + audio pass
- [ ] Milestone 5 — Room 312 puzzle
- [ ] Milestone 6 — Stiltwalker prototype
- [ ] Milestone 7 — Death/restart + polish (includes the title screen in `Docs/TITLE_SCREEN.md`)

Update the checkboxes as Robin accepts each milestone. Do not start a later milestone early.
Do NOT build multiplayer, procedural generation, VR, or meta-progression before the vertical slice works.

## Machine (verified 30 Nov 2026)

- Windows 11 x64, 16 GB RAM, 10 cores. **Memory is the bottleneck.** The first compile crashed with "paging file is too small", and Robin enlarged the page file. Keep editor sessions, shader compiles, texture sizes (1K/2K) and parallel builds modest. Close other heavy apps before big builds.
- Engine: UE 5.8.4 at `D:\UE_5.8\` (launcher install). Project: `D:\Unreal Engine\Kamra\Kamra.uproject` (note the space in the path; always quote it).
- `EngineAssociation` in the `.uproject` is a GUID, not `"5.8"`. Check during the audit whether the engine is registered as an installed build. Ask before changing it.
- IDE: Visual Studio 2026 Community (`C:\Program Files\Microsoft Visual Studio\18\Community`), MSVC 14.52, which is newer than Epic's preferred 14.50. A warning only; flag it if real compile errors appear. .NET SDK 10.0.404 installed for VS's Unreal integration.
- `.uproject` files open in Visual Studio when double-clicked. Robin opens the editor via the Epic Launcher or `UnrealEditor.exe`.
- Tools: Git + Git LFS, GitHub CLI (`gh`, authenticated), Blender 5.3, uv.
- MCP: Unreal MCP (editor plugin, `http://127.0.0.1:8000/mcp`, only while the editor is open). Blender MCP (`uvx mcp-for-blender`, only while Blender is open with the addon connected; may not be set up yet).

## Template content (First Person, UE 5.8)

The project was created from the First Person C++ template, which includes `Source/Kamra/Variant_Horror/` and `Source/Kamra/Variant_Shooter/` plus matching Content folders.
- `Variant_Horror` may be a useful starting reference. Inspect it before writing new systems.
- `Variant_Shooter` conflicts with the brief (no shooter combat). **Propose** removing it in Milestone 1 and list exactly what would be deleted. Don't delete without Robin's approval.

## Hard safety rules (ask Robin first)

Always ask before:
- deleting or moving files, or overwriting anything you didn't create this session
- changing engine version/association, `.uproject` plugins, or project-wide settings in `Config/*.ini`
- installing plugins, packages, or tools
- accepting licences, signing in, spending money, or acquiring assets (Robin does these himself)
- merging into `main`, pushing to `main`, changing branches on `main`, force-pushing, rewriting history

Standing permission (Robin, 7 Dec 2026): commit and push `feature/*` and `fix/*` branches and open pull requests without asking. Report the commit and push afterwards.

Never:
- claim an asset is downloaded, imported, licensed, or verified without inspecting the actual files or official listing
- use copyrighted film/game material, logos, likenesses, soundalikes, or recognizable set pieces. This is an original IP; nothing from *The Shining* or any other work.
- use Blender MCP's Sketchfab / Hyper3D / Hunyuan3D / AI-generation features, or feed third-party assets into any AI generation or training
- bind the Unreal MCP server to anything other than localhost

## Build & run

```powershell
$UE = "D:\UE_5.8"
$P  = "D:\Unreal Engine\Kamra\Kamra.uproject"

# Regenerate VS project files
& "$UE\Engine\Build\BatchFiles\Build.bat" -projectfiles -project="$P" -game -engine

# Build the editor target. Close the editor first, or use Live Coding (Ctrl+Alt+F11) instead.
& "$UE\Engine\Build\BatchFiles\Build.bat" KamraEditor Win64 Development -Project="$P" -WaitMutex

# Run automation tests headless
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$P" -ExecCmds="Automation RunTests Kamra;Quit" -unattended -nopause -nullrhi -log

# Open the editor
& "$UE\Engine\Binaries\Win64\UnrealEditor.exe" "$P"
```

If the editor is open, prefer Live Coding for C++ changes. A full Build.bat while the editor holds the DLLs will fail.
If a build dies with "paging file is too small" or VirtualAlloc errors, it's memory pressure, not code. Tell Robin and suggest closing apps rather than changing build settings.

## Code conventions

- C++ module: `Kamra`. Unreal type prefixes (`A`, `U`, `F`, `I`, `E`).
- Modular actor/component architecture. Interaction via an `IInteractable` interface + `UInteractionComponent`.
- Enhanced Input only. Every action bindable for keyboard/mouse **and** controller.
- Gameplay Tags for states/categories. Data Assets / Data Tables for anything designers tune.
- Expose tuning to Blueprints (`UPROPERTY(EditAnywhere, BlueprintReadWrite)`). Keep core logic in C++.
- Keep physical world state separable from per-player presentation (future co-op/hallucinations).
- Asset naming: `SM_` static mesh, `SK_` skeletal mesh, `M_` material, `MI_` material instance, `T_` texture, `BP_` blueprint, `WBP_` widget, `SFX_`/`SC_` audio, `DA_` data asset, `DT_` data table, `L_` level/map.

## Asset rules

- Raw downloads and ZIPs go in `SourceAssets/<Source>/<AssetName>/`. Never copy raw FBX/PNG into `Content/`. Import through the editor or Fab integration.
- Every asset gets a row in `ASSET_INVENTORY.md` and `ASSET_LICENSES.md` (source URL, creator, licence, date checked, attribution, modifications).
- Unclear licence → `SourceAssets/_Quarantine/` and ask Robin.
- Recolour, retexture and relight to the brief's palette. No unchanged clashing store art.

## Git workflow

- `main` stays buildable. Work on `feature/<short-name>` branches.
- Small commits. When reporting a commit: give the diff summary and build/test result.
- Binary assets go through Git LFS (see `.gitattributes`). `.gitignore` excludes `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/`, `.vs/`, `*.sln(x)`, raw `SourceAssets` ZIPs and audio.
- Commit `.vsconfig` (it records the VS components the project needs).

## Working style

- Robin operates the Unreal Editor and makes creative calls. You do implementation, organisation, docs and testing.
- Give manual steps as short numbered lists, one task at a time.
- Keep the game playable at every milestone.
- Log decisions in `Docs/DECISIONS.md` and meaningful changes in `CHANGELOG.md`.
