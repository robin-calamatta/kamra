# KAMRA — Generated models manifest

Generated 2026-12-01 by `SourceAssets/Generated/Blender/kamra_export.py` (do not hand-edit the tables; re-run the script).
**Provenance:** every model and texture below is original work, modelled procedurally in Blender 5.3 (bpy/bmesh) for KAMRA.
No third-party models, textures, scans, AI generators or asset libraries were used. No logos or text from real brands.

60 meshes, 35666 triangles in total.

## Conventions

- **Units/axes:** metres in Blender, exported to FBX with `axis_forward=-Y`, `axis_up=Z`, `apply_scale_options=FBX_SCALE_UNITS`
  (1 m → 100 UU). Each asset's front faces **-Y**. Transforms are identity at export (nothing to apply).
- **Pivots:** the kit and floor furniture use the **bottom-left-back corner** (geometry in x ≥ 0, y ≤ 0, z ≥ 0), so pieces snap
  to a 50 cm grid with their back on a wall line. Exceptions are listed per row (hinge axes for doors, top centre for the
  chandelier, back centre for wall-hung items, bottom centre for tabletop pickups).
- **Walls:** 0.2 m thick; the wall's back face sits on the grid line (y = 0), the room face is at y = -0.2.
- **UV0:** world-scale box projection, 1 UV unit = 1 m, so tiling materials match across pieces. The photo window
  (`M_Photo_Placeholder`) and the blank plaque face are fitted 0–1 for a texture/decal. Let UE generate lightmap UVs (UV1).
- **Collision:** `UCX_<Mesh>_NN` convex hulls are inside each FBX — tick *Import Collision* (the default auto-detects UCX).
  Trims have no collision. Hollow pieces (wardrobe, reception desk, door walls) use several boxes so the player can enter or pass.
- **Smoothing:** face smoothing groups (`mesh_smooth_type=FACE`); round parts are smooth, everything else hard-edged.
- **Materials:** simple Principled BSDF placeholders named for UE slots (see below). Rebuild them as UE material
  instances; only base colour/roughness/metallic are meaningful.
- **Wardrobe:** carcass and the two doors are separate meshes so the doors can be animated. Interior 1.25 × 0.73 × 2.07 m
  fits the First Person template capsule (radius 0.34 m, height 1.92 m). The doors have louvred upper panels to peek through.
- **Door leaves:** place a leaf at frame-local `(0.0225, -0.07, 0)`; hinge is the leaf's pivot. Entrance pair: second leaf at
  `(1.9775, -0.125, 0)` rotated 180° about Z.
- **Room 312 second exit:** `SM_Nursery_SecretDoor` goes at `SM_Wall_4x3_TealPanel`-local `(1.6, -0.16, 0)`. Its room face is flush
  with the wall and the 3 mm seam falls in the gap between moulded panels, so it is hard to spot until it opens (+Y, into the passage).
- **Wall clock:** both hands share the clock's origin (dial centre); add them with zero offset and roll them about local Y.
  At rest they point to 12. The preview shows 3:12.
- **Stiltwalker:** `SM_Stiltwalker_Placeholder` is the static standing pose built from the `SM_Stilt_*` parts. Limb parts extend
  along local -Z from their upper joint (legs and claw); the head extends along -Y from the neck. Combined pose: pelvis at
  z = 1.80 m; hip sockets at pelvis + (±0.07, ±0.07, -0.02); each upper leg rises 0.45 m while splaying 0.45 m out to a knee
  joint; each lower leg runs from the knee to a spike tip on the ground 0.95 m from the centre (diagonals); claws hang from the
  shoulders (splayed 14° outward, pitched 8° back); head pitched 35° down. Original design: four stilt legs, two claw arms,
  faceless head. Not based on any existing creature.

## Models

