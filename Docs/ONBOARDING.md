# KAMRA: onboarding (making the first night readable)

Robin, 8 Dec 2026: the story and the purpose of the stay were never seen, mission objects were hard to spot, the
inventory and controls were undiscoverable, the notebook listed pages never read, and the fuse hunt was too obscure.

## The start of the game

1. Launch (or Play in the editor on `L_Hotel`): a loading plate, then the title level.
2. The opening credits, then a loading plate (`UKamraLoadingScreen::ShowPlate`), then the menu. The menu ignores
   input while a plate is up.
3. Check In: the backstory intro (`Docs/INTRO.md`), a loading plate, the drive, Night 1.
4. Two seconds after you arrive: a **controls panel** (left of centre) that fades after about 18 s
   (`AKamraHUD::ShowControlsHint`). It switches to controller names if you use a pad.

Every level change goes through `UKamraLoadingScreen::OpenLevel`, so it always shows a plate.

## Controls page

Pause (or the title's Guest Services) > **Controls**: every action, keyboard and mouse beside controller
(`FKamraMenu::MakeControlsPage`).

## Inventory

- **Tab / d-pad up** opens the carried list (it was always there, but nothing said so).
- Pause > **What you carry**: the same as a page, with descriptions.
- Fuses are counted, not carried as items: both views list "Ceramic fuses: n of 3" until the power is on.

## The notebook

It lists only pages you have opened and read yourself (`Read_<doc>` discoveries, written by `KamraReadDocument`).
Pages marked found by QA shortcuts or earlier stays no longer appear. New Game and a fresh editor stay clear them.

## The power (Night 1)

- **A note on the front desk** ("Note on the front desk", document `PowerNote`, chapter -4: not counted for the
  secret ending), with a small candle glow. It says plainly: the fuse box is in the service corridor (through the
  ballroom, the door in the far wall on the right by the bar, turn right, beside the laundry door), and the three
  spares are in the kitchen dumbwaiter, laundry machine No. 3 and a book in the library.
- **The fuse box is unmissable**: hazard-yellow frame, steel door, MAIN FUSES / DANGER - 440 V lettering, three fuse
  windows that turn brass as you find fuses, a black lever, a red lamp (warm once the power is on), and a caged work
  light making a small pool of light in the dark corridor. Added at run time (`AKamraPuzzle::DressFuseBox`), so
  `L_Hotel` does not need rebuilding.
- **The guide** (under the night's note) now leads: read the note > find the fuses (n/3, with a marker towards the
  nearest one) > put them in the yellow fuse box > then the key to Room 312.
