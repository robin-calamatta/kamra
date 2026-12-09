# Changelog

## Unreleased

### The figures: calm, reaching, never twice, here and gone (feature/figures-rework)
- **Calm:** the hotel's people stand still with their arms at their sides and walk calmly. No more hunched shambling, limping or drunken swaying.
- **Reaching:** when something runs at you, or walks at you up close, its arms reach out for you.
- **Nobody twice:** the guests, staff, bathers, the drowned and the nurses each have their own face and body, and no two in view are alike. Someone who comes back looks different: other skin, other eyes, other clothes, other wounds.
- **Dead faces:** milky, bloodshot or black eyes, sunken sockets, grey and drowned skin, and new expressions: agony, a too-wide grin, a slack lopsided jaw, a silent scream, a glare.
- **Voices:** every figure has its own voice. It says something when it first sees you, breathes and whispers when you are close, and calls out as it comes for you.
- **Doors:** figures no longer show through closed doors, and they no longer stand in doorways. Whatever stops in one moves on after a few seconds.
- **Here and gone:** look at a figure, look away, and it is gone. Look back later and it may be there again, closer. None stays for long.

### Onboarding: the story you can see, a fuse box you can find (feature/onboarding)
- **The game starts like a game:** pressing Play on the hotel now goes through the front door. You get a loading plate, the credits, another loading plate, then the title menu, and the backstory intro when you Check In. (`Kamra.EditorBoot 0` or `-KamraDirect` still drops you straight in for testing.)
- **The intro is read aloud:** every plate, not only the letter, in the night manager's calm voice. Lines that come after a pause appear as they are spoken. The night cutscenes are voiced too.
- **The fuse box is clear:** the staff locker that stood in front of it now stands further along the wall.
- **Night cutscenes:** the first time Nights 2, 3, 4 and 5 begin, captioned plates tell you what happened the night before and what tonight asks. Esc skips them.
- **Controls:** a Controls page in Guest Services (title and pause menu), keyboard and controller side by side. A controls panel appears when you arrive and fades away.
- **What you carry:** a new pause-menu page. Tab / d-pad up still opens the list, and both now show how many fuses you have.
- **The notebook only lists pages you have read.** It no longer shows pages that were only marked found.
- **The power, made plain:** a note on the front desk says where the fuse box is and where the three fuses are. The fuse box is now hazard-yellow, lettered MAIN FUSES, with fuse windows that fill as you find fuses, a red lamp and a small work light. The guide walks you through it: note, fuses, box.

### The Memory Walk, big (feature/hedge-maze)
- **You can get into the hedge maze now.** The labyrinth gate in the north hedge used to open onto solid hedge. Now it leads up a torch-lit avenue to the Walk, and a staff gate further east is a second way in and out.
- **Big and tall:** 12 rings of 5.4 m hedges round a clearing, about 146 m across, lit only by small torches on iron brackets. It's dark between the flames, and snow falls round you.
- **A telephone ringing in the snow:** the middle is a room with no walls (rug, desk, lamp, chair, hat stand, all under snow). Follow the ringing, answer it, and Voss tells you something you need. It goes in your notebook.
- **Doors in the hedge:** three stone rooms with combination locks. The codes are on brass plates somewhere deep in the rows.
- **Things round corners:** come round a turn and a nurse, a Hollow Guest or someone in your coat is suddenly there and running at you, for a second or two, then gone. They can't hurt you. Odd furniture waits in the dead ends.
- **The Groundskeeper walks the rows** with his shears, hears you, and hunts you. He can catch you. A checkpoint in the avenue brings you back.
- **A mission:** find Charlotte's four things (a red mitten on a bench, and a block, a top and a music box behind the locks), then open the little bolted door at the heart, and get out any way you can.
- **Night 3's labyrinth is open to the sky:** hedge rows under the night, no glass roof.
- Design: `Docs/HEDGE_MAZE.md`.