| Asset | File | W × D × H (m) | Tris | Collision | Pivot | Intended use | Origin |
|---|---|---|---|---|---|---|---|
| `SM_Wall_4x3_Plain` | `SourceAssets/Generated/Models/Greybox/SM_Wall_4x3_Plain.fbx` | 4.00 × 0.20 × 3.00 | 12 | 1 UCX box | bottom-left-back corner (wall back plane at y=0, room face at y=-0.2) | Generic interior/exterior wall run | original, made in Blender for KAMRA |
| `SM_Wall_2x3_Plain` | `SourceAssets/Generated/Models/Greybox/SM_Wall_2x3_Plain.fbx` | 2.00 × 0.20 × 3.00 | 12 | 1 UCX box | bottom-left-back corner (wall back plane at y=0, room face at y=-0.2) | Half-length wall filler | original, made in Blender for KAMRA |
| `SM_Wall_4x3_Door` | `SourceAssets/Generated/Models/Greybox/SM_Wall_4x3_Door.fbx` | 4.00 × 0.20 × 3.00 | 44 | 3 UCX boxes | bottom-left-back corner (wall back plane at y=0, room face at y=-0.2) | Corridor/guest-room wall with a 1 x 2.2 m door opening | original, made in Blender for KAMRA |
| `SM_Wall_4x3_DoubleDoor` | `SourceAssets/Generated/Models/Greybox/SM_Wall_4x3_DoubleDoor.fbx` | 4.00 × 0.20 × 3.00 | 44 | 3 UCX boxes | bottom-left-back corner (wall back plane at y=0, room face at y=-0.2) | Hotel entrance wall, 2 x 2.5 m opening | original, made in Blender for KAMRA |
| `SM_Wall_4x3_Window` | `SourceAssets/Generated/Models/Greybox/SM_Wall_4x3_Window.fbx` | 4.00 × 0.20 × 3.00 | 64 | 4 UCX boxes | bottom-left-back corner (wall back plane at y=0, room face at y=-0.2) | Wall with a 2 x 1.5 m window, sill at 1 m | original, made in Blender for KAMRA |
| `SM_Floor_4x4` | `SourceAssets/Generated/Models/Greybox/SM_Floor_4x4.fbx` | 4.00 × 4.00 × 0.10 | 12 | 1 UCX box | top surface, left-back corner | Floor tile (lobby/room) | original, made in Blender for KAMRA |
| `SM_Floor_2x2` | `SourceAssets/Generated/Models/Greybox/SM_Floor_2x2.fbx` | 2.00 × 2.00 × 0.10 | 12 | 1 UCX box | top surface, left-back corner | Floor tile (corridor) | original, made in Blender for KAMRA |
| `SM_Ceiling_4x4` | `SourceAssets/Generated/Models/Greybox/SM_Ceiling_4x4.fbx` | 4.00 × 4.00 × 0.10 | 12 | 1 UCX box | bottom (visible) surface, left-back corner | Ceiling tile, place at z=3 m | original, made in Blender for KAMRA |
| `SM_Wall_Corner` | `SourceAssets/Generated/Models/Greybox/SM_Wall_Corner.fbx` | 0.20 × 0.20 × 3.00 | 12 | 1 UCX box | bottom-left-back corner | Outer-corner filler where two walls meet | original, made in Blender for KAMRA |
| `SM_DoorFrame_1x2p2` | `SourceAssets/Generated/Models/Greybox/SM_DoorFrame_1x2p2.fbx` | 1.16 × 0.24 × 2.28 | 336 | 3 UCX boxes | opening bottom-left corner on wall back plane (y=0) | Frame for SM_Wall_4x3_Door opening (place at wall x=1.5). Clear opening 0.96 x 2.18 m. Place the leaf at frame-local (0.0225, -0.07, 0). | original, made in Blender for KAMRA |
| `SM_DoorFrame_2x2p5` | `SourceAssets/Generated/Models/Greybox/SM_DoorFrame_2x2p5.fbx` | 2.16 × 0.24 × 2.58 | 336 | 3 UCX boxes | opening bottom-left corner on wall back plane (y=0) | Frame for SM_Wall_4x3_DoubleDoor opening (place at wall x=1.0). Clear opening 1.96 x 2.48 m. Place the leaf at frame-local (0.0225, -0.07, 0). | original, made in Blender for KAMRA |
| `SM_Door_Leaf` | `SourceAssets/Generated/Models/Greybox/SM_Door_Leaf.fbx` | 0.95 × 0.23 × 2.17 | 776 | 1 UCX box | hinge axis: left-back edge, bottom | Guest-room door leaf (animate yaw about pivot). Panelled walnut leaf, brass knobs both sides, peephole, kick plate. Hinge on the left edge. | original, made in Blender for KAMRA |
| `SM_Door_Leaf_Entrance` | `SourceAssets/Generated/Models/Greybox/SM_Door_Leaf_Entrance.fbx` | 0.98 × 0.21 × 2.47 | 296 | 1 UCX box | hinge axis: left-back edge, bottom | Entrance double-door leaf (use two, mirror one). Entrance leaf with frosted glass and brass push bars. Hinge on the left edge. | original, made in Blender for KAMRA |
| `SM_WindowFrame_2x1p5` | `SourceAssets/Generated/Models/Greybox/SM_WindowFrame_2x1p5.fbx` | 2.12 × 0.26 × 1.53 | 128 | 1 UCX box | opening bottom-left corner on wall back plane (y=0) | Frame, mullions, glass and sill for SM_Wall_4x3_Window (place at wall (1, 0, 1)) | original, made in Blender for KAMRA |
| `SM_Stair_1p5x5` | `SourceAssets/Generated/Models/Greybox/SM_Stair_1p5x5.fbx` | 1.50 × 5.00 × 3.00 | 240 | 1 UCX ramp | bottom-left-back corner (top landing edge at y=0) | One-storey straight stair (3 m rise). 20 steps, 150 mm rise / 250 mm going. Collision is a smooth ramp. | original, made in Blender for KAMRA |
| `SM_Column_Round` | `SourceAssets/Generated/Models/Greybox/SM_Column_Round.fbx` | 0.50 × 0.50 × 3.00 | 328 | 1 UCX box | bottom-left-back corner of 0.5 m footprint | Lobby column, marble shaft with brass rings | original, made in Blender for KAMRA |
| `SM_Trim_Baseboard_4m` | `SourceAssets/Generated/Models/Greybox/SM_Trim_Baseboard_4m.fbx` | 4.00 × 0.02 × 0.15 | 20 | none (decorative) | bottom-left-back (against wall) | Baseboard, place on wall room face. No collision (decorative trim). | original, made in Blender for KAMRA |
| `SM_Trim_Baseboard_1p5m` | `SourceAssets/Generated/Models/Greybox/SM_Trim_Baseboard_1p5m.fbx` | 1.50 × 0.02 × 0.15 | 20 | none (decorative) | bottom-left-back (against wall) | Baseboard, place on wall room face. No collision (decorative trim). | original, made in Blender for KAMRA |
| `SM_Trim_Crown_4m` | `SourceAssets/Generated/Models/Greybox/SM_Trim_Crown_4m.fbx` | 4.00 × 0.14 × 0.14 | 32 | none (decorative) | top-left-back (place at ceiling height) | Crown moulding at wall/ceiling join. No collision (decorative trim). | original, made in Blender for KAMRA |
| `SM_ReceptionDesk` | `SourceAssets/Generated/Models/Furniture/SM_ReceptionDesk.fbx` | 3.06 × 0.86 × 1.10 | 212 | 4 UCX boxes | bottom-left-back corner (back against wall at y=0) | Lobby reception counter (guests at -Y, staff side at +Y). Hollow behind the counter so the player can walk round it. | original, made in Blender for KAMRA |
| `SM_KeyCubbyWall` | `SourceAssets/Generated/Models/Furniture/SM_KeyCubbyWall.fbx` | 1.54 × 0.27 × 1.24 | 1592 | 1 UCX box | bottom-left-back corner | Wall-mounted pigeonhole key rack behind reception (mount ~1.0 m up). 6 x 5 cells with brass number plates and diamond key fobs; the top-row third hook is left empty. | original, made in Blender for KAMRA |
| `SM_DeskBell` | `SourceAssets/Generated/Models/Props/SM_DeskBell.fbx` | 0.10 × 0.10 × 0.09 | 660 | 1 UCX box | bottom centre | Reception counter bell | original, made in Blender for KAMRA |
| `SM_RotaryPhone` | `SourceAssets/Generated/Models/Props/SM_RotaryPhone.fbx` | 0.28 × 0.24 × 0.14 | 844 | 1 UCX box | bottom centre | Reception / guest-room desk phone (original design) | original, made in Blender for KAMRA |
| `SM_LuggageCart` | `SourceAssets/Generated/Models/Furniture/SM_LuggageCart.fbx` | 1.10 × 0.60 × 1.87 | 1392 | 3 UCX boxes | bottom-left-back corner (back against wall at y=0) | Bell-desk luggage cart / pushable cover | original, made in Blender for KAMRA |
| `SM_Armchair` | `SourceAssets/Generated/Models/Furniture/SM_Armchair.fbx` | 0.86 × 0.85 × 0.90 | 1140 | 2 UCX boxes | bottom-left-back corner (back against wall at y=0) | Lobby lounge armchair (mustard upholstery, walnut base) | original, made in Blender for KAMRA |
| `SM_WallSconce` | `SourceAssets/Generated/Models/Lighting/SM_WallSconce.fbx` | 0.20 × 0.25 × 0.29 | 668 | 1 UCX box | back centre of wall plate (wall plane y=0) | Corridor/lobby wall light (add a warm point light in UE ~(0,-15,15) cm) | original, made in Blender for KAMRA |
| `SM_Chandelier` | `SourceAssets/Generated/Models/Lighting/SM_Chandelier.fbx` | 0.88 × 0.88 × 1.01 | 3400 | 1 UCX box | top centre (ceiling mount, hangs down -Z) | Lobby chandelier, 8 candle arms with glass drops. Diameter 0.9 m, drop 1.0 m. Add a warm point light at the body in UE. | original, made in Blender for KAMRA |
| `SM_GuestBed` | `SourceAssets/Generated/Models/Furniture/SM_GuestBed.fbx` | 1.50 × 2.10 × 1.15 | 1472 | 3 UCX boxes | bottom-left-back corner (headboard at y=0) | Guest-room double bed; 0.28 m clearance underneath for an under-bed hide | original, made in Blender for KAMRA |
| `SM_Nightstand` | `SourceAssets/Generated/Models/Furniture/SM_Nightstand.fbx` | 0.52 × 0.43 × 0.56 | 240 | 1 UCX box | bottom-left-back corner (back against wall at y=0) | Guest-room bedside table (drawer + open shelf) | original, made in Blender for KAMRA |
| `SM_Wardrobe` | `SourceAssets/Generated/Models/Furniture/SM_Wardrobe.fbx` | 1.34 × 0.80 × 2.22 | 432 | 5 UCX boxes | bottom-left-back corner (back against wall at y=0) | Guest-room wardrobe - player hiding spot (doors are separate meshes). Interior 1.25 w x 0.73 d x 2.07 h m fits the template capsule (r 0.34, h 1.92). Doors: place at (0,-0.75,0.1) and (1.3,-0.75,0.1). | original, made in Blender for KAMRA |
| `SM_Wardrobe_Door_L` | `SourceAssets/Generated/Models/Furniture/SM_Wardrobe_Door_L.fbx` | 0.65 × 0.08 × 2.07 | 452 | 1 UCX box | hinge axis (left-back edge, bottom) | Wardrobe left door with louvred upper panel (player can peek out) | original, made in Blender for KAMRA |
| `SM_Wardrobe_Door_R` | `SourceAssets/Generated/Models/Furniture/SM_Wardrobe_Door_R.fbx` | 0.65 × 0.08 × 2.07 | 452 | 1 UCX box | hinge axis (right-back edge, bottom) | Wardrobe right door with louvred upper panel (player can peek out) | original, made in Blender for KAMRA |
| `SM_Crib` | `SourceAssets/Generated/Models/Furniture/SM_Crib.fbx` | 1.31 × 0.71 × 1.06 | 2060 | 1 UCX box | bottom-left-back corner (back against wall at y=0) | Room 312 nursery cot (cream-painted, spindle sides) | original, made in Blender for KAMRA |
| `SM_ToyShelf` | `SourceAssets/Generated/Models/Furniture/SM_ToyShelf.fbx` | 1.02 × 0.31 × 1.11 | 1312 | 1 UCX box | bottom-left-back corner (back against wall at y=0) | Room 312 toy shelf with static toys. Toys are baked in as dressing; collectible toys are separate SM_Toy_* meshes. | original, made in Blender for KAMRA |
| `SM_Toy_SpinningTop` | `SourceAssets/Generated/Models/Props/SM_Toy_SpinningTop.fbx` | 0.12 × 0.12 × 0.11 | 360 | 1 UCX box | bottom centre | Room 312 collectible: wooden spinning top | original, made in Blender for KAMRA |
| `SM_Toy_Block` | `SourceAssets/Generated/Models/Props/SM_Toy_Block.fbx` | 0.06 × 0.06 × 0.06 | 92 | 1 UCX box | bottom centre | Room 312 collectible: painted toy block (blank inset faces for decals) | original, made in Blender for KAMRA |
| `SM_Toy_MusicBox` | `SourceAssets/Generated/Models/Props/SM_Toy_MusicBox.fbx` | 0.20 × 0.12 × 0.09 | 148 | 1 UCX box | bottom centre | Room 312 collectible: small wind-up music box | original, made in Blender for KAMRA |
| `SM_PictureFrame` | `SourceAssets/Generated/Models/Props/SM_PictureFrame.fbx` | 0.42 × 0.03 × 0.32 | 238 | 1 UCX box | back centre (wall plane y=0) | Framed photograph (Room 312 clue: the 1974 lobby photo). Photo face UVs are 0-1.. Photo window 0.26 x 0.19 m, material slot M_Photo_Placeholder, UV fitted 0-1 for a photo texture. | original, made in Blender for KAMRA |
| `SM_RoomNumberPlaque_310` | `SourceAssets/Generated/Models/Props/SM_RoomNumberPlaque_310.fbx` | 0.16 × 0.01 × 0.07 | 202 | 1 UCX box | back centre (wall plane y=0) | Brass room-number plaque 310. Raised brass numerals of an original segmented design. | original, made in Blender for KAMRA |
| `SM_RoomNumberPlaque_311` | `SourceAssets/Generated/Models/Props/SM_RoomNumberPlaque_311.fbx` | 0.16 × 0.01 × 0.07 | 154 | 1 UCX box | back centre (wall plane y=0) | Brass room-number plaque 311. Raised brass numerals of an original segmented design. | original, made in Blender for KAMRA |
| `SM_RoomNumberPlaque_312` | `SourceAssets/Generated/Models/Props/SM_RoomNumberPlaque_312.fbx` | 0.16 × 0.01 × 0.07 | 190 | 1 UCX box | back centre (wall plane y=0) | Brass room-number plaque 312. Raised brass numerals of an original segmented design. | original, made in Blender for KAMRA |
| `SM_RoomNumberPlaque_Blank` | `SourceAssets/Generated/Models/Props/SM_RoomNumberPlaque_Blank.fbx` | 0.16 × 0.01 × 0.07 | 46 | 1 UCX box | back centre (wall plane y=0) | Brass room-number plaque (blank enamel face, UV 0-1 for a decal) | original, made in Blender for KAMRA |
| `SM_RoomKey` | `SourceAssets/Generated/Models/Props/SM_RoomKey.fbx` | 0.15 × 0.07 × 0.01 | 304 | 1 UCX box | bottom centre of key bow | Brass room key with diamond fob (pickup) | original, made in Blender for KAMRA |
| `SM_GlassBottle` | `SourceAssets/Generated/Models/Props/SM_GlassBottle.fbx` | 0.07 × 0.07 × 0.28 | 440 | 1 UCX hull | bottom centre | Throwable distraction: pick up, throw, shatters on impact (VFX/SFX in UE). 0.28 m tall, plain unlabelled green glass. Simulate physics; mass ~0.4 kg. | original, made in Blender for KAMRA |
| `SM_BankersLamp` | `SourceAssets/Generated/Models/Lighting/SM_BankersLamp.fbx` | 0.27 × 0.19 × 0.42 | 1292 | 2 UCX boxes | bottom centre | Reception-desk banker's lamp; title-screen key light (add a warm spot/point light in UE). Brass base and stem, green glass shade with opal lining, two emissive bulbs. Light origin ~(0, -0.04, 0.33). | original, made in Blender for KAMRA |
| `SM_GuestRegister` | `SourceAssets/Generated/Models/Props/SM_GuestRegister.fbx` | 0.49 × 0.36 × 0.04 | 276 | 1 UCX box | bottom centre (spine at x=0) | Open leather guest register on the reception counter (interactable: read entries). 0.49 x 0.33 m open spread, oxblood leather covers, cream pages, burgundy ribbon and a pen. Page tops use world-scale UVs; overlay handwriting as a decal. | original, made in Blender for KAMRA |
| `SM_WallClock` | `SourceAssets/Generated/Models/Props/SM_WallClock.fbx` | 0.36 × 0.06 × 0.36 | 1584 | 1 UCX box | back centre (wall plane y=0, clock centre at x=0, z=0) | Lobby/corridor wall clock, 1970s walnut rim. Hands are separate meshes.. 0.36 m diameter. Hang so the centre is ~2.1 m up. Hands go at the clock origin with no offset. | original, made in Blender for KAMRA |
| `SM_WallClock_HandHour` | `SourceAssets/Generated/Models/Props/SM_WallClock_HandHour.fbx` | 0.02 × 0.00 × 0.09 | 72 | none (decorative) | clock centre (same origin as SM_WallClock); points to 12 at rest | Clock hand (animate roll about the dial axis, local Y). Positive rotation about Blender +Y turns it clockwise seen from the front; check the sign once in UE. No collision. | original, made in Blender for KAMRA |
| `SM_WallClock_HandMinute` | `SourceAssets/Generated/Models/Props/SM_WallClock_HandMinute.fbx` | 0.02 × 0.00 × 0.13 | 72 | none (decorative) | clock centre (same origin as SM_WallClock); points to 12 at rest | Clock hand (animate roll about the dial axis, local Y). Positive rotation about Blender +Y turns it clockwise seen from the front; check the sign once in UE. No collision. | original, made in Blender for KAMRA |
| `SM_Wall_4x3_TealPanel` | `SourceAssets/Generated/Models/Greybox/SM_Wall_4x3_TealPanel.fbx` | 4.00 × 0.22 × 3.00 | 620 | 3 UCX boxes | bottom-left-back corner (wall back plane at y=0, room face at y=-0.2) | Room 312 nursery wall with panel mouldings hiding the secret door seam. Opening 0.806 x 2.003 m at x=1.597 filled by SM_Nursery_SecretDoor (place it at wall-local (1.6, -0.16, 0)); the 3 mm seam lines up with the gaps between moulded panels. Has its own painted skirting, so no SM_Trim_Baseboard here. Back face is plaster (the hidden passage side). | original, made in Blender for KAMRA |
| `SM_Nursery_SecretDoor` | `SourceAssets/Generated/Models/Greybox/SM_Nursery_SecretDoor.fbx` | 0.80 × 0.08 × 2.00 | 440 | 1 UCX box | hinge axis: left-back edge, bottom (like SM_Door_Leaf) | Room 312 "second exit": flush hidden door that appears in the teal panelled wall. 0.8 x 2.0 x 0.04 m. No hardware on the room side; a brass ring pull on the passage side. Opens away from the nursery (+Y) about its pivot. | original, made in Blender for KAMRA |
| `SM_EntranceCanopy` | `SourceAssets/Generated/Models/Exterior/SM_EntranceCanopy.fbx` | 4.01 × 3.01 × 4.35 | 2012 | 3 UCX boxes | bottom-left-back corner (back against the facade at y=0, ground z=0) | Hotel entrance canopy on two brass posts (exterior arrival view). 4 x 3 m, underside at 2.85 m. Centre it on SM_Wall_4x3_DoubleDoor (same 4 m width). Six emissive soffit downlights, snow cap on top, tie rods anchor to the facade at 4.25 m. No signage or lettering. | original, made in Blender for KAMRA |
| `SM_SnowDrift_A` | `SourceAssets/Generated/Models/Exterior/SM_SnowDrift_A.fbx` | 2.99 × 1.55 × 0.59 | 480 | 1 UCX hull | bottom centre (ground z=0; rim sinks 4 cm below) | Low snow drift against walls, posts and the canopy. 2.8 x 1.5 x 0.55 m wind-sculpted mound, open underneath. Convex collision; rotate/scale freely. | original, made in Blender for KAMRA |
| `SM_SnowDrift_B` | `SourceAssets/Generated/Models/Exterior/SM_SnowDrift_B.fbx` | 1.74 × 1.16 × 0.36 | 480 | 1 UCX hull | bottom centre (ground z=0; rim sinks 4 cm below) | Small snow drift / scatter mound. 1.7 x 1.1 x 0.32 m wind-sculpted mound, open underneath. Convex collision; rotate/scale freely. | original, made in Blender for KAMRA |
| `SM_Stiltwalker_Placeholder` | `SourceAssets/Generated/Models/Creature/SM_Stiltwalker_Placeholder.fbx` | 1.34 × 1.44 × 2.65 | 4524 | 11 UCX hulls | bottom centre (between the four spike tips), front -Y | Static greybox Stiltwalker in its standing pose (silhouette, scale and blockout reference). ~2.6 m tall, 1.9 m leg span. Four stilt legs (hip -> high knee -> spike tip), hunched narrow torso, small faceless elongated head, two three-segment arms ending in three hooked talons. Assembled from the SM_Stilt_* parts; see the manifest for the joint offsets. | original, made in Blender for KAMRA |
| `SM_Stilt_Torso` | `SourceAssets/Generated/Models/Creature/SM_Stilt_Torso.fbx` | 0.31 × 0.68 × 0.91 | 1376 | 1 UCX hull | pelvis centre (root; leg sockets at (+/-0.07, +/-0.07, -0.02), shoulders at (+/-0.11, -0.30, 0.56), neck at (0, -0.47, 0.60)) | Stiltwalker part for procedural animation. Torso root. Upright, front -Y. | original, made in Blender for KAMRA |
| `SM_Stilt_Head` | `SourceAssets/Generated/Models/Creature/SM_Stilt_Head.fbx` | 0.11 × 0.36 × 0.14 | 220 | 1 UCX hull | neck joint; head extends along -Y | Stiltwalker part for procedural animation. Faceless head. Combined pose pitches it down 35 deg. | original, made in Blender for KAMRA |
| `SM_Stilt_LegUpper` | `SourceAssets/Generated/Models/Creature/SM_Stilt_LegUpper.fbx` | 0.10 × 0.12 × 0.75 | 276 | 1 UCX hull | hip joint; segment extends along -Z, knee at (0, 0, -0.636) | Stiltwalker part for procedural animation. Use 4x. Combined pose: hip -> knee rises 0.45 m while splaying 0.45 m out. | original, made in Blender for KAMRA |
| `SM_Stilt_LegLower` | `SourceAssets/Generated/Models/Creature/SM_Stilt_LegLower.fbx` | 0.07 × 0.07 × 2.27 | 208 | 1 UCX hull | knee joint; segment extends along -Z, spike tip at (0, 0, -2.266) | Stiltwalker part for procedural animation. Use 4x. Includes two knuckle joints and the bone spike tip (foot contact point). | original, made in Blender for KAMRA |
| `SM_Stilt_Claw` | `SourceAssets/Generated/Models/Creature/SM_Stilt_Claw.fbx` | 0.12 × 0.66 × 1.51 | 496 | 1 UCX hull | shoulder joint; arm hangs along -Z, curling toward -Y | Stiltwalker part for procedural animation. Use 2x (mirror not needed). Joints at (0, -0.05, -0.62), (0, -0.32, -1.08), (0, -0.52, -1.30); three hooked talons at the end. | original, made in Blender for KAMRA |

