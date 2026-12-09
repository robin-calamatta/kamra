# The Memory Walk (the hedge maze)

What Robin asked for, 8 Dec 2026:
- "I wanted a hedge maze outside. Like a big one, and I never got it. It should be tall and lit up with only small torches, scary things around every corner, multiple ways out and things that chase you in the maze. There should be a mission in there and it should be big."
- "Walking around corners things should pop out and chase you for a second but not be able to hurt you too."
- "No, I want like a huge hedge maze, not a glass enclosed place with windows. I want the maze to be able to get lost in, weird stuff in it, maybe even a few doors in the walls to rooms with puzzles etc."
- "Make the middle of the maze be a room but with no walls in the snow and a desk with a phone ringing that gives you a clue to something in the game."

Code: `Source/Kamra/World/KamraHedgeMaze.{h,cpp}`. `KamraBuildHedgeMaze` builds it into `L_Hotel`; the dev map commandlet calls it.

## Why Robin never got it

A 13 x 13 maze has been in `L_Hotel` since 7 Dec, behind the labyrinth gate. But **the estate's north hedge ran unbroken across the gate.** The gate posts and open iron leaves stood in front of a solid 5.4 m hedge, so there was no way through. In the fog, with no moonlight, you couldn't see the maze over the hedge either.

The only "labyrinth" you could reach was the **Night 3 expedition**. It is a run of square rooms under an `MI_Glass_Night` ceiling: the "glass enclosed place with windows". Both are fixed:
- The north hedge now opens at the labyrinth gate (X 2200) and at a new staff gate (X 8500).
- The Night 3 labyrinth rooms now have no ceiling. Their walls are 5.6 m hedge, and their open ways go all the way up (`KamraExpedition.cpp`).

## Originality

Robin asked for something "like the one in The Shining" and "big like the movie's". We took the **scale and feel only**: big, dark, hunted, easy to get lost in. The layout, look and events are our own.

