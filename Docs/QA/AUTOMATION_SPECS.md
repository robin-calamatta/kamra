# KAMRA — Automation test specification

For the **dev session** (the only session that builds or runs Unreal). QA wrote this spec; dev implements it alongside the M2+ systems.
Class and function names below follow the planned architecture (`IInteractable`, `UInteractionComponent`, Enhanced Input, Gameplay Tags, Data Assets). If the real API differs, keep the **test names and assertions** and adapt the calls. Tell QA (or update this file) when a name changes.

## 1. Conventions

- **Framework:** UE Automation. Prefer `BEGIN_DEFINE_SPEC` / `Describe` / `It` for grouped behaviour, `IMPLEMENT_SIMPLE_AUTOMATION_TEST` for one-offs.
- **Names:** `Kamra.<Area>.<Subject>.<Behaviour>` (e.g. `Kamra.Door.Locked.RejectsWrongKey`). Everything under the `Kamra.` root so `Automation RunTests Kamra` picks it up.
- **Flags:** `EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter` (`ProductFilter` for project tests; `EngineFilter` is not used). Must pass with `-nullrhi` (no rendering, no widgets visually painted).
- **Location:** `Source/Kamra/Tests/` (or a `KamraTests` module if dev prefers), wrapped in `#if WITH_DEV_AUTOMATION_TESTS`. Tests never ship.
- **World:** create a transient world per test: `UWorld::CreateWorld(EWorldType::Game, false)` + `InitializeActorsForPlay` + `BeginPlay`, destroyed in teardown (`DestroyWorld(false)`). Shared helper: `FKamraTestWorld` (RAII) in `Source/Kamra/Tests/KamraTestHelpers.h`.
- **Data:** tests create their own transient Data Assets (`NewObject<UKamraItemData>()`) and Gameplay Tags registered by the module; no dependency on `Content/` maps, so tests survive art changes. Functional map tests (Section 8) are the exception.
- **Save tests** use slot names prefixed `KamraTest_` and delete them in teardown. They never touch the player's real slots.
- **Determinism:** no reliance on frame time, random seeds fixed, no `FPlatformProcess::Sleep`. For time-based behaviour, tick the world manually (`World->Tick(LEVELTICK_All, DeltaSeconds)`) in a loop.
- **Memory:** the whole `Kamra` suite should finish in < 2 min and < 3 GB on DEV-PC headless.
- **Run:**
  ```powershell
  & "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Unreal Engine\Kamra\Kamra.uproject" -ExecCmds="Automation RunTests Kamra;Quit" -unattended -nopause -nullrhi -log -ReportExportPath="D:\Unreal Engine\Kamra\Saved\Automation\Reports"
  ```
  Exit code is non-zero on failure; the JSON report in `Saved/Automation/Reports/index.json` lists each test.

## 2. Interaction — `Kamra.Interaction.*` (M2)

Subjects: `IInteractable` (`CanInteract`, `Interact`, `GetInteractionPrompt`), `UInteractionComponent` on the player (trace range/radius, focused target, `OnFocusChanged`).
Fixture: transient world, a test pawn with `UInteractionComponent`, and a `AKamraTestInteractable` actor (box collision, counts `Interact` calls, toggleable `bCanInteract`).