## Placeholder materials (sRGB base colour)

| Slot | Base colour | Roughness | Metallic | Notes |
|---|---|---|---|---|
| `M_Bakelite_Oxblood` | #4A1218 | 0.25 | 0 | - |
| `M_Brass` | #B08D45 | 0.35 | 1 | - |
| `M_Carpet_Burgundy` | #6E1F2A | 0.95 | 0 | tex=T_Carpet_Geometric_1K.png |
| `M_Creature_Bone` | #CFC4B0 | 0.50 | 0 | - |
| `M_Creature_Skin` | #3A3430 | 0.60 | 0 | - |
| `M_Emissive_Bulb` | #FFD9A0 | 0.40 | 0 | emit=6.0 |
| `M_Enamel_Burgundy` | #6E1F2A | 0.30 | 0 | - |
| `M_Fabric_ForestGreen` | #2F4A35 | 0.90 | 0 | - |
| `M_Fabric_Mustard` | #C9962B | 0.90 | 0 | - |
| `M_Fabric_Sage` | #8E9C7E | 0.90 | 0 | - |
| `M_Glass_Frosted` | #DDE6E8 | 0.35 | 0 | alpha=0.35 |
| `M_Glass_Green` | #2F5A3A | 0.10 | 0 | alpha=0.8 |
| `M_Lampshade_Ivory` | #E9DCC0 | 0.80 | 0 | emit=0.15 |
| `M_Leather_Oxblood` | #4A1218 | 0.55 | 0 | - |
| `M_Linen_Ivory` | #EFE6D0 | 0.90 | 0 | - |
| `M_Marble_Cream` | #DDD3C0 | 0.20 | 0 | - |
| `M_Paint_Cream` | #D9CDB0 | 0.60 | 0 | - |
| `M_Paint_Ochre` | #B5762A | 0.60 | 0 | - |
| `M_Paint_Teal` | #3E6B68 | 0.60 | 0 | - |
| `M_Paper_Cream` | #E8DFC8 | 0.90 | 0 | - |
| `M_Photo_Placeholder` | #8C7A62 | 0.40 | 0 | - |
| `M_Plaster_Cream` | #E6DABE | 0.90 | 0 | - |
| `M_Plastic_Black` | #151313 | 0.30 | 0 | - |
| `M_Plastic_Ivory` | #EFE6D0 | 0.30 | 0 | - |
| `M_Rubber_Black` | #1A1A1A | 0.80 | 0 | - |
| `M_Snow` | #E9EEF2 | 0.70 | 0 | - |
| `M_Velvet_Burgundy` | #5E1A24 | 0.80 | 0 | - |
| `M_Wallpaper_Cream` | #E3D6B8 | 0.85 | 0 | tex=T_Wallpaper_Pattern_1K.png |
| `M_Wood_Walnut` | #4A2E1F | 0.55 | 0 | - |
| `M_Wood_WalnutDark` | #2E1B12 | 0.50 | 0 | - |

