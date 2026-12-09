# KAMRA: the intro ("Before the Bellwether")

The backstory that plays when you choose **Check In** (new story) on the title screen, before the hotel loads.
It is the first of three parts of the opening; the second and third already existed in the hotel level.

Built on `Docs/STORY.md` (the Bellwether, the Winter Ball of 14 December 1955, the inquest, the five-night job,
the east wing) and kept to its rule: **the truth is never stated outright.** The intro tells the hotel's *public*
story and the job Daniel was given. Nothing in it says asylum, Ward C, Voss or Charlotte. It only leaves three
splinters for later: the date, the voice that reads the letter, and the last line.

## The three parts of the opening

| Part | Where | What | Length |
|---|---|---|---|
| I. The Bellwether | Title screen (`Title/KamraIntro.cpp`) | The hotel, the Winter Ball, the inquest | about 30 s |
| II. The letter | Title screen (`Title/KamraIntro.cpp`) | The job offer, typed out and read aloud; then one line about you | about 55 s (the voice sets the pace) |
| III. The drive | Hotel level (`AKamraHorrorDirector::PlayOpening`, existing) | Over black: engine, wipers, the radio, the woman by the road, DANNY crossed out | 16 s |

Then Night 1 begins at the front desk ("We've been expecting you").

## The script

Everything below is shown as captioned plates over the dark lobby (the title scene, at 10 % brightness), with a
letterbox, faint film grain and a projector's slight flutter. Text is original. Sound in *italics*.

### I. The Bellwether

*The storm, rising. Very far off, a waltz, as if from a ballroom at the other end of the building.*

> **THE NORTHERN RANGES, CANADA**
> Above the pass, in the pines, stands the Bellwether Hotel. In the winter of 1955 it was the finest retreat in the country.

> **14 DECEMBER 1955 · THE WINTER BALL**
> A storm closed the road during the ball. For the guests' safety, the bell captain locked the ballroom doors from outside. There were forty-one guests.
> *(after a moment)* None of them checked out.

*The waltz stops in the middle of a bar. A lamp somewhere flickers. A clock is ticking.*

> **THE INQUEST**
> The inquest called it a boiler fire. The Bellwether closed its doors, and stood empty in the snow for twenty-three years.
> *(after a moment)* In the valley they say the lights still come on, every fourteenth of December.

### II. The letter

*The clock. A typewriter, softly. The letter is read in a calm, unhurried voice, a little too close to the
microphone: the voice of the night manager the player will meet at the front desk (Dr. Voss's voice, never named).*

> **NOVEMBER 1978**
> Dear Mr. Mercer. The Bellwether has new owners, who prefer not to give their names. Before it reopens we require one man to stay five nights: restore the heating, and inspect the rooms, the electrical plant and the grounds.

> The previous caretaker abandoned the property. You will find everything as he left it. There is one instruction, and it is not negotiable: do not enter the east wing.

> You are expected on the fourteenth of December. Your room has been made ready. The Management.

*The clock fades. Only the wind.*

> You have never been up the mountain before.
> *(after a moment)* You are almost sure of it.

*Black. The hotel loads, and the drive begins.*

## What each line is for

- **"None of them checked out."** The public version of the Winter Ball (Silas Orme, the forty-one guests) and the
  first echo of Mr. Harrow's "I never checked out".
- **"every fourteenth of December"** and **"You are expected on the fourteenth of December."** Daniel arrives on the
  anniversary. Every December the fourteenth, the building keeps someone (the twelve rooms; the 1999 fire).
- **The voice of the letter** is Voss's. The player hears it again at the desk ("Mister Mercer. We've been expecting
  you."), and may or may not notice.
- **"Your room has been made ready"** pays off at Night 5 ("Mr Mercer, your room is ready").
- **"You have never been up the mountain before. You are almost sure of it."** Daniel has been here every winter.
  This is the first crack, before the folder's "Welcome back, Mr Mercer".
- The three readings all survive: a haunted hotel (the ball, the lights), a man's mind (the "almost"), and a
  conspiracy (owners who won't give their names, a letter from "The Management").

## Behaviour

- Plays after **Check In** only (not Return to Room, Night Shift or Endless Stay), every time a new story starts.
- Skip: **hold E** (or **gamepad A**, or Enter) for one second (a bar fills under the hint), or press **Esc** (or
  gamepad B) to skip at once. The hint sits dim in the bottom-right corner.
- Not played in automated runs (`KamraAutoplay`, `KamraPhotoTour`, `-unattended`) or with `-NoIntro`.
- Voice: **every plate is read aloud** (Robin, 8 Dec: "The intro scene should be read aloud"), in the same calm
  voice as the letter (speaker `voss`; placeholder Kokoro). A plate plays `VO_KamraIntro_<body key>` as it appears
  (P1, P2, P3, L1-L3, P7, and N<night>P<n> for the night cutscenes). Its afterthought appears a breath after the
  body is spoken, with its own line (`A2`, `A3`, `A7`, `N<night>A<n>`). The plate holds until the voice is done.
  The datelines are spoken as part of the body. Generate just these with
  `python Tools/Voice/make_voices.py --ns=KamraIntro --only-missing`.
- Reduce Motion: nothing in the intro moves the camera; the title scene's drift already obeys the setting.
- Audio used (all existing): `SFX_Blizzard_Exterior_Loop`, `MUS_Ballroom_Waltz_Loop`, `SFX_Clock_Tick_Loop`,
  `SFX_Typewriter_Key`.

## The nights (cutscenes in the hotel)

The first time each later night begins (stages 1-4: Nights 2-5), the same plate player (`UKamraIntro::NightPlates`,
drawn by `AKamraHUD::PlayCutscene`) shows a short cutscene before the night's title card: what the last night did, and
what tonight asks. Seen once per new story (discovery `NightCut_<stage>`); Esc skips, or hold E / A. Same rule as
above: nothing says what is true.

| Night | Plates |
|---|---|
| 2 The Occupants | The power came back, 312 opened and let you out ("You do not remember going to bed"). 15 December: the road is gone, the desk phone has no line ("It rang twice in the night anyway"). The boiler is cold; someone plays the same bars on the ballroom piano ("He says you asked for them"). |
| 3 The Labyrinth | The heating knocks; the man at the piano never turns; the caretaker calls you Danny ("You never told him your name"). The generator failed, every clock stopped at 3:17, the backup is beyond the maze ("something is cutting"). |
| 4 The Institution | The photograph of yourself, still warm. The notebook's pages have changed; the desk looks like a nurses' station. The note says Return to Room 312 ("The note you left in 312 says: do not go to Room 312"). |
| 5 The Last Check-In | The crew is due; seven pieces on the board, all about you. The guests in a line at the desk; a little girl with no coat on in the snow ("Mr Mercer, your room is ready"). |

## Getting there from the editor

Pressing Play on `L_Hotel` used to start inside the hotel and skip all of this. A direct editor start on the hotel
now goes through the game's own front door: a loading plate, the title (credits, a loading plate, the menu), and the
intro on Check In. To drop straight into the hotel while developing: `Kamra.EditorBoot 0` in the console before
Play, or `-KamraDirect` on the command line. Automated runs (autoplay, photo tour, -unattended) are not redirected.
