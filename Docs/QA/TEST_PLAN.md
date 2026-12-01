# KAMRA — QA Test Plan (vertical slice)

Owner: Robin (accepts milestones). QA support: Claude Code.
Source of truth: `Docs/BRIEF.md` Sections 5 (vertical slice), 10 (roadmap) and 11 (acceptance). If this plan disagrees with the brief, the brief wins.

Related files:
- Per-milestone acceptance checklists: [`CHECKLISTS/M1.md`](CHECKLISTS/M1.md) … [`CHECKLISTS/M7.md`](CHECKLISTS/M7.md)
- C++ automation test spec: [`AUTOMATION_SPECS.md`](AUTOMATION_SPECS.md)
- Static repo checks: [`Tools/QA/check-repo.ps1`](../../Tools/QA/check-repo.ps1) ([README](../../Tools/QA/README.md))

## 1. Scope

**In scope:** the vertical slice from the brief, Section 5:

- Exterior arrival view and small hotel entrance.
- Lobby / reception with the visual identity in place.
- One corridor with three accessible doors.
- Room 312, "The Nursery": locked door, sounds in the walls, three collectible objects, a second exit that appears, and the 1974 photograph of the player in the lobby.
- One Stiltwalker encounter: stalk, search, chase, escape.
- At least two hiding places and one distraction tool.
- Interaction, inventory, three simple puzzles, evidence collection, death and restart.
- Minimal audio: blizzard exterior, room tone, footsteps, doors, distant knocks, creature movement, one authored scare cue.
- Title screen (`Docs/TITLE_SCREEN.md`), built in Milestone 7.
- Supporting systems: Enhanced Input (KB/M and gamepad), save/checkpoint, accessibility options, packaged PC build.
- Repo hygiene: Git LFS, asset naming, asset provenance and licences.

**Out of scope until the slice is accepted** (brief, Section 6): multiplayer/co-op, procedural expeditions, VR/Quest, meta-progression, any creature other than the Stiltwalker, the horror director beyond authored triggers, New Game Plus, extra modes.

**Never acceptable** (tested as part of every art/audio review): copyrighted film or game material, logos, soundalikes, likenesses, or recognisable set pieces (nothing from *The Shining*). Third-party assets without a licence record.

## 2. Test levels

| # | Level | What | Who runs it | When |
|---|---|---|---|---|
| L0 | **Static checks** | `Tools/QA/check-repo.ps1`: naming, LFS coverage, file sizes, raw files in `Content/`, `SourceAssets/` manifests, Shooter-variant leftovers, milestone checkboxes. No Unreal needed. | Any session, or Robin | Before every commit/PR; in every milestone exit |
| L1 | **C++ automation tests** | UE Automation (`Kamra.*`), headless with `-nullrhi`. Unit-level tests for interaction, inventory, doors, save/checkpoint, later puzzle and AI state logic. Spec: `AUTOMATION_SPECS.md`. | Dev session only (it owns builds), or Robin | Every C++ change; every milestone exit |
| L2 | **Functional in-editor tests** | Play-In-Editor (PIE) or `AFunctionalTest` maps (`L_Test_*`) that exercise real actors in a level: door opens, prompt appears, pickup lands in inventory, checkpoint restores. | Robin in the editor, or dev session via automation | Milestone exit for M2, M3, M5, M6, M7 |
| L3 | **Manual playthrough** | Full start → death → restart run, and start → completion run, on keyboard/mouse **and** gamepad, following the milestone checklist. Includes look-and-listen review against the brief's art direction. | Robin | Milestone exit; before the slice is declared done |
| L4 | **Performance & memory** | `stat fps`, `stat unit`, `stat memory`, `memreport -full`, Unreal Insights traces in a Development build and the packaged build. Budgets in Section 5. | Robin (dev session prepares the commands) | M3 baseline, M4, M6, M7 |

Headless test command (dev session or Robin, **not** while the editor is open):

```powershell
& "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Unreal Engine\Kamra\Kamra.uproject" -ExecCmds="Automation RunTests Kamra;Quit" -unattended -nopause -nullrhi -log -ReportExportPath="D:\Unreal Engine\Kamra\Saved\Automation\Reports"
```

Static checks (any time, no Unreal):

```powershell
powershell -ExecutionPolicy Bypass -File Tools\QA\check-repo.ps1
```

## 3. Environments