- **Rings, not a grid.** The Walk is concentric rings round a clearing, the plan of a therapy labyrinth (Voss's "Memory Walk", `Docs/STORY.md`). There is no rectangular grid, no film layout and no film imagery.
- **Its own details:** small torches on iron brackets; iron trellis arches over the ways out (from the story bible's labyrinth); a desk with a ringing telephone in the snow at the heart; stone rooms set into the hedge.
- **Its own chase:** the pursuer is the Groundskeeper with his shears. There is no axe, and no one freezes in the snow at the end. The goal is Charlotte's things and the little bolted door.
- `Docs/STORY.md` still says the Walk was planned as dry stone and trellis *because* a snowbound hedge maze is that film's signature image. Robin asked for hedges (7 Dec and again now), so it stays hedge. **If you'd rather not take that risk, the same layout can be built in dry stone. It's one material change.**

## How to get there

1. From the hotel, go out onto the grounds: the front doors, the library garden door, the kitchen or laundry yard, or the Winter Garden.
2. Head north, past the tower, to the **north hedge**. The labyrinth gate stands open, with stone posts and a brass plaque ("THE MEMORY WALK").
3. Go through. A hedge **avenue** (about 25 m, three torches, a checkpoint) leads north-east to the **mouth** of the Walk.
4. The other way in or out is the **staff gate**, further east in the north hedge (X 8500). Its sign reads: "GROUNDS STAFF ONLY. ...back way out of the Walk."

## The layout (numbers in `KamraBuildHedgeMaze`)

| | |
|---|---|
| Centre | (8500, 12100). East of the gate, clear of the off-map pockets Ward C (0, 12000) and the roof deck (-5700, 6000) |
| Size | 12 rings round a 22 m clearing, 512 cells. **About 146 m across** including the outer row and the boundary (the old maze was 49 m) |
| Rows | 4.5 m apart hedge to hedge (3.3 m of path). Long curving rows, many dead ends |
| Hedges | **5.4 m tall** in the rings (+/-0.4 m), 6.4 m on the boundary, 5.8 m along the avenues. Clipped boxes with overgrowth on top, bulging out of the faces |
| Carving | A random walk from the inner ring (every cell reachable), then 7% of the remaining walls knocked through. The loops mean you can be headed off and still get round |
| Heart | Two ways in, at right angles to the mouth |
| Ways out | **Four** openings from the outer ring into the **outer row**, 90 degrees apart, each under an iron arch with a torch. The outer row runs all the way round between the rings and the boundary hedge, with **two gates home** (the avenue and the staff gate) and **three doors into rooms** |
| Light | About 56 torches in the rings (at least 17 m apart, uneven), up to 14 on the outer row, 3 in the avenue, 4 round the heart, 2 at each room. They are 3-5 cd with a 6.5 m reach and flicker. Candles burn by the keepsakes and the brass plates. There is no moonlight, so the stretches between flames are black. Your torch matters |
| Weather | Blizzard ambience. Snow falls round you (nine snow tiles follow you through the rows) and lies on the furniture |
| Seed | 1979, fixed: the Walk is the same every time |

## The heart: a room with no walls

In the middle of the clearing, in the open snow, stands a furnished room with no walls:
- a burgundy rug with snow drifting onto it;
- the manager's desk with a brass lamp and an ivory shade;
- a wing chair;
- a hat stand with a hat still on it;
- snow settling on all of it.

**The telephone on the desk is ringing.** It is an old bell ring, two seconds on and four off. The sound is spatial and carries about 90 m, so you can follow it through the rows.

- **Answer it:** Dr. Voss, over a bad line, gives a real clue to the **stopped clock** in the grand hall: "It stopped at seventeen minutes past three, and that is where it has to stay. Set it back to three-seventeen." (See the stopped clock in `Docs/STORY.md`: set it to 3:17.)
- The line is voiced (`VO_KamraHedgeMaze_MazePhoneVoss`, `voss_phone` speaker in `Tools/Voice/make_voices.py`) and captioned.
- The call goes **into your notebook** as "Telephone call, the Memory Walk" (`FKamraStory` document `MazePhone`).
- Lift the receiver again and the line is dead.

Behind the chair stands **the little wooden door**: child-height, in a free-standing stone frame, **bolted on your side**.

## Rooms behind doors in the hedge (puzzles)

Three doors in the boundary hedge, east, north and west, lead into small stone rooms set into it. Each has a torch outside the door and a candle-lit interior. Each has **a three-wheel lock** (`AKamraPuzzle`, Dials) holding one of Charlotte's things. **The combination is on a brass plate on a stone post, deep in another quarter of the rings**, by a candle, half under the snow. You have to get lost to find it.

| Room | Inside | Lock | Combination | Holds |
|---|---|---|---|---|
| East: the visiting room | Two chairs face to face across a card table | Steel cabinet, VISITING ROOM | 5 0 8 | The wooden block |
| North: the quiet room | A bed, a wardrobe **you can hide in**, a nurse in the corner who isn't always where she was | Staff locker, PATIENTS' PROPERTY | 2 6 4 | The spinning top |
| West: the music room | A wing chair turned to the corner, a side table, a stopped clock | Frosted cabinet | 7 3 9 | The music box |

A wrong try rattles the lock, and the noise carries. A solved lock is remembered (`Puzzle_MazeVisiting`, and so on).

## What's in the rows

### The Groundskeeper (the real chaser)
- An `AKamraShear`, the Groundskeeper with his shears, with his own waypoint graph: every cell, a doorway point wherever a ring splits, the heart, and 76 points round the outer row.
- He wakes once you've been inside **25 s**, or when you take the **first keepsake**. He comes out of the outer row far from you, with a snip of shears and a caption.
- He patrols and hears you: doors, locks, the bolt, the telephone. He sees down the rows (18 m) and charges in bursts at 600 cm/s. You sprint at 560, so break line of sight at a turn or get into a wardrobe.
- **He can catch you.** That is death and the normal restart. The checkpoint in the avenue puts you back at the Walk.
- Once you've been out of the Walk for 6 s, he goes back to wherever he waits.

### Things round corners (they can never hurt you)
- **30 figures** (`AKamraMazeLurker`) wait unseen in dead ends and just past turns, at least 16 m apart: nurses ("PATIENTS ACCOMPANIED AT ALL TIMES"), Hollow Guests, and the Familiar.
- A figure goes off only when it **comes into view within 7.5 m**, so only round a corner. If you saw its spot from far off, it stays put.
- It appears with a sting and running footsteps and **runs straight at you for 1.1-2.2 s**, sliding along the hedges. It vanishes **before it reaches you** (1.4 m) or when its moment is up.
- It has **no collision with you and no attack**. It only startles you: a fear spike and a caption.
- It waits again after 50-110 s, once you're 15 m away. After the little door is open, it resets in under half the time and runs longer.

### Weird things
- **Furniture in the rows, with snow on it:** a dining chair facing the hedge with its back to you, a wardrobe at the end of a row (you can hide in it), a luggage cart, an empty cot, a picture hung on the hedge, and a stopped clock. There are 16 of these.
- **Stone figures:** up to 10 garden statues stand in other dead ends, and one at the edge of the clearing. They are not always where they were.
- **Sounds:** whispers round the heart, and the telephone, always somewhere ahead of you.

## The mission: "Her things"

Voss's plan says each patient's walk was "dressed with personal objects". Charlotte's walk still is.

1. **Find four of Charlotte's things.**
   - **The red mitten**, the pair to the one in the Winter Garden, is out on an iron bench in the farthest dead end of the first quarter, by a candle.
   - **The block, the top and the music box** are locked in the three rooms. Find each room's brass plate in the rows and open its lock.
   - Taking each one snuffs its candle and shows "n of 4". The first one you take wakes the Groundskeeper if he isn't out yet.
2. **The little door at the heart.**
   - Until you have all four, your hand won't lift the bolt. A girl's voice says: "You didn't bring my things."
   - After that, the door tells you how many you have found.
3. **Open it.** You set her things on the step and draw the bolt. Behind the door a tiny staircase goes down, lit from below, and somebody is singing. Then she says: "Now run, Danny. He's coming."
   - The Groundskeeper **hunts** you. If he wasn't out already, he comes out about 35 m away, knowing where you are.
   - Every figure round a corner turns quicker.
4. **Get out, any way out.** Use any of the four ways out of the rings, go round the outer row, and leave through either gate. Once you're past the boundary hedge, the shears stop: "Whatever she wanted out there, she has it now."

The truth is never stated outright (the STORY.md rule). The bolt on your side and "you never come back" sit next to what Daniel did to Charlotte.

## Notes and limits
- **It's in the map** (`L_Hotel` rebuilt 9 Dec with `KamraBuildDevMap`). Rebuild the map again after changing the code: the commandlet bakes the Walk into `L_Hotel`.
- The Walk is open every night. The Night 3 expedition chapters (`KamraRun.cpp`, `KamraExpedition.cpp`) are still procedural rooms in `L_Expedition`. They are now open-air hedge rows, with doors where the old room doors were.
- Mission state is not saved: dying or reloading resets the keepsakes and re-bolts the door. Solved locks and the phone call stay in the profile and the notebook.
- **Adding the call as a document** means the notebook's "found" count (and the secret ending's "every document") now includes it.
- **Voiced:** `VO_KamraHedgeMaze_MazePhoneVoss` (the call) and `VO_KamraStory_DMazePhone` (the notebook entry read aloud), placeholder Kokoro voices from `Tools/Voice/make_voices.py`, imported to `/Game/Kamra/Audio/SFX`.
- Hedges, tufts, iron and stone are instanced (`UInstancedStaticMeshComponent`) on one actor. About 1,500 hedge pieces cost a handful of draw calls and keep the map file small (16 GB machine).