### Room 313, mirrors, hands and the diary (feature/room313-mirrors-inventory)
- **Room 313's valves are mounted:** a tiled panel on one wall with a copper pipe along it (brackets, risers to the ceiling) and four brass handwheels. Each wheel's bar stands up when open and lies flat when shut.
- **The clue is in the grout, backwards:** under each valve, its setting is scratched mirror-wise into the tiles. A large mirror on the wall opposite reads it the right way round.
- **Mirrors are clear:** full-resolution reflection with no grain, blur, vignette or fringing, and better silvering.
- **Your reflection is a person:** your reflection is Daniel in his own clothes, walking and standing normally (the template mannequin is gone).
- **Room 313's people stand still:** arms hanging, head over on one side (new pose `AS_Kamra_Stand_HeadTilt`).
- **Blood looks like blood:** thin runs with a bead at the tip, wet and old spatter projected onto the wall where it comes out, and a glossy pool spreading on the floor (new `M_BloodDecal`).
- **Hands only when carrying:** your hands show only when you hold something, or the torch when it is on.
  - LB / RB, the mouse wheel or [ ] cycle what you hold, through "hands empty", and say what it is.
  - Y or H puts everything away.
  - Throwing moved to RT.
- **The diary only lists what you have found:** starting Play-In-Editor straight in a level is a fresh stay. The notebook and inventory lists scroll, with "N more above/below".
- **Portraits have real faces:** each frame holds a different member of the hotel's cast, painted (rendered MetaHumans, paint-graded: varnish, craquelure). The old sculpted face is the fallback.

### The fuse hunt and real water (world)
- **The lifts are dead until you restore the power.** The call buttons do nothing, the cars are dark, and the grand hall's stair door opens onto a dropped fire shutter. The fuse box in the service corridor wants three fuses, and a note taped inside its lid says where the spares went.
- **Each fuse takes getting at:** haul the kitchen dumbwaiter down from upstairs (the ropes are loud); drain laundry machine No. 3 and reach into the drum (Nos. 1 and 2 only make noise); find the one library book with no title (every wrong book you pull crashes to the floor). Noisy steps draw the creature.
- **Water looks like water:** a new translucent, glossy M_Water with drifting ripples, murky looking down and a black mirror at an angle. Flooded rooms are filled from floor to surface, wall to wall, with tiled sills holding it in at the doorways; the spa pool is a raised tiled basin; the pond's ice hole is black water flush with the ice. Wet footprints use an opaque wet surface.

### The backstory intro (feature/intro-story)
- **An intro before the hotel:** Check In now plays a short captioned intro (about 100 s) over the dark lobby. It covers the Bellwether in 1955, the Winter Ball and its forty-one guests, and the inquest's "boiler fire". Then comes the letter from "The Management", typed out (and read aloud once the voice lines are imported). It ends with one line about you. The drive up the pass follows, as before. Script: `Docs/INTRO.md`.
- **Skip:** hold E / gamepad A for a second, or press Esc.

### People and creatures that are wrong (feature/metahuman-attendant)
- **Fixed:** realistic figures no longer lie on their sides; the old low-quality bodies no longer show.
- **Figures move:** idle, walk and run from their real movement. Some freeze while you watch, stutter, drop to crawl face-down, have half a face, or turn to stare at you whenever you look away.
- **The Stiltwalker and Shear** are now realistic: a gaunt 2.7 m grey man and a hunched man with blades.
- **Period colours** on every outfit, worn and dirty.
- **New characters:** Whisper (the Stiltwalker), the clown (the Shear; Mister Pockets in 320), the Ward C nurse (324), bats; real gowns in 322; real crawls, shambles and limps; period clothes for the cast; a Credits page.
- **Hallway scares:** runners crossing from door to door, figures that vanish when a light flickers, distant slams, children laughing, bats.
- **Polish pass:** crisp typography everywhere, redesigned menus and title wordmark, a quiet HUD, a mastered sound mix, one colour grade across maps, and an opening you hear rather than read.
- **Loading screens you actually see:** black-and-white noir police plates, with blood splattering across them while you wait (in the editor too). Chalk outlines are no longer on the hotel floors.
- **Direction:** under the night's note, the next real step (with a floor hint), and a faint marker when the step is new or you seem lost.
- **Quieter doors** with a light squeak; **lights flicker** more on their own; guest-room furniture no longer overlaps.