| Test | Arrange | Assert |
|---|---|---|
| `Kamra.Interaction.Focus.FindsTargetInRange` | Interactable 100 cm in front of the view point, range 200 cm. Tick once. | Focused target == interactable; `OnFocusChanged` fired once. |
| `Kamra.Interaction.Focus.IgnoresTargetOutOfRange` | Interactable at 300 cm, range 200 cm. | No focused target. |
| `Kamra.Interaction.Focus.BlockedByGeometry` | Blocking static box between view and interactable. | No focused target. |
| `Kamra.Interaction.Focus.ClearsWhenLookingAway` | Focus target, then rotate view 90°. Tick. | Focused target null; `OnFocusChanged` fired with null. |
| `Kamra.Interaction.Focus.PrefersCentreMost` | Two interactables in range, one on the view axis, one 15° off. | The on-axis one is focused; stays focused across 10 ticks (no flicker). |
| `Kamra.Interaction.Prompt.TextFromInteractable` | Interactable returns "Open". | Component's prompt text == "Open"; empty after focus clears. |
| `Kamra.Interaction.Prompt.HiddenWhenCannotInteract` | Focused interactable sets `bCanInteract=false`. | Prompt visible flag false (or the "unavailable" variant per design). |
| `Kamra.Interaction.Interact.CallsFocusedOnce` | Focus target, call `TryInteract()`. | Target's interact count == 1. |
| `Kamra.Interaction.Interact.NoTargetIsNoOp` | No target, call `TryInteract()`. | Returns false; no errors logged (`AddExpectedError` not used). |
| `Kamra.Interaction.Interact.RespectsCanInteract` | `bCanInteract=false`, call `TryInteract()`. | Interact count == 0. |
| `Kamra.Interaction.Input.InteractActionBoundForBothDevices` | Load the interaction `UInputMappingContext` asset used by the player (soft path in a config/Data Asset). | `IA_Interact` has ≥ 1 keyboard/mouse key and ≥ 1 gamepad key mapping. Same check for every gameplay `IA_*` in the context. |

## 3. Inventory — `Kamra.Inventory.*` (M2)

Subject: `UInventoryComponent` (`AddItem`, `RemoveItem`, `HasItem`, `GetCount`, capacity, `OnInventoryChanged`), items defined by `UKamraItemData` (Data Asset: id, display name, Gameplay Tag category, `bStackable`, `MaxStack`, `bIsEvidence`).

| Test | Assert |
|---|---|
| `Kamra.Inventory.Add.NewItemCreatesSlot` | `AddItem(Key,1)` → `HasItem(Key)`, count 1, `OnInventoryChanged` fired once. |
| `Kamra.Inventory.Add.StackableIncrements` | Add stackable twice → one slot, count 2. |
| `Kamra.Inventory.Add.NonStackableSeparateSlots` | Add non-stackable twice → two slots (or rejected second, per design — assert the documented rule). |
| `Kamra.Inventory.Add.RespectsMaxStack` | Add `MaxStack+1` → count == `MaxStack`; return value reports the overflow. |
| `Kamra.Inventory.Add.RefusedWhenFull` | Fill capacity, add another → returns false, inventory unchanged. |
| `Kamra.Inventory.Add.NullItemRejected` | `AddItem(nullptr)` → false, no crash. |
| `Kamra.Inventory.Remove.DecrementsAndRemovesSlotAtZero` | Add 2, remove 1 → count 1; remove 1 → `HasItem` false. |
| `Kamra.Inventory.Remove.MissingItemIsNoOp` | Remove something not held → false; event not fired. |
| `Kamra.Inventory.Query.ByGameplayTag` | Add key + evidence → query `Item.Evidence` returns only the evidence item. |
| `Kamra.Inventory.Evidence.FlagPreserved` | Evidence item reports `bIsEvidence` / tag after add. |
| `Kamra.Inventory.Pickup.WorldItemMovesToInventory` | `AKamraPickup` with item data in world; player interacts → item in inventory, pickup actor destroyed or hidden+collision off. |
| `Kamra.Inventory.Pickup.RefusedLeavesWorldItem` | Inventory full; interact → pickup actor still present and interactable. |
| `Kamra.Inventory.Pickup.NoDoubleCollect` | Interact twice same frame → count 1. |
| `Kamra.Inventory.Run.ClearCarriedKeepsSecured` (M7) | Carry items + unsecured evidence; mark one evidence secured; call run-reset → carried and unsecured cleared, secured evidence remains in persistent store. |

## 4. Doors — `Kamra.Door.*` (M2)

