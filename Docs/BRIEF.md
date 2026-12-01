# KAMRA (formerly THE LAST CHECK-IN)

> **Project renamed (30 Nov 2026):** the game is now called **KAMRA** (originally "The Last Check-In"). The Unreal project is `Kamra`, at `D:\Unreal Engine\Kamra\`, engine at `D:\UE_5.8\` (UE 5.8.4). Wherever this brief says "The Last Check-In" or `TheLastCheckIn`, read **Kamra**. Paths in Section 8 are the original suggestion; use the real paths above.


**MASTER BUILD BRIEF & FREE ASSET REFERENCE LIBRARY**

*For Claude Code • Unreal Engine 5 • Visual Studio Community • Blender • Git*

Version 1.0 \| 29 November 2026 \| Budget target: \$0

> **IMPORTANT: This is the authoritative project handoff. Treat the links as asset references, not proof that assets are already downloaded or installed. Do not spend money, accept licences, sign into accounts, or acquire assets on the user's behalf. Ask the user to perform account and licence actions. Verify every asset's current price, file format, licence and project compatibility before use.**

# 1. Instructions to Claude

You are the technical co-developer and production assistant for The Last Check-In. The user is a solo developer and wants you to do as much implementation, project organization, coding, automation, documentation and testing as possible. The user will operate the Unreal Editor when needed, review results, make creative decisions and approve risky actions.

- Start by inspecting the existing machine/project state. Do not assume Unreal Engine is installed or that the project already exists.

- Work incrementally. First establish a clean, buildable Unreal project and source-control baseline; then create a playable vertical slice.

- Explain each required manual action in simple, numbered steps. Do not overwhelm the user with several unrelated tasks at once.

- Before editing, inspect the project structure, engine version, build configuration and Git status. Never overwrite user work.

- Ask before deleting files, changing engine versions, modifying project-wide settings, installing plugins, accepting licences, spending money, publishing, pushing commits, force-pushing or changing Git history.

- Never claim an asset has been downloaded, imported, licensed or verified unless you can inspect the actual local files or the relevant official listing.

- Maintain ASSET_INVENTORY.md and ASSET_LICENSES.md. Record source URL, creator, asset name, local path, format, licence, date checked, attribution requirement and modifications.

- Use only assets with clearly compatible commercial-use rights if the game may be sold. If the licence is unclear, quarantine the asset and ask the user.

- Do not use copyrighted film/game assets, extracted media, logos, signature set pieces, character likenesses, dialogue, music or soundalikes.

- Prefer native Unreal features and free tools. No paid plugins, subscriptions, marketplace purchases or cloud services without explicit approval.

- Keep the game playable at every milestone. Commit small changes on a feature branch; show diffs and test results before asking for approval to commit/push.

# 2. Project vision

The Last Check-In is an original first-person survival-horror game set in an isolated luxury mountain hotel trapped in a perpetual blizzard. The hotel appears to be a once-grand resort from the late 1960s through the 1980s. It is warm, elegant and inviting at first glance, but becomes uncanny through repetition, spatial impossibility, altered objects, strange guests and hostile entities.

The broad inspiration is retro luxury-hotel psychological horror. This is an original IP. Do not reproduce the plot, scenes, characters, costumes, dialogue, music, logos, carpet patterns, room layouts or recognizable imagery of any existing film, book or game.

## Core experience

- Explore a richly detailed, interconnected hotel hub and enter rooms that lead to impossible nightmare spaces.

- Survive through observation, stealth, hiding, distraction, route planning and resource management—not conventional shooter combat.

- Experience a dynamic horror director that adapts pacing and scare frequency to the player's recent experience.

- Solve environmental puzzles, uncover records and evidence, and piece together an ambiguous story.

- Support a solo story mode first; later expand to 2–4 player co-op, procedural expeditions and endless modes.

- Build for PC first, architecting input and interaction systems so controller and VR support can follow without redesigning everything.

# 3. Art direction — mandatory visual identity

The entire game must share a coherent late-1960s to 1980s mountain-resort luxury visual language. This applies to architecture, furniture, props, clothing, creature design, weapons, UI, materials, lighting, sound props and environmental storytelling.

## Palette

- Burgundy, oxblood and deep red; mustard, antique gold and ochre; forest green, olive and muted teal.

- Dark walnut, mahogany and oak; aged cream and ivory; brass, bronze and copper.

- Exterior and nightmare contrast: cold blue, slate, grey-white snow and desaturated shadows.

## Materials and surface language

- Wool carpet, patterned upholstery, velvet, leather, aged wallpaper, wood panelling, parquet, marble, brass hardware, frosted glass and tarnished mirrors.

- Use believable wear: softened carpet pile, scuffed corners, fingerprints, water staining, faded wallpaper seams, oxidized brass and dusty lampshades.

- Avoid a generic modern hotel, sci-fi styling, contemporary minimalist furniture, neon cyberpunk colour or random mismatched asset-store art.

## Architecture and environment set

- Exterior: isolated mountain resort, steep snow-covered roof, timber/stone facade, warmly lit windows, buried entrance, pine forest, blizzard, distant mountain silhouettes.

- Public spaces: reception lobby, concierge/bell desk, lounge, bar, dining room, ballroom, library, pool/spa and elevator lobby.

- Guest areas: long corridors, repeating room doors, guest rooms, suites, housekeeping closets and service alcoves.

- Back-of-house: kitchen, laundry, boiler room, electrical room, maintenance workshop, storage and staff corridors.

- Impossible spaces: corridors that lengthen, repeating doors, elevators with impossible floors, altered room dimensions and doors opening into unrelated environments.

## Props and dressing

- Reception desk, brass key cubbies, luggage carts, bell desk, vintage room keys, guest registers, matchbooks, ashtrays, menus, paper maps, framed photographs and handwritten notes.

- Rotary and early push-button telephones, analogue radios and televisions, cassette/tape players, film cameras, slide projectors, clocks, desk lamps and chandeliers.

- Vintage suitcases, room-service trays, housekeeping carts, maintenance tools, old signage, fire extinguishers, coat racks and umbrellas.

## Wardrobe and characters

- Period-correct management suits, waistcoats and ties; concierge/reception uniforms; bell staff/porters; housekeeping and maintenance uniforms; vintage guest clothing and winter clothing.

- The Attendant: immaculate, formal, uncanny hotel uniform; original face and silhouette, not based on an actor or existing character.

- Hollow Guests: decayed former guests in period clothing, unsettling through posture, stillness and movement rather than gore alone.

# 4. Game systems and experience

## Core loop

Explore the hotel → investigate a room or anomaly → enter an expedition → collect evidence and resources → solve puzzles and evade threats → return, die or escape → secure discoveries and unlock further hotel/story content.

## Stealth, hiding and survival

- Hiding locations: wardrobes, under beds, cabinets, curtains, vents, behind furniture and under desks.

- Allow moving furniture, closing/locking doors, wedging doors and building simple barricades where appropriate.

- Creature search behaviour should be readable and fair: investigate sound, inspect hiding places, lose interest according to authored rules and occasionally discover the player.

- Small defensive toolkit: heavy flashlight, glass bottle, extinguisher, flare, wrench, hand tools, door wedge, noisemaker and barricade materials. Rare period-compatible firearms may interrupt or distract but should not turn the game into a shooter.

- Provide clear audio/visual cues and accessibility options. VR must never force camera movement that causes motion sickness.

## Creatures

- Stiltwalker: extremely tall, elongated limbs, multiple joints and sharp spider-like appendages; stalks, crawls walls/ceilings and can burst into speed.

- The Shear: blade-like limbs; slow searching behaviour followed by fast attacks and ambushes.

- Hollow Guests: former guests that appear to move only when unobserved.

- The Drowned: aquatic threats in flooded spaces.

- The Choir: mimics voices and sounds to lure the player.

- The Familiar: impersonates the player or a companion, may offer help or suggest shortcuts, and lures the player into danger. Use authored, consented voice recordings; no unrestricted voice cloning. Include fair verification cues.

## Dynamic horror director

Track recent scares, encounters, player movement, hiding, injury and quiet periods. Vary intensity and timing; do not repeat the same scare pattern. Long quiet intervals are essential. The director should orchestrate authored events rather than spawn arbitrary threats without context.

## Procedural expeditions

Use handcrafted room modules assembled in varied sequences. Vary connections, puzzles, objects, creature assignments, evidence, resources, secret routes and events. Validate every generated layout: reachable exits, solvable puzzles, safe spawn points and sufficient resources. Randomness must never create an unwinnable run.

## Death and progression

Hybrid permadeath: death ends the current expedition and loses carried inventory, temporary resources and unsecured evidence. Secured evidence, permanent discoveries, unlocked hotel areas and persistent story progress remain.

## Modes and narrative

- Story Expeditions, procedural Nightmare Expeditions and Endless Stay.

- Persistent mysteries, alternate endings, New Game Plus and optional daily shared challenges/secrets.

- Keep the explanation ambiguous: supernatural events, experiment, shared psychosis or another explanation may remain plausible.

- The Attendant recurs at reception/key management and may sometimes help the player.

# 5. First playable milestone — build this before the full game

The first milestone is a polished, testable vertical slice, not the entire hotel. It must prove the atmosphere, first-person interaction, stealth, one creature, puzzle flow, death/restart and basic performance.

- One exterior arrival view and a small hotel entrance.

- One lobby/reception space with the visual identity established.

- One corridor with three accessible doors.

- Room 312 — The Nursery: a child bedroom, locked door, sounds in walls, three collectible objects, a second exit that appears, and a photograph of the player in the lobby dated 1974.

- One Stiltwalker encounter with stalking, search, chase and escape behaviour.

- At least two hiding locations and one distraction tool.

- Basic interaction, inventory, three simple puzzles, evidence collection, death and restart.

- A minimal audio pass: blizzard exterior, room tone, footsteps, door sounds, distant knocks, creature movement and one authored scare cue.

# 6. Technical direction and constraints

- Engine target: Unreal Engine 5.x installed by the user. Detect the exact installed version before creating project files; do not assume a future or uninstalled version.

- Project type: First Person, C++ base with Blueprints for iteration and designer-facing tuning.

- Development environment: Visual Studio Community, Git, Blender and Claude Code. Avoid paid dependencies.

- PC is the first target. Design input abstraction and interaction components for keyboard/mouse and controller. Treat VR/Meta Quest as a later, separately profiled milestone.

- User has 16 GB RAM. Keep asset downloads, editor sessions, shader compilation and source builds manageable. Use scalable settings, modest texture resolutions and avoid compiling the entire engine from source.

- Use Nanite/Lumen only where supported and beneficial; profile rather than assume. Create LODs and collision intentionally. Quest will need a separate performance plan and likely different rendering features.

- Use Unreal's Enhanced Input, Gameplay Tags where useful, data assets/tables for tuning and modular actor/component architecture.

- Separate replicated physical world state from player-specific hallucination presentation when multiplayer is eventually implemented.

- Do not implement multiplayer, procedural generation, VR or a complex meta-progression system before the first vertical slice works.

# 7. Free asset reference library — curated starter set

These are the specific starting references selected for the first slice. The user may not have downloaded them yet. Before use, inspect the actual downloaded file and the live listing. Do not infer that an asset is free or commercially usable merely because it appears in this document.

## A. Fab / Unreal Engine package

**Cigar Room Environment — Hane Studios —** [<u>https://www.fab.com/listings/4da78da6-44b3-4adf-8883-219fe17b44d4</u>](https://www.fab.com/listings/4da78da6-44b3-4adf-8883-219fe17b44d4)  
Purpose: A free Unreal Engine interior package listing that describes 39 meshes and an included room: sofa, armchair, table, cabinet, drink cases, bookcase, books, lamps and small props. Use as a source of modular vintage-style interior pieces, not as the final hotel design.  
Licence/availability: The listing currently displays Free and Add to My Library. Fab supports different licence types; inspect the actual EULA and licence shown when acquiring. User must accept it. Do not assume all Fab free listings have identical rights.  
Install/use: Acquire through the official Fab page/integration after user approval. Add to My Library; then add/import to the Unreal project using the Fab integration. Keep a record of the acquired licence and package version.

## B. Poly Haven models

**Mid Century Lounge Chair — Kuutti Siitonen —** [<u>https://polyhaven.com/a/mid_century_lounge_chair</u>](https://polyhaven.com/a/mid_century_lounge_chair)  
Purpose: Retro lounge seating with wood shell and worn leather cushions; suitable for lobby/lounge dressing.  
Licence/availability: Poly Haven states all assets are CC0, including commercial use, with no attribution required. Recheck the asset page and save a licence record.  
Install/use: Download FBX or glTF at 2K where possible, including texture maps. Extract to SourceAssets/PolyHaven/Mid_Century_Lounge_Chair; import the model and maps into Unreal.

**Vintage Day Bed — Aron Łyczek —** [<u>https://polyhaven.com/a/vintage_day_bed</u>](https://polyhaven.com/a/vintage_day_bed)  
Purpose: A worn carved-wood day bed with aged fabric; useful for guest rooms and the Nursery as a visual reference, subject to suitability.  
Licence/availability: Poly Haven states all assets are CC0, including commercial use, with no attribution required. Recheck the asset page and save a licence record.  
Install/use: Download FBX or glTF at 2K where possible, including texture maps. Extract to SourceAssets/PolyHaven/Vintage_Day_Bed; import the model and maps into Unreal.

Additional Poly Haven model browsing: https://polyhaven.com/models and furniture: https://polyhaven.com/models/furniture. Search for a vintage radio, television, suitcase, wooden stool, wall clock, luggage cart/tool cart, brass/metal props and lamps. Select only individual assets whose page confirms suitability and licence.

## C. ambientCG PBR materials

**Carpet 001 —** [<u>https://ambientcg.com/view?id=Carpet001</u>](https://ambientcg.com/view?id=Carpet001)  
Use: A neutral carpet source; tint or layer with a custom burgundy/ochre pattern rather than leaving it generic grey.  
Licence: ambientCG states assets are CC0, including commercial use without attribution. Choose 2K JPG ZIP for the first pass; avoid 8K on the user's 16 GB system.

**Carpet 012 —** [<u>https://ambientcg.com/view?id=Carpet012</u>](https://ambientcg.com/view?id=Carpet012)  
Use: Dark blue carpet source; use as a material study or recolour toward the game's palette.  
Licence: ambientCG states assets are CC0, including commercial use without attribution. Choose 2K JPG ZIP for the first pass; avoid 8K on the user's 16 GB system.

**Wood 005 —** [<u>https://ambientcg.com/view?id=Wood005</u>](https://ambientcg.com/view?id=Wood005)  
Use: Light brown wood surface for trim and furniture studies.  
Licence: ambientCG states assets are CC0, including commercial use without attribution. Choose 2K JPG ZIP for the first pass; avoid 8K on the user's 16 GB system.

**Wood 007 —** [<u>https://ambientcg.com/view?id=Wood007</u>](https://ambientcg.com/view?id=Wood007)  
Use: Dark smooth wood surface for walnut/mahogany-inspired interiors.  
Licence: ambientCG states assets are CC0, including commercial use without attribution. Choose 2K JPG ZIP for the first pass; avoid 8K on the user's 16 GB system.

ambientCG material library: https://ambientcg.com/list. Download the ZIP from the asset page, extract it into SourceAssets/Textures/\<AssetName\>, and import the relevant base colour, normal, roughness, ambient occlusion and height maps into Unreal as applicable. Build a correctly configured Material; do not blindly plug every map into arbitrary slots.

## D. Sonniss game audio bundle

**GDC 2026 Game Audio Bundle — Sonniss —** [<u>https://gdc.sonniss.com/</u>](https://gdc.sonniss.com/)  
Purpose: Official 7.47 GB+ free bundle containing 347+ sound-effect files. Use selectively for blizzard/wind, room tone, footsteps, doors, impacts, ambience, creature movement, breathing and environmental details. The bundle is a library, not a ready-made game soundtrack.  
Licence/availability: Sonniss states the bundle is royalty-free and commercially usable for media production, including games, with no attribution required. AI/ML training is prohibited. Do not redistribute the raw sound files as a standalone library. Read and preserve the full licence.  
Install/use: User downloads the five official ZIP files from the page. Extract to SourceAssets/Audio/Sonniss_GDC2026. Claude may inventory and select files but must not use the files for model training.

The official page lists these five downloads:

- Sonniss.com-GDC2026-GameAudioBundle1of5.zip

- Sonniss.com-GDC2026-GameAudioBundle2of5.zip

- Sonniss.com-GDC2026-GameAudioBundle3of5.zip

- Sonniss.com-GDC2026-GameAudioBundle4of5.zip

- Sonniss.com-GDC2026-GameAudioBundle5of5.zip

## E. Mixamo — optional character animation reference

**Mixamo —** [<u>https://www.mixamo.com/</u>](https://www.mixamo.com/)  
Purpose: Optional source for placeholder human characters, auto-rigging and basic human locomotion/idle animations. Not a creature animation solution for the Stiltwalker.  
Licence/availability: Mixamo is free to sign in and use, but verify the current Adobe/Mixamo terms for the intended game distribution and any included character assets before shipping. Do not assume every use or redistribution is unrestricted.  
Install/use: User signs in and manually downloads approved FBX animations. Store under SourceAssets/Animations/Mixamo. Retain terms and source details.

## F. General reference libraries

**Poly Haven textures —** [<u>https://polyhaven.com/textures</u>](https://polyhaven.com/textures)  
Use: CC0 PBR materials and surface references.

**Poly Haven HDRIs —** [<u>https://polyhaven.com/hdris</u>](https://polyhaven.com/hdris)  
Use: CC0 lighting and exterior environment reference; use modest resolution for iteration.

**Fab free Unreal assets —** [<u>https://www.fab.com/channels/unreal-engine?is_free=1</u>](https://www.fab.com/channels/unreal-engine?is_free=1)  
Use: Search only with Free filter and verify each listing's licence, format and price.

**Sonniss historical GDC archive —** [<u>https://sonniss.com/gameaudiogdc/</u>](https://sonniss.com/gameaudiogdc/)  
Use: Optional additional sound effects; do not bulk-download hundreds of GB. Search for specific needs.

# 8. Local folder structure and asset handling

Assume the project path only after confirming it with the user. Suggested Windows layout:

```text
D:\UnrealProjects\TheLastCheckIn\
├── TheLastCheckIn.uproject
├── SourceAssets\
│   ├── Fab\
│   ├── PolyHaven\
│   ├── Textures\
│   ├── Audio\
│   ├── Animations\
│   └── Licenses\
├── Content\
│   ├── _Core\
│   ├── Environment\
│   ├── Hotel\
│   ├── Furniture\
│   ├── Props\
│   ├── Materials\
│   ├── Audio\
│   ├── Characters\
│   ├── Creatures\
│   ├── UI\
│   └── Maps\
├── Config\
├── Source\
├── Docs\
├── CLAUDE.md
├── ASSET_INVENTORY.md
└── ASSET_LICENSES.md
```

Keep original downloaded ZIPs and extracted source files under SourceAssets. Import usable assets into the Unreal Content folder using Unreal's Content Browser, Fab integration or supported editor automation. Do not manually copy raw FBX/texture files into Content and assume they are imported. Do not commit bulky caches or generated folders such as Saved, Intermediate, DerivedDataCache or Binaries unless there is a specific reason. Configure .gitignore for Unreal before the first Git commit.

# 9. Asset selection and technical standards

- First-pass target: 1K/2K textures; use 4K only for hero assets where it visibly matters. Avoid 8K textures during the vertical slice.

- Prefer FBX or glTF for standalone models; prefer the Fab integration for native Unreal packages. Confirm scale, orientation, pivot, UVs, material slots and collision.

- For each imported asset, check texture maps, material setup, collision, scale, naming, LODs/Nanite suitability and performance impact.

- Use a coherent art pass: recolour, retexture and relight generic free assets so they fit the retro resort. Do not use assets unchanged if they visibly clash.

- Do not use reference preview images as game textures unless the source licence explicitly permits it. Download the actual asset files.

- Create original custom assets for the hotel's unique architecture, signage, Attendant, Stiltwalker, Shear, Hollow Guests and key story props where free assets do not fit.

- Avoid unlicensed logos, brand marks, recognizable copyrighted designs and real-world trademarks in visible props.

# 10. Claude's implementation roadmap

**Milestone 0 — Environment verification:** Confirm installed Unreal version, Visual Studio C++ toolchain, Git, Blender and Claude Code. Verify disk space and actual project location. Do not create a project until engine installation is complete.

**Milestone 1 — Repository and project baseline:** Create or inspect a C++ First Person project. Configure Unreal .gitignore, private remote repository, main branch protection/branch workflow and CLAUDE.md. Build once and prove a clean baseline.

**Milestone 2 — Core interaction:** Implement Enhanced Input, interactable interface/component, interaction prompt, doors, pickup, simple inventory and save/checkpoint foundation. Keep Blueprints available for tuning.

**Milestone 3 — Greybox lobby and corridor:** Build simple modular geometry and collision first. Establish scale, navigation, door logic, lighting zones and basic atmosphere before importing many assets.

**Milestone 4 — Art and audio pass:** Import the selected Fab, Poly Haven and ambientCG assets; build consistent materials; add restrained audio layers. Track provenance and licence data.

**Milestone 5 — Room 312 puzzle:** Implement three object collection tasks, clue flow, locked door, audio clues, impossible second exit and the dated photograph discovery. Test all puzzle states.

**Milestone 6 — Stiltwalker prototype:** Create original greybox creature rig/mesh placeholder, AI state machine, perception, stalking, search, attack, chase, hiding detection and fair escape conditions. Replace placeholder art later.

**Milestone 7 — Death/restart and polish:** Implement expedition failure, carried inventory loss, persistent evidence, restart flow, performance profiling, accessibility options and packaged PC test build.

**Later — expansion:** Only after vertical slice quality: more creatures, more rooms, procedural expeditions, co-op replication, VR/Quest profile, additional modes and endings.

# 11. Required documentation and acceptance criteria

- CLAUDE.md: project conventions, build/test commands, folder structure, safety rules and workflow.

- README.md: how to open, build, run and package the project.

- ASSET_INVENTORY.md: every source asset, local path, type, size, intended use and import status.

- ASSET_LICENSES.md: creator, URL, licence name/version, commercial-use status, attribution, restrictions, date verified and evidence/reference.

- DECISIONS.md: important design/technical decisions and reasons.

- CHANGELOG.md: meaningful implementation changes.

- The vertical slice is accepted only when it opens, builds, runs and can be completed from start to death/restart without a blocking defect.

# 12. First instruction Claude should execute

Begin with a read-only environment audit. Report:

- Whether Unreal Engine is installed and the exact version.

- Whether a TheLastCheckIn project already exists and its exact path.

- Whether Visual Studio has the required C++ game-development components.

- Whether Git is installed, whether the folder is already a repository, and the current branch/status/remote.

- Whether Claude Code can read/write the intended project directory.

- Which of the asset folders and actual downloads exist locally.

- Available disk space on the project drive.

Do not start implementing gameplay until the audit is complete and the user confirms the project path and engine version. Then propose the smallest next action and wait for approval where required.

# 13. Licence and copyright safeguards

- This document is not legal advice. Verify the live licence terms for every asset before shipping.

- Fab listings can use different licence types. A free price does not automatically mean CC0 or unrestricted redistribution. Review the actual listing/EULA at acquisition.

- Poly Haven and ambientCG currently state their libraries are CC0. Retain source URL and a dated record anyway.

- Sonniss GDC bundle is commercially usable for media production but prohibits AI/ML training; do not redistribute raw audio as a standalone library.

- Mixamo terms and asset eligibility must be checked for the exact intended distribution/use.

- Do not feed third-party assets into generative AI training or asset-generation workflows unless the relevant licence explicitly permits it.

- Never package raw source asset libraries as a separate downloadable product. Ship only the assets embedded in the game in a manner allowed by their licences.

# 14. Source links and verification references

- [<u>Fab Cigar Room Environment listing</u>](https://www.fab.com/listings/4da78da6-44b3-4adf-8883-219fe17b44d4)

- [<u>Fab licences and pricing (Epic documentation)</u>](https://dev.epicgames.com/documentation/fab/licenses-and-pricing-in-fab)

- [<u>Fab acquisition and download documentation</u>](https://dev.epicgames.com/documentation/fab/purchasing-and-downloading-assets-in-fab)

- [<u>Poly Haven licence</u>](https://polyhaven.com/license)

- [<u>Poly Haven Mid Century Lounge Chair</u>](https://polyhaven.com/a/mid_century_lounge_chair)

- [<u>Poly Haven Vintage Day Bed</u>](https://polyhaven.com/a/vintage_day_bed)

- [<u>ambientCG Carpet 001</u>](https://ambientcg.com/view?id=Carpet001)

- [<u>ambientCG Carpet 012</u>](https://ambientcg.com/view?id=Carpet012)

- [<u>ambientCG Wood 005</u>](https://ambientcg.com/view?id=Wood005)

- [<u>ambientCG Wood 007</u>](https://ambientcg.com/view?id=Wood007)

- [<u>Sonniss GDC 2026 bundle and licence</u>](https://gdc.sonniss.com/)

- [<u>Mixamo</u>](https://www.mixamo.com/)

END OF MASTER HANDOFF