### Room nightmares, the grounds, people (feature/room-nightmares)
- **Every open guest room is its own nightmare.** Walk in: the door slams and locks, the lamps die, the walls bleed and breathe, the furniture lifts, and the room becomes that night. No second door.
- **Three seals per room** (lock with blood-written numbers, the portrait that stopped watching, give back what was taken, candles in order). Each seal reads you a voiced fragment of the Bellwether's history; the last gives you the key. 36 fragments, 12 owners, 12 looks.
- **Nightmare dressing:** watching portraits (also 15 in the hotel), bleeding walls, writing that appears behind you, figures that move only unseen, the flashgun in 323, breathing walls, furniture on the ceiling, snow indoors.
- **Real mirrors:** a planar scene-capture reflection shows you (Daniel in his grey coat); deep in the Fracture the reflection lags.
- **Notes are hidden in things:** pages tuck into the nearest drawer, desk, shelf, suitcase or cot; you search it. Writing on glass, doors and boards stays where it is.
- **Inventory you can navigate:** mouse wheel, [ ] or d-pad left/right to choose what to hold; the item is in your hand on screen and named in the corner.
- **Crouch works visibly** (C / Ctrl / right stick): the view drops with you.
- **Your own arms:** grey wool overcoat sleeves, leather gloves, a 1970s chrome torch.
- **People rebuilt:** an anatomical body generator (women and men built differently, hands with fingers, long and wet hair, dresses and coats). New: Agnes Kell (the bath, 313), each resident with their own body, the Waitress, the Winter Ball's guests, Charlotte, Daniel.
- **The grounds:** stone shell around the whole hotel with windows and shutters, four ways out, the drive, statues, fountain, pond, graveyard, gazebo, service yard, the labyrinth's gate, and tall hedges round the estate. (The labyrinth stays stone: a hedge maze is a recognisable set piece from another work.)
- **Every document and fragment is read aloud** (placeholder voices; replace before release).
- New procedural sounds (camera flash, blood drip, whispers, breathing wall, candles, seal, party, portrait) and textures (hedge, gravel).

### Milestone 1 — Repository and project baseline
- Initialised the Git repository on `main` with Git LFS hooks.
- `.gitignore`: stopped ignoring `*.obj`, so OBJ models can be committed. Compiled objects stay excluded because `Intermediate/` is ignored.
- `.gitattributes`: added Git LFS rules for icons, BMP/TIFF, fonts, FLAC/AIFF and MOV.
- Installed the MCP for Blender add-on (`uvx mcp-for-blender install-addon`) to Blender 5.3's user add-ons folder, with Robin's approval.
- Added README, CHANGELOG, Docs/DECISIONS, ASSET_INVENTORY and ASSET_LICENSES.
- QA framework: `Docs/QA/TEST_PLAN.md`, per-milestone checklists `Docs/QA/CHECKLISTS/M1–M7.md`, `Docs/QA/AUTOMATION_SPECS.md` (`Kamra.*` tests for the dev session), and `Tools/QA/check-repo.ps1` static checks. GitHub labels for bug severity, area and milestone.

### Set pieces (feature/opening, feature/setpieces)
- **The opening drive** over black on the first play: radio static, the woman by the road, DANNY crossed out. Then "We've been expecting you."
- **The lift to Ward C** (Night 3+): a real ward room off the map, with a patient facing the doors.
- **Wet footprints** that follow your path (Night 2+).
- **Mirrors** whose reflection doesn't keep up.
- **The closing window shot** after the Acceptance ending.

### The story: the Bellwether (feature/polish)
- **Robin's story, adapted** (Docs/STORY.md). Daniel Mercer's five-night inspection of the Bellwether Hotel becomes the discovery of Patient 014, Dr. Voss, Evelyn and Charlotte. The reading stays ambiguous: psychological, supernatural or conspiracy.
- **Five nights, set by the evidence on the board.** Each night opens with a title card.
  - The objective note rewrites itself as you go, and on Night 4 it lies.
  - A hidden Fracture effect breaks up the picture (vignette, colour fringing, grain, draining colour), with jolts on reveals. It is gentler with Reduce Motion on.
