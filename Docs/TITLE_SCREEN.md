# KAMRA — Title Screen Design

Status: **approved concept, not yet built.** Build a greybox version when Robin asks, otherwise in Milestone 7.

## Goal

Very unsettling, **not cliché**. The dread comes from a place that is warm, elegant and quietly *wrong*, not from gore or noise. It should feel like you've arrived at the front desk after midnight and the hotel has been expecting you.

### Banned (these read as stock horror)
- Blood, drips, scratches, claw marks, cracked/"distressed" fonts
- Glitch/VHS text effects, chromatic aberration on the title, red-on-black
- Flickering "PRESS ANY KEY", screaming/stinger sounds, jump scares, a face in the dark
- Fog-and-full-moon, skulls, creepy dolls, generic haunted-house imagery
- Anything referencing *The Shining* (carpet hex pattern, twins, typewriter pages of one line, room 237, the hedge maze, the Overlook)

## The scene: "Night Desk"

A live, in-engine 3D scene, not a static image.

- **Camera:** first-person height, standing in front of the reception desk of the Hotel Kamra lobby. Very slow, almost imperceptible drift forward (about 1 cm/s). Disabled by the Reduce Motion setting.
- **Lighting:** one brass banker's lamp on the desk (warm 2700K) is the main light. The lobby falls off into deep walnut shadow. Behind the desk, tall windows show the blizzard in cold slate blue. The warm/cold split is the brief's palette.
- **Set dressing:** brass key cubbies behind the desk (numbered, one hook empty: **312**), a service bell, a leather guest register lying open, a rotary phone, a wall clock, dust visible in the lamp light.
- **The title:** **KAMRA** is gold-leaf lettering on the glass of the lobby's inner door, seen in reverse because we're inside. It's legible because it's mirrored into a mirror behind the desk. Restrained: antique gold, high-contrast 1970s hotel serif, generous letter-spacing, no effects. Subtitle below in small caps: *"Every guest is expected."*

## The menu: a registration card

The menu is a cream guest registration card lying on the desk, typed in a period typewriter face. The selected line gets a typed `X` in its box with a soft key-strike sound.

| Card line | Action |
|---|---|
| ☐ **Check In** | New game |
| ☐ **Return to Room ___** | Continue (shows the last room number, e.g. 312). Hidden if no save. |
| ☐ **Guest Services** | Settings / accessibility |
| ☐ **Depart** | Quit. Confirm with: *"The roads are closed tonight. Depart anyway?"* |

Footer of the card, typed: `ARRIVAL: __ / __ / 1974   DEPARTURE: ________   GUESTS: 1`
Departure is never filled in.

Confirming **Check In** rings the service bell once. The lamp dims, and the camera turns toward the elevator (transition into the game).

## The wrongness (the actual horror)

Subtle and persistent. Track a `TitleVisits` counter in the save game. Each time the player returns to the title screen, **one** detail has changed. Never more than one, never announced:

1. The wall clock's second hand occasionally ticks backwards once.
2. A new handwritten name appears in the open guest register.
3. The empty hook for 312 now has a key on it, or the key is gone again.
4. The service bell has moved a few centimetres.
5. The phone is off the hook. Faint room tone comes through the receiver.
6. After dying in-game: the registration card already has **Return to Room** ticked, in handwriting, not type.
7. Rare: in the mirror reflection behind the desk, a figure in a staff uniform stands where there was no one, and is gone if you move the mouse. (The Attendant. Never on first launch.)

Rules: never use the player's real OS username or personal data. Use only names the player entered in-game.

## Audio

- Room tone: large quiet lobby, faint HVAC hum.
- Wind pressing against the windows, low and steady.
- Wall clock tick. Every ~90 s it skips a single beat.
- UI: typewriter key-strike on selection, desk bell on confirm.
- No music on first launch. A sparse, low piano motif may appear only after the player has died once.

## Implementation notes (for Claude Code)

- Level `L_Title` (greybox first: BSP/primitive desk, cubbies, window planes, emissive lamp).
- `WBP_TitleMenu` (UMG) laid out as the card, rendered as a world-space widget on the desk, or as a screen-space overlay that matches its position if world-space input is awkward with controller.
- Full keyboard/mouse and controller navigation (Enhanced Input). Focus is clearly visible.
- `UKamraSaveGame` holds `TitleVisits`, `LastRoomNumber`, `HasDied`. Title variations are driven by a Data Table (`DT_TitleVariations`) so Robin can add/tune them.
- Fonts: free, commercial-use fonts only (e.g. OFL-licensed). Record each in `ASSET_LICENSES.md`.
- Performance: the title scene must stay light. One shadowed light, low-res snow particles, no Lumen requirement.