Subject: `AKamraDoor` implementing `IInteractable`; state as Gameplay Tag (`Door.State.Closed/Open/Locked`) or enum; `RequiredKey` (`UKamraItemData*`), `bConsumeKey`; open/close via timeline or `UpdateDoor(Delta)`.

| Test | Assert |
|---|---|
| `Kamra.Door.Unlocked.InteractOpens` | Closed unlocked door; interact → state Open (after ticking past open duration); `OnDoorStateChanged` fired. |
| `Kamra.Door.Unlocked.InteractTogglesClosed` | Open door; interact → Closed. |
| `Kamra.Door.Locked.StaysClosedWithoutKey` | Locked door, empty inventory; interact → still Locked; prompt == locked text. |
| `Kamra.Door.Locked.RejectsWrongKey` | Holding a different key → still Locked; that key not consumed. |
| `Kamra.Door.Locked.UnlocksWithKey` | Holding `RequiredKey` → Unlocked/Open; key consumed iff `bConsumeKey`. |
| `Kamra.Door.Spam.NoBrokenState` | 20 interacts across 20 ticks → final state is Open or Closed (never an intermediate value), and the rotation matches it once settled. |
| `Kamra.Door.Blocked.DoesNotPushThroughPawn` | Pawn capsule inside swing arc; open → door stops/reverses per design; pawn location not changed by > 5 cm. |
| `Kamra.Door.Noise.ReportsNoiseEvent` (M6) | Opening the door calls `MakeNoise`/`UAISense_Hearing::ReportNoiseEvent` with the configured loudness. |

## 5. Save / checkpoint — `Kamra.Save.*` (M2, extended M5/M7)

Subject: `UKamraSaveGame` (split: `FKamraRunState` for the current expedition and `FKamraPersistentState` for secured evidence, discoveries, `TitleVisits`, `LastRoomNumber`, `HasDied`), `UKamraSaveSubsystem` (`SaveCheckpoint(Slot)`, `LoadCheckpoint(Slot)`), actors identified by a stable `FName`/`FGuid` save id.

| Test | Assert |
|---|---|
| `Kamra.Save.RoundTrip.PlayerTransform` | Save with player at (100,200,50)/yaw 90 → move → load → transform equal within 0.1 cm / 0.1°. |
| `Kamra.Save.RoundTrip.Inventory` | Inventory {Key×1, Bottle×2, Photo(evidence)} → save → clear → load → identical items and counts. |
| `Kamra.Save.RoundTrip.DoorStates` | Three doors Open/Closed/Locked → save → change all → load → original states. |
| `Kamra.Save.RoundTrip.CollectedPickupsStayCollected` | Collect pickup → save → reload world → load → pickup absent. |
| `Kamra.Save.Load.MissingSlotFailsGracefully` | Load `KamraTest_DoesNotExist` → returns false, no crash, one warning (declare with `AddExpectedError(..., EAutomationExpectedErrorFlags::Contains, 1)` if logged as warning/error). |
| `Kamra.Save.Load.UnknownItemSkipped` | Save references an item id that no longer exists → load succeeds, item skipped, warning logged. |
| `Kamra.Save.Version.FieldPresent` | Saved object has a `SaveVersion` int; loading an older version runs the upgrade path (no-op allowed at M2). |
| `Kamra.Save.Checkpoint.TriggerWritesSlot` | Player overlaps `AKamraCheckpoint` → slot exists (`UGameplayStatics::DoesSaveGameExist`). |
| `Kamra.Save.Split.RunAndPersistentSeparate` | Writing run state doesn't modify persistent state and vice versa. |
| `Kamra.Save.Death.DiscardsRunKeepsPersistent` (M7) | Simulate death → run state reset (inventory empty, doors default), persistent (secured evidence, discoveries) unchanged. |
| `Kamra.Save.Title.VisitsIncrement` (M7) | Entering the title flow increments `TitleVisits` by exactly 1. |

## 6. Room 312 puzzle — `Kamra.Puzzle.Room312.*` (M5)