- **37 documents** in the hotel, the grounds and the story rooms. Several read differently from Night 4. Your notebook in the pause menu holds the folder and everything you have read.
- **Residents.**
  - Mr. Harrow (ballroom piano), Arthur Bell (boiler room) and Evelyn (library fire). What they say shifts and contradicts itself every night.
  - From Night 4 they turn to watch you when you look away. On Night 5 they are porcelain figures in a line at the desk.
  - The night manager is Dr. Voss.
- **Hotel and threats.**
  - The hotel's voices: phones with no line, the PA, a child at the glass.
  - The Waitress calls in Evelyn's or Charlotte's voice.
  - **The Bellman** appears at the far end of what you're looking at and comes closer when you look away. He returns you to the desk instead of killing you.
  - **The dinner** on Night 4: fourteen guests, Charlotte's empty chair, "You left her outside."
- **Endings:** Acceptance (the front doors), The Bellwether (the register), The Fire (the boiler), and the secret Missing Patient (every document found).
- **Looks.** Night 3 story rooms are Voss's labyrinth: snow, dry stone, lanterns, falling snow, a night sky. Night 4 rooms are the Ward: tiled lower walls, cold flicker.
- **Fixes.**
  - 12 missing material slots: 40+ models no longer show the grey checkerboard. A test guards it.
  - Tiled flooded rooms.
  - The Drowned gives a warning and rises slowly.
  - Menu, document and card text wraps.
  - The hub no longer replays Night 1's nursery messages.
- **QA:** `KamraSetStage N [1]` jumps to a night and photo-tours it; `-KamraChapter=N` renders a story room's look. 62 tests pass.

### Finishing pass (feature/finish)
- **Three more creatures:**
  - **The Choir** drifts out of sight and mimics hotel sounds (knocks, the desk bell, the music box, footsteps) to lure you. Get close and it turns, then lunges. Back out of its sight and it slips away.
  - **The Drowned** waits under the water of flooded rooms. Wade too long, or run through the water, and it surfaces, then grabs if you are still in it.
  - **The Familiar** is an occasional scare: a figure in your coat far down the rooms. Once seen, it walks out of sight and is gone.
- **Flooded rooms:** Drowned expeditions are about 60% under shin-deep dark water, with floating debris and dripping. Wading is slower (0.55x) and louder (1.6x noise radius) and has its own footsteps. Guest rooms stay dry so you can still hide.
- **Chapters:** 323 is now the Choir and 326 the Drowned. Random rooms and Endless draw from all five creatures.
- **Departure ending:** the doors open onto snow and dawn, and the sky warms before the fade.
- **Title:** a piano motif plays, but only after your first death.
- **QA:** `-KamraSeed=`, `-KamraCreature=0..4` and `-KamraDepth=` override an expedition for renders and repro. Story autoplay covers all five creatures. 58 automation tests pass.

### Full game, first pass (feature/full-game)
- **A massive hotel:**
  - East wing: grand hall with a staircase, a two-storey ballroom, the Alpine bar, games room, dining room, kitchen, service corridor, laundry and boiler room.
  - West wing: gallery, library with a fireplace, and the manager's study.
  - North: a 40 m guest corridor (rooms 313–332), suite 316, linen room 321 and the lift.
- **Procedural expeditions:** seeded room grids built from themed modules, each with a locked exit and its key, evidence, bottles, hiding spots and creature routes. Every layout is validated; 900 seeds are tested.
- **Creatures:** the Shear (searches slowly, lunges in bursts) and the Hollow Guests (move only when unseen).
- **Hub:**
  - After Room 312, the night clerk hands out keys to six story rooms, each with one piece of evidence.
  - Secured evidence goes up on the evidence board.
  - Two endings: Departure (check out) and Residency (sign the register).
- **Modes:** Story, Night Shift and Endless Stay, chosen on the title screen. The best Endless Stay run is saved.
- **QA:**
  - `KamraAutoplay story` plays all six chapters through to the ending across level loads. It passes.
  - It found, and we fixed, a crash on the second expedition: stale asset pointers in a cached kit.