| Env | Description | Notes |
|---|---|---|
| **DEV-PC** (only machine) | Windows 11 x64, 10 cores, **16 GB RAM**, enlarged page file. UE 5.8.4 at `D:\UE_5.8\`. VS 2026 / MSVC 14.52. | Memory is the bottleneck. One heavy process at a time: editor **or** Build.bat **or** headless tests **or** Blender. Close browsers/other apps before builds and profiling. |
| Editor PIE | Development Editor build, PIE in selected viewport and "New Editor Window". | Functional checks. Not valid for performance sign-off (editor overhead). |
| Standalone | `UnrealEditor.exe Kamra.uproject -game -windowed -ResX=1920 -ResY=1080` | Closer to shipping; use for perf baselines before a package exists. |
| Packaged | Win64 Development (profiling) and Shipping (final) package from M7. | Required for slice acceptance. |
| Input devices | Keyboard + mouse; one XInput gamepad (Xbox-style). | Every checklist item that says "input" is run on both. |
| Display | 1920×1080 primary. Spot-check 1280×720 and 2560×1440 for UI scaling. | |

Scalability presets tested: **Medium** (default target) and **Low** (fallback). High/Epic are informational only.

## 4. Entry and exit criteria per milestone

General rules for every milestone:
- **Entry:** the previous milestone is ticked in `CLAUDE.md` (Robin accepted it); work is on a `feature/<name>` branch; `check-repo.ps1` passes on `main`.
- **Exit:** every item in `CHECKLISTS/M<n>.md` is ticked or has a linked, Robin-approved waiver; no open **blocker** or **major** bugs labelled `milestone:M<n>`; `check-repo.ps1` exits 0; all `Kamra.*` automation tests pass; the game still opens, builds and runs (brief, Section 1: "playable at every milestone"); `CHANGELOG.md` and `Docs/DECISIONS.md` updated; Robin ticks the box in `CLAUDE.md`.

| M | Entry (in addition to the general rules) | Exit (in addition to the general rules) |
|---|---|---|
| **M1** Repo + baseline | M0 accepted. | Clean clone builds `KamraEditor Win64 Development` with no errors; editor opens the default map; private GitHub remote, `main` protected or branch workflow documented; `.gitignore`/`.gitattributes` verified by `check-repo.ps1`; Shooter-variant removal **proposed** (list of files) and Robin's decision logged. |
| **M2** Core interaction | M1 accepted. Input/interaction architecture agreed (`IInteractable`, `UInteractionComponent`, Enhanced Input, Gameplay Tags). | Doors, pickups, inventory, prompt and save/checkpoint work on KB/M **and** gamepad in a test map; L1 suites `Kamra.Interaction.*`, `Kamra.Inventory.*`, `Kamra.Door.*`, `Kamra.Save.*` exist and pass. |
| **M3** Greybox | M2 accepted. | Exterior → entrance → lobby → corridor (3 doors) → Room 312 shell is walkable with collision, nav mesh and lighting zones; no fall-through/stuck spots; perf baseline captured (Section 5). |
| **M4** Art + audio | M3 accepted. Licences for every incoming asset recorded **before** import. | Every imported asset in `ASSET_INVENTORY.md` + `ASSET_LICENSES.md`; palette/period review passed; all Section 5 audio cues present and mixed; budgets in Section 5 still met. |
| **M5** Room 312 | M4 accepted (greybox-only art in 312 acceptable if Robin agrees). | All puzzle states in `CHECKLISTS/M5.md` reachable and recoverable; no soft-lock; save/load in every puzzle state restores it exactly; L1 puzzle tests pass. |
| **M6** Stiltwalker | M5 accepted. Perception/search tuning lives in a Data Asset. | Stalk/search/chase/attack/escape all observed; hiding and distraction work; fairness checks in `CHECKLISTS/M6.md` pass over ≥ 10 encounters; budgets met with the creature active. |
| **M7** Death/restart + polish | M6 accepted. | Full slice playable from title screen to death → restart and to completion without a blocking defect (brief, Section 11); carried items lost, secured evidence kept; accessibility options work; packaged Win64 build runs on DEV-PC within budget. |

## 5. Performance budgets (DEV-PC, 16 GB RAM)

Measured in **Standalone** or **packaged Development** at 1920×1080, Medium scalability, unless stated. Editor numbers are not used for sign-off.

| Metric | Target | Hard limit (fails exit) | How to measure |
|---|---|---|---|
| Frame rate (gameplay) | ≥ 60 fps average | ≥ 45 fps 1 % low; no hitch > 100 ms outside loading | `stat fps`, `stat unit`, Insights |
| Frame rate (title screen) | ≥ 60 fps | ≥ 50 fps | `stat fps` |
| Game thread / render thread | ≤ 12 ms each | ≤ 16.6 ms | `stat unit` |
| Process memory, packaged game | ≤ 4 GB working set | ≤ 6 GB | Task Manager / `stat memory` / `memreport -full` |
| Editor memory with slice map open | ≤ 8 GB | ≤ 10 GB (leaves room for OS + page file) | Task Manager |
| Texture streaming pool | ≤ 1 GB, no "over budget" warning | ≤ 1.5 GB | `stat streaming` |
| Texture size | 1K default, 2K for large surfaces | 4K only for a Robin-approved hero asset; **no 8K** | Static check (planned), Size Map, Statistics window |
| Single source file | ≤ 50 MB | must be in Git LFS if larger | `check-repo.ps1` |
| Load: title → playable lobby | ≤ 15 s (SSD) | ≤ 30 s | stopwatch / log timestamps |
| Shader compile on clean DDC | completes without "paging file too small" | — | Build log |
| Packaged build size | ≤ 3 GB | ≤ 5 GB | Folder size |
| Audio voices | ≤ 32 concurrent | ≤ 48 | `au.Debug.SoundCues` / `stat audio` |

Nanite and Lumen are used only where profiling shows a benefit (brief, Section 6). Any rendering feature change records its fps/memory before/after in `Docs/DECISIONS.md`.

## 6. Bug severity scale

| Severity | Label | Definition | Examples | Exit impact |
|---|---|---|---|---|
| **Blocker** | `severity:blocker` | Prevents building, opening, launching or completing the slice; data loss; crash; soft-lock with no recovery; licence/IP violation. | Crash on door open; Room 312 cannot be completed; save corrupts; untracked licence asset in `Content/`. | Milestone cannot exit. Fix before any new feature work. |
| **Major** | `severity:major` | Core feature wrong or unreliable but a workaround exists; breaks fairness, input parity or budgets. | Gamepad can't pick up; Stiltwalker sees through walls; 35 fps in corridor; prompt stuck on screen. | Milestone cannot exit unless Robin waives it in writing on the issue. |
| **Minor** | `severity:minor` | Cosmetic, polish, rare edge case with no gameplay impact. | Z-fighting on a trim; prompt text clipped at 720p; footstep slightly loud. | May ship in the milestone; tracked. |

Priority is Robin's call and is not a label; severity is factual.

## 7. Filing bugs (GitHub Issues)

Repository: `robin-calamatta/kamra` (private).

Labels (created by QA setup):
- Type: `bug` (plus GitHub's default `enhancement`, `documentation`, `question`, `accessibility`).
- Severity: `severity:blocker`, `severity:major`, `severity:minor`.
- Area: `area:code`, `area:level`, `area:art`, `area:audio`, `area:qa`.
- Milestone: `milestone:M1` … `milestone:M7` (the milestone whose exit the bug blocks).

Every bug gets exactly one `bug`, one `severity:*`, at least one `area:*`, and one `milestone:*` label.

Template for the issue body:

```markdown
**Build / commit:** <git short SHA, branch> — Editor PIE | Standalone | Packaged (Dev/Shipping)
**Map / location:** L_... near ...
**Input:** KB/M | Gamepad
**Checklist item:** Docs/QA/CHECKLISTS/M<n>.md — "<item text>" (if any)