Subject: puzzle controller (e.g. `AKamraRoom312Controller` or a `UPuzzleComponent`) with states S0 Locked → S1 Open → S2 Collecting(n/3) → S3 ExitRevealed → S4 Exited → S5 PhotographFound (see `CHECKLISTS/M5.md`).

| Test | Assert |
|---|---|
| `Kamra.Puzzle.Room312.StartsLocked` | Fresh world → S0; door locked. |
| `Kamra.Puzzle.Room312.DoorSolutionOpens` | Apply the door solution → S1. |
| `Kamra.Puzzle.Room312.WrongSolutionNoProgress` | Wrong key/code → still S0. |
| `Kamra.Puzzle.Room312.ObjectsAnyOrder` | For all 6 permutations of A,B,C: after 3rd object → S3; after 1st/2nd → S2 with n=1/2. |
| `Kamra.Puzzle.Room312.ObjectCountedOnce` | Same object collected/placed twice → n increments once. |
| `Kamra.Puzzle.Room312.ExitHiddenUntilComplete` | In S0–S2 the exit actor is hidden with collision off and nav blocked; in S3 visible with collision on. |
| `Kamra.Puzzle.Room312.PhotographIsEvidence` | Collect photograph → inventory item has `Item.Evidence` tag and its date text contains "1974". |
| `Kamra.Puzzle.Room312.SaveLoadEveryState` | For each S0–S5: save → reset → load → same state, same object flags, same exit visibility. |

## 7. Stiltwalker AI — `Kamra.AI.Stiltwalker.*` (M6)

Test the decision logic in isolation where possible (state machine / StateTree tasks with a mocked perception input), not the full movement.

| Test | Assert |
|---|---|
| `Kamra.AI.Stiltwalker.Perception.NoSightThroughWall` | Wall between creature and player within sight range → not seen. |
| `Kamra.AI.Stiltwalker.Perception.SeesInCone` | Player in cone, clear LOS → seen → state Chase. |
| `Kamra.AI.Stiltwalker.Perception.HearsNoise` | Noise event within hearing range → state Investigate with target = noise location. |
| `Kamra.AI.Stiltwalker.Search.EndsAfterMaxTime` | In Search with no stimulus, tick past `MaxSearchTime` (from Data Asset) → returns to Patrol/Stalk. |
| `Kamra.AI.Stiltwalker.Hide.UnseenNotFound` | Player hidden unseen → after search completes, creature did not "discover" unless that spot is in its authored check list. |
| `Kamra.AI.Stiltwalker.Hide.SeenHidingIsChecked` | Creature saw player enter hiding spot → that spot is inspected. |
| `Kamra.AI.Stiltwalker.Chase.LosesInterest` | LOS broken for `LoseInterestTime` → leaves Chase. |
| `Kamra.AI.Stiltwalker.Tuning.FromDataAsset` | Changing values in the creature Data Asset changes the timings used (no hardcoded constants). |

## 8. Functional map tests — `Kamra.Functional.*` (M3+, optional, editor only)

`AFunctionalTest` actors placed in small `L_Test_*` maps (Content/Tests/Maps). Run with `Automation RunTests Kamra.Functional` (needs a map load; still OK with `-nullrhi`).

- `Kamra.Functional.Slice.PlayerSpawnsOutside` — player start is in the exterior volume.
- `Kamra.Functional.Slice.CorridorHasThreeOpenableDoors` — three `AKamraDoor` in the corridor volume, each reaches Open when interacted (Room 312 may require its solution first).
- `Kamra.Functional.Slice.NavMeshReachesRoom312` — path from lobby to Room 312 interior exists for the creature's nav agent.
- `Kamra.Functional.Slice.NoActorBelowKillZ` — no gameplay actor starts below Kill-Z.

## 9. Reporting

- Dev session pastes the summary line (`Tests: N passed, M failed`) and any failures into the PR description.
- A failing test that can't be fixed in the PR gets a GitHub issue (`bug`, `area:code`, `severity:*`, `milestone:*`) and stays enabled unless Robin approves disabling it.