- **The Winter Garden:** a frozen glass conservatory, 22 x 16 m and 9 m high, south of the grand hall. You reach it along a glass walk with icicles. Inside are iron mullions over night-glass, a frozen fountain, dead palms in stone urns, iron benches, still stone figures, and snow falling through broken panes under cold moonlight. It is an original set piece that replaces the hedge maze idea.
- **Imports:** 82 sounds and 148 models. Patterned carpets are now plain everywhere.

### Vertical slice (feature/vertical-slice)
- **Levels:** `L_Hotel` adds an exterior arrival in the blizzard, framed entrance doors that lock behind you, the lobby, the corridor, Rooms 310–312 and the impossible room behind the nursery wall. `L_Title` is the "Night Desk" title scene. Both are generated by `KamraBuildDevMap`.
- **Room 312 puzzle** (`AKamraNurseryPuzzle`, `AKamraToySocket`, `AKamraKnockPanel`). Return the three toys from around the hotel to the nursery shelf, then knock on the hollow wall the scratching leads to. The second exit appears behind it, and beyond it is the 1974 photograph.
- **Stiltwalker** (`AKamraStiltwalker`). Prototype AI on an authored waypoint graph with lockable zones. It patrols and stalks, investigates noises, searches rooms and hiding spots, and chases once its awareness fills. It loses you after 5 s out of sight and catches you within reach. Its body is procedural (no rig needed), and it squeezes under door frames.
- **Survival:** sprint with limited breath, crouch, a torch, and throwable bottles. Footsteps, doors, knocks and glass make noise the creature hears (`UKamraNoiseSubsystem`). Two hiding spots: the 311 wardrobe (louvre view) and under the 310 bed.
- **Horror director** (`AKamraHorrorDirector`). Authored beats: doors shut, the bell is answered by a knock from 311, the creature wakes when 312 opens, the finale starts when the photograph is taken. Quiet stretches with occasional distant knocks, never the same knock twice in a row, and a dread bed that follows the creature.
- **Death and restart (hybrid permadeath):** `UKamraProfileSubsystem`/`UKamraProfileSave`. Death ends the night and loses what you carried. Evidence secured in the lobby, plus permanent discoveries (312 unlocked, the second exit), carry over. Escaping with the photograph ends the slice.
- **Title screen:** a registration-card menu (Check In / Return to Room / Guest Services / Depart) with keyboard and controller navigation, a slow camera drift (off with Reduce motion), and one changed detail per return visit.
- **Pause menu and accessibility (Guest Services):** brightness, look sensitivity, invert look, reduce motion, sound captions, volume.
- **Visual QA:** `KamraPhotoTour` now covers the exterior, the nursery shelf, the impossible room and the creature. It also works on the title.
- **Importer:** clears the generated meshes before import, because reimporting over an existing mesh keeps its old scale. Adds material slots for the art follow-up.
- **Polish pass:**
  - Arrival card ("HOTEL KAMRA"), with a quieter line after a death.
  - Snowflakes now render: the material is flagged for instanced static meshes.
  - Both entrance leaves swing inward.
  - Wooden footsteps on marble and wood floors.
  - Working wall clocks: the title clock sometimes skips back; the impossible room's clock is stopped at three.
  - New sounds: door unlock, key and photo pickups, second-exit reveal, music-box tune, creature breathing and charge, heartbeat, held breath while hiding.
- **Bugs found by the new route sweeps:** the facade cladding blocked the entrance, and the nursery shelf blocked the second exit. Both are fixed, and the autoplay now sweeps every route.
- **Config:** the game boots into `L_Title` and the editor opens `L_Hotel`. Packaging cooks both levels and `/Game/Kamra`.
- **Lights stutter near the Stiltwalker**, with the flicker sound; away from it a light very rarely blinks. The creature skitters (crawl loop) while it runs. Removed the superseded `L_Dev_Interaction` map.
- **Packaged Win64 build:** `BuildCookRun` succeeds (1.1 GB). Both autoplays pass inside the packaged `Kamra.exe`, and it boots into the title screen.
- **QA autoplay** (`KamraAutoplay full|death`) plays the real `L_Hotel` from arrival to escape, or to a death, and logs PASS/FAIL per step. Both runs pass.
- **Tests:** 15 new tests for noise, waypoints, hiding, the creature, the nursery, save split and discoveries, menus, title variations, the bottle and triggers.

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