### Steps to reproduce
1.
2.
3.

### Expected
### Actual
### Frequency
Always | Often (>50 %) | Sometimes | Once

### Evidence
Screenshot / short clip / log excerpt from Saved/Logs/Kamra.log (trim to the relevant lines)
```

Command-line example:

```powershell
gh issue create -R robin-calamatta/kamra --title "Door 3 prompt never hides after closing" --label bug --label severity:major --label area:code --label milestone:M2 --body-file bug.md
```

Rules:
- One defect per issue. Search open issues first.
- Logs only, never crash dumps that might contain personal paths; trim usernames from paths.
- A fix references the issue in its commit (`Fixes #<n>`) and the reporter verifies on the fix branch before closing.
- Re-test closed blockers/majors at every later milestone exit (regression pass).

## 8. Regression strategy

- L0 and L1 run on every PR.
- Each milestone exit re-runs the previous milestones' checklists in "smoke" form: every item marked **[R]** in an earlier checklist is re-run.
- Automation tests are never deleted to make a build green; a disabled test needs an issue and a Robin-approved reason.

## 9. Risks for QA

| Risk | Mitigation |
|---|---|
| 16 GB RAM: editor, builds and tests can't run together | Serialize heavy work; headless tests with `-nullrhi`; the dev session alone runs Unreal. |
| Parallel sessions (dev, art, audio) touch shared files | Static checks catch naming/LFS/manifest slips before merge. |
| Gamepad parity regressions | Every interaction item is checked on both inputs. |
| Asset licence drift | `check-repo.ps1` manifest check + licence row required before import. |
| Template content masks real naming issues | Template folders are skipped by default; `-IncludeTemplate` lists them for the M1 Shooter-removal review. |