## Textures (original, 1024², seamless, 1 tile = 1 m)

| File | Use |
|---|---|
| `SourceAssets/Generated/Textures/T_Carpet_Geometric_1K.png` | Octagon-and-lozenge carpet in burgundy / mustard / forest green / ochre. Base colour for `M_Carpet_Burgundy`. |
| `SourceAssets/Generated/Textures/T_Wallpaper_Pattern_1K.png` | Cream wallpaper with paired ochre pinstripes and a small diamond motif. Base colour for `M_Wallpaper_Cream`. |

## Previews

`Docs/assets/previews/` — contact sheets (`preview_greybox_kit`, `preview_furniture`, `preview_props`, `preview_lighting`,
`preview_extras_props`, `preview_extras_kit`, `preview_stiltwalker`) and
three assembled vignettes (`preview_vignette_corridor`, `preview_vignette_lobby`, `preview_vignette_nursery`) built from
linked duplicates of the kit in `KAMRA_Assets.blend` (collections `VIG_*`, not exported).

## Not yet made (gaps)

- Exterior shell: roof/eaves, timber/stone facade trims, pine trees and the distant mountain backdrop (canopy and snow drifts exist).
- Lobby dressing beyond the hero props: sofa, coffee table, signage, rugs, plants, lounge lamps.
- Guest-room extras: desk + chair, TV/radio, bathroom fixtures, curtains.
- Room 312 specifics: in-wall sound emitter grille.
- Stiltwalker: the parts have no skeleton; the game animates the separate meshes. The claw is one rigid three-segment piece.
  If its joints must bend individually, split it into per-segment meshes.
- LODs (UE auto-LOD is fine for these counts), lightmap UVs (generate in UE), and baked normal/roughness maps.
