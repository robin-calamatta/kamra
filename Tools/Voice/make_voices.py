"""KAMRA - placeholder voice acting.

Synthesises every spoken line with the Windows built-in voices (System.Speech: Microsoft David / Zira), then
treats each speaker so it sounds wrong in the right way: pitched and slowed, doubled and detuned, long cold
reverbs, reversed-reverb swells that breathe in before a word, telephone and gramophone bands, whispering.
Pure Python (standard library only).

    python Tools/Voice/make_voices.py            # writes SourceAssets/Generated/Audio/VO_*.wav + Docs/VOICE_SCRIPT.md

PLACEHOLDER ONLY. The built-in Windows voices are for development; replace these files with consented
recordings (same file names) before any release. See ASSET_LICENSES.md.

File names are VO_<LocNamespace>_<LocKey>.wav: the game plays the file whose name matches the LOCTEXT key of the
caption, dialogue or card it is showing.
"""
import math, os, random, struct, subprocess, sys, tempfile, wave, json

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(REPO, 'SourceAssets', 'Generated', 'Audio')
SCRIPT_MD = os.path.join(REPO, 'Docs', 'VOICE_SCRIPT.md')
SR = 22050

# ---------------------------------------------------------------- the lines (namespace, key, speaker, text spoken)
S = 'KamraStory'
K = 'Kamra'
LINES = [
    # Mr. Harrow, at the piano
    (S, 'H0a', 'harrow', "Harrow. Guest, yes. I'm waiting on my wife, she's gone up to change for dinner. When'd I check in? Oh, I never checked out, old man. Not quite the same thing, is it."),
    (S, 'H0b', 'harrow', "Marvellous place. You know the east wing? Quiet hours. They're awfully strict about the quiet hours."),
    (S, 'H1a', 'harrow', "My wife? Still changing. Since nineteen fifty-five, if you want to be tiresome about it. You've been here before, haven't you. You sat right there. You liked this one."),
    (S, 'H1b', 'harrow', "The fire? There wasn't a fire. There was a storm, and the doctor, and the doors locked from outside. Fire's just what they wrote down after."),
    (S, 'H2a', 'harrow', "Sorry, have we met? You staff? You've got the look of staff. No... a patient. It's the hands."),
    (S, 'H2b', 'harrow', "Voss used to sit right where you are and listen to me play. Said music was a corridor you could walk back down. Never cared for corridors, myself."),
    (S, 'H3a', 'harrow', "She's not coming down, is she. My wife. I've known for years. It's just easier to wait. You'd know, Danny."),
    (S, 'H3b', 'harrow', "Everyone at the table tonight, you've met. Don't sit at the head. That chair's not for you."),
    # Arthur Bell, by the boiler
    (S, 'A0a', 'arthur', "You're the new man, then. Inspection? They told me I'd walked out on the place. I'm still here, aren't I? Somebody's got to keep the boiler going."),
    (S, 'A0b', 'arthur', "It changes at night. Not much. A door here, a door there. Stick to the rooms you know. Stay out of the labyrinth after dark. And the east wing. You'll want to go in. Don't."),
    (S, 'A1a', 'arthur', "Have we met? I know your face. From down the valley, maybe. From before."),
    (S, 'A1b', 'arthur', "Something walks about above the third floor at night. There's nothing above the third floor. I go up with a torch and it's just the roof, and the snow, and the footsteps keep going underneath me."),
    (S, 'A2a', 'arthur', "You always come back, Danny. Every winter. Every time. Inspector this year, is it? Last year you were a guest. Year before that you said you were the doctor."),
    (S, 'A2b', 'arthur', "I used to walk you round the labyrinth. Holding your arm. You'd stop at the little door and cry, and you never once opened it."),
    (S, 'A3a', 'arthur', "I'm not the caretaker. Never was. I did nights on Ward C. You knew that. You got my name off a mailbox down in the valley."),
    (S, 'A3b', 'arthur', "You had the lighter. Nobody knows how you got hold of it. I got Evelyn as far as the stairs. Couldn't get her any further."),
    # Evelyn, by the library fire
    (S, 'E0a', 'evelyn', "Daniel. You came. I knew you would. ... So you remember that much."),
    (S, 'E0b', 'evelyn', "It's warm in here. Stay in the warm, Daniel. Don't go out to the labyrinth. Please. Not this time."),
    (S, 'E1a', 'evelyn', "Do I know you? ... Sorry. Are you a guest? Should you be in this part of the building?"),
    (S, 'E1b', 'evelyn', "The east wing's closed. There was an accident. I'm not meant to talk about it. ... You're not meant to be out of your room."),
    (S, 'E2a', 'evelyn', "You think I was your wife. ... I sat with you three years, Daniel. Held your hand when you couldn't sleep. That's not nothing. But it's not that."),
    (S, 'E2b', 'evelyn', "Voss thinks if you walk the room enough times you'll remember. I think every time you walk it, you build a new one. You're good at rooms."),
    (S, 'E3a', 'evelyn', "You promised you wouldn't leave me here. ... You left Charlotte. Then you left me. You're good at leaving, Danny."),
    (S, 'E3b', 'evelyn', "There's smoke in the corridor. Can you smell it? You always can. It's the fourteenth of December. It's always the fourteenth."),
    # Dr. Voss, the night manager
    (S, 'V0', 'voss', "Mister Mercer. We've been expecting you. Your keys are all here. Take your time. Everyone does."),
    (S, 'V1', 'voss', "You keep asking what happened here. ... You've never once asked what you did."),
    (S, 'V2', 'voss', "It'll be cold in the labyrinth tonight. Dress warm. And when you get to the little door - this time, open it."),
    (S, 'V3', 'voss', "You know who I am. You always have. Sit down, Daniel. Tell me about your sister."),
    (S, 'V4', 'voss', "You shouldn't have come up. ... There's one room left on the board. You know which. Your room's ready, Mister Mercer."),
    (K, 'WhatAnswer', 'voss', "You keep asking what happened here. You've never once asked what you did."),
    (K, 'VossAnswer', 'voss', "I'm the only one who ever understood you, Daniel. I'm also the reason you're still here. Both are true. Pick the one you can live with."),
    (K, 'Expecting', 'voss_whisper', "We've been expecting you."),
    # The hotel's voices
    (S, 'W4', 'voss_phone', "He's by the desk now. He's looking at the phone. Don't turn round, Daniel."),
    (S, 'W5', 'evelyn_then_daniel', "Daniel? | Don't follow her. She isn't real."),
    (S, 'W7', 'pa', "Patient zero one four to the nurses' station. Patient zero one four."),
    (S, 'W8', 'charlotte', "It's cold, Danny."),
    (K, 'Open1', 'radio', "Emergency broadcast. The pass road. Until further notice. Do not attempt."),
    # The Waitress (the Choir) and the child
    (K, 'ChoirEvelyn', 'waitress', "Daniel? Table for two. You promised."),
    (K, 'ChoirChild', 'charlotte', "It's cold, Danny."),
    (K, 'ChoirLure', 'waitress', "Daniel. Danny. Daniel."),
    # Set pieces
    (S, 'Dinner', 'chorus', "You left her outside."),
    (S, 'EastTurn', 'evelyn', "You promised you wouldn't leave me here."),
    # The house telephone
    ('KamraPuzzle', 'PhoneOperator', 'operator', "Operator. The manager's safe? Mister Voss always set it to the night it happened. Day, then month. Anything else?"),
    ('KamraPuzzle', 'PhoneCharlotte', 'charlotte', "It's cold, Danny. Are you coming up?"),
    ('KamraPuzzle', 'PhoneEvelyn', 'evelyn', "Room three nineteen. ... You shouldn't have brought him here. ... You know exactly who I am."),
    ('KamraPuzzle', 'PhoneVoss', 'voss_phone', "Ward C, nurses' station. Fourteen, is that you? You should be in your room, Daniel. We've been expecting your call."),
    # The Memory Walk: the telephone on the desk in the snow (World/KamraHedgeMaze.cpp)
    ('KamraHedgeMaze', 'MazePhoneVoss', 'voss_phone', "Daniel. You found the telephone. Good. The line is very bad, so listen. The clock in the grand hall: somebody keeps winding it on. It stopped at seventeen minutes past three, and that is where it has to stay. Set it back to three-seventeen. Then come inside. You'll catch your death out there."),
    ('KamraPuzzle', 'PhoneHarrow', 'harrow', "Harrow? Harrow's still at the piano."),
    # Endings
    (K, 'AcceptTitle', 'daniel', "I'm sorry. I should have come back."),
    (K, 'ClosingTitle', 'daniel', "I remember now."),
    (K, 'SecretTitle', 'evelyn', "You finally found me."),
    (K, 'LoopTitle', 'voss_phone', "Welcome back, Mister Mercer."),
    # The intro's letter (Title/KamraIntro.cpp, Docs/INTRO.md): "The Management", in the night manager's voice
    ('KamraIntro', 'L1', 'voss', "Dear Mister Mercer. The Bellwether has new owners, who prefer not to give their names. Before it reopens we require one man to stay five nights. Restore the heating, and inspect the rooms, the electrical plant, and the grounds."),
    ('KamraIntro', 'L2', 'voss', "The previous caretaker abandoned the property. You will find everything as he left it. There is one instruction, and it is not negotiable. Do not enter the east wing."),
    ('KamraIntro', 'L3', 'voss', "You are expected on the fourteenth of December. Your room has been made ready. ... The Management."),
    # The intro's other plates and the night cutscenes (Title/KamraIntro.cpp), narrated by the same calm voice.
    ('KamraIntro', 'P1', 'voss', "The northern ranges. Canada. ... Above the pass, in the pines, stands the Bellwether Hotel. In the winter of nineteen fifty-five, it was the finest retreat in the country."),
    ('KamraIntro', 'P2', 'voss', "The fourteenth of December, nineteen fifty-five. The Winter Ball. ... A storm closed the road during the ball. For the guests' safety, the bell captain locked the ballroom doors from outside. There were forty-one guests."),
    ('KamraIntro', 'A2', 'voss', "None of them checked out."),
    ('KamraIntro', 'P3', 'voss', "The inquest called it a boiler fire. The Bellwether closed its doors, and stood empty in the snow for twenty-three years."),
    ('KamraIntro', 'A3', 'voss', "In the valley, they say the lights still come on. Every fourteenth of December."),
    ('KamraIntro', 'P7', 'voss', "You have never been up the mountain before."),
    ('KamraIntro', 'A7', 'voss', "You are almost sure of it."),
    ('KamraIntro', 'N1P1', 'voss', "The first night. ... The power came back. The lifts ran. Room three-twelve opened for you, and something behind its walls let you out again."),
    ('KamraIntro', 'N1A1', 'voss', "You do not remember going to bed."),
    ('KamraIntro', 'N1P2', 'voss', "The fifteenth of December. ... In the morning the pass road is gone under the snow. The telephone at the front desk has no line."),
    ('KamraIntro', 'N1A2', 'voss', "It rang twice in the night anyway."),
    ('KamraIntro', 'N1P3', 'voss', "The boiler is cold. And somewhere in the ballroom, someone is playing the piano. The same few bars, over and over. The hotel is meant to be empty."),
    ('KamraIntro', 'N1A3', 'voss', "The night manager has keys for you. He says you asked for them."),
    ('KamraIntro', 'N2P1', 'voss', "The sixteenth of December. ... The heating knocks in the pipes again. The man at the piano never turns round. The caretaker in the boiler room calls you Danny."),
    ('KamraIntro', 'N2A1', 'voss', "You never told him your name."),
    ('KamraIntro', 'N2P2', 'voss', "Tonight the generator failed. Every clock in the building stopped at three seventeen. The backup is in a shed, beyond the maze behind the hotel."),
    ('KamraIntro', 'N2A2', 'voss', "Out in the hedges, something is cutting."),
    ('KamraIntro', 'N3P1', 'voss', "The seventeenth of December. ... You came back out of the maze with a photograph of yourself, standing in front of this hotel. It was still warm."),
    ('KamraIntro', 'N3A1', 'voss', "You do not remember it being taken."),
    ('KamraIntro', 'N3P2', 'voss', "The pages in your notebook do not say what they said. When you are not looking at it, the front desk looks like a nurses' station."),
    ('KamraIntro', 'N3P3', 'voss', "The note in your pocket has rewritten itself. It says: return to Room three-twelve."),
    ('KamraIntro', 'N3A3', 'voss', "The note you left in three-twelve says: do not go to Room three-twelve."),
    ('KamraIntro', 'N4P1', 'voss', "The eighteenth of December. The last night. ... The crew is due in the morning. Seven pieces are on the board in the lobby, and they all seem to be about you."),
    ('KamraIntro', 'N4P2', 'voss', "The guests are waiting at the front desk, in a line, very still. Outside, in the snow, a little girl with no coat on is looking up at the windows."),
    ('KamraIntro', 'N4A2', 'voss', "Mister Mercer. Your room is ready."),
]

import re as _re


def _unescape(t):
    return t.replace('\\"', '"').replace("\\'", "'").replace('\\n', ' ')


_LOC = _re.compile(r'LOCTEXT\("(\w+)",\s*"((?:[^"\\]|\\.)*)"\)')


def game_lines():
    """Every document (read by Daniel) and every nightmare line (by whose nightmare it is), from the C++ text."""
    out = []
    src = os.path.join(REPO, 'Source', 'Kamra', 'Game')
    story = open(os.path.join(src, 'KamraStory.cpp'), encoding='utf-8').read()
    a, b = story.index('FKamraStory::Documents()'), story.index('FKamraStory::RoomAdventures()')
    for chunk in _re.split(r'\n\s*(?:Hub|Room|Reward|Own)\(', story[a:b])[1:]:
        locs = _LOC.findall(chunk)
        for key, text in locs[1:]:  # the first is the title
            out.append(('KamraStory', key, 'reader', _unescape(text)))
    adv = open(os.path.join(src, 'KamraAdventures.cpp'), encoding='utf-8').read()
    for chunk in _re.split(r'// -{10,} \d{3}:', adv)[1:]:
        m = _re.search(r'D\.Speaker = TEXT\("(\w+)"\)', chunk)
        who = m.group(1) if m else 'reader'
        for key, text in _LOC.findall(chunk):
            if key.endswith(('Intro', 'Escape')) or _re.match(r'\d{3}F\d$', key):
                out.append(('KamraAdventure', key, who, _unescape(text)))
            elif key.endswith('AltarI') or key.endswith('LockI'):
                out.append(('KamraAdventure', key, 'reader', _unescape(text)))
    # The rooms' chains (Gameplay/KamraRoomMechanics.cpp): each stage's intro, its result and the memory, read by Daniel;
    # the lines in quotes are the people of that night (the room's owner).
    owners = {'313': 'agnes', '314': 'lorna', '315': 'orme', '318': 'june', '320': 'tommy', '322': 'margaret', '323': 'paul',
              '324': 'ruth', '325': 'ellen', '326': 'reflection', '327': 'charlotte', '328': 'voss'}
    rooms = open(os.path.join(REPO, 'Source', 'Kamra', 'Gameplay', 'KamraRoomMechanics.cpp'), encoding='utf-8').read()
    for key, text in _LOC.findall(rooms):
        m = _re.match(r'M?(\d{3})', key)
        if not m or not _re.match(r'(M\d{3}$|\d{3}S\d[IDO]$|\d{3}[A-Z][A-Za-z]+L$|\d{3}(Grab|Through|Signed|Wrong|Empty|No|No2|Nothing)$)', key):
            continue
        spoken = _unescape(text)
        who = owners.get(m.group(1), 'reader') if spoken.startswith('"') else 'reader'
        out.append(('KamraRooms', key, who, spoken.strip('"')))
    for key in ('TooSoon', 'WrongOrder', 'WrongPick', 'Wakes', 'WaitMoved'):
        mm = _re.search(r'LOCTEXT\("%s",\s*"((?:[^"\\]|\\.)*)"\)' % key, rooms)
        if mm:
            out.append(('KamraRooms', key, 'reader', _unescape(mm.group(1)).strip('"')))
    return out


LINES += game_lines()

# The figures (Characters/KamraFigureVisuals.cpp): every body in the cast has its own voice. Notice = the first time it
# sees you, close; Chase = coming for you; Idle = breath, a hum, a whisper when you are near. File names are
# VO_KamraFigure_<Voice>_<Kind><n>; the figure system finds them by name, no captions (sounds, not dialogue).
F = 'KamraFigure'
FIGURE_LINES = {
    'Porter': ('fig_porter', {
        'Notice1': "Front. Front, please. Your bags, sir.", 'Notice2': "You're late. They've all gone in.",
        'Chase1': "Doors are locking. Doors are locking now.", 'Chase2': "Stay in the ballroom, sir. Stay where it's warm.",
        'Idle1': "Forty-one. Forty-one. Forty-one.", 'Idle2': "Hhh. Hhhh. Mm."}),
    'Dancer': ('fig_dancer', {
        'Notice1': "There you are. We kept your place.", 'Notice2': "Is it time? Is it time yet?",
        'Chase1': "Dance with me. Dance with me.", 'Chase2': "Don't go out. Don't open the door.",
        'Idle1': "Mm, mm-mm, mm. Mm, mm-mm, mm.", 'Idle2': "It's so hot in here. Why is it so hot."}),
    'Partygoer': ('fig_partygoer', {
        'Notice1': "Oh. You came back.", 'Notice2': "Have you seen my husband? He went for coats.",
        'Chase1': "Hold my hand. Hold my hand.", 'Chase2': "You can't leave. Nobody leaves.",
        'Idle1': "Shh. Shh. Listen. They're coming up the stairs.", 'Idle2': "One more song. Just one more."}),
    'Bather': ('fig_bather', {
        'Notice1': "Is someone there? The water's gone cold.", 'Notice2': "Don't look at me. Please.",
        'Chase1': "Pull me out. Pull me out.", 'Chase2': "Stay. Stay under with me.",
        'Idle1': "Hhh. Hhhhh. Drip. Drip.", 'Idle2': "Mm-mm. Mm-mm-mm."}),
    'Drowned': ('fig_drowned', {
        'Notice1': "You. You let go.", 'Notice2': "Cold. So cold.",
        'Chase1': "Come down. Come down here.", 'Chase2': "You let go of my hand.",
        'Idle1': "Hhhh. Hhhh. Hhhh.", 'Idle2': "Under the ice. Under the ice."}),
    'Butcher': ('fig_butcher', {
        'Notice1': "Ah. Fresh one.", 'Notice2': "Kitchen's closed. Kitchen's never closed.",
        'Chase1': "Hold still. Hold still.", 'Chase2': "Come here, come here, come here.",
        'Idle1': "Hhh. Hhhh. Hm. Hm.", 'Idle2': "Sharp. Keep them sharp."}),
    'Tall': ('fig_tall', {
        'Notice1': "I see you.", 'Notice2': "Up here. Look up.",
        'Chase1': "Don't run. It's worse when you run.", 'Chase2': "Closer. Closer.",
        'Idle1': "Hhhhhh.", 'Idle2': "Mm. Mm. Mm."}),
    'Nurse': ('fig_nurse', {
        'Notice1': "Fourteen. You're out of bed.", 'Notice2': "Time for your medicine.",
        'Chase1': "Back to bed. Back to bed now.", 'Chase2': "Hold him down. Hold him.",
        'Idle1': "Lights out. Lights out on Ward C.", 'Idle2': "Shh. Shh. Shh. Sleep now."}),
    'Clown': ('fig_clown', {
        'Notice1': "Peek. A. Boo.", 'Notice2': "Do you want to see a trick?",
        'Chase1': "Tag! You're it! You're it!", 'Chase2': "Ha. Ha ha. Ha ha ha.",
        'Idle1': "La la, la la. La la, la la.", 'Idle2': "Shh. Hide. Hide."}),
}
for voice, (who, lines) in FIGURE_LINES.items():
    for kind, text in lines.items():
        LINES.append((F, '%s_%s' % (voice, kind), who, text))

# speaker: base voice, SAPI rate (-10..10), resample factor (<1 lower+slower), treatment
SPEAKERS = {
    'voss':         dict(kokoro='bm_george', voice='Microsoft David Desktop', rate=3, pitch=0.951, fx='voss',      who='Dr. Elias Voss (the night manager)', direction='Calm, educated, unhurried. Never raises his voice. Too close to the microphone.'),
    'voss_whisper': dict(kokoro='bm_george', voice='Microsoft David Desktop', rate=2, pitch=0.944, fx='whisper',   who='Dr. Elias Voss', direction='From right behind your ear. A whisper.'),
    'voss_phone':   dict(kokoro='bm_george', voice='Microsoft David Desktop', rate=3, pitch=0.965,  fx='phone',     who='Dr. Elias Voss, on the telephone', direction='Over a bad line, very gentle.'),
    'harrow':       dict(kokoro='bm_fable', voice='Microsoft David Desktop', rate=2, pitch=0.976, fx='gramophone',who='Mr. Harrow', direction='An old gentleman, charming, faintly drunk, as if from a 1950s recording.'),
    'arthur':       dict(kokoro='am_michael', voice='Microsoft David Desktop', rate=4, pitch=1.032, fx='boiler',    who='Arthur Bell', direction='Plain-spoken working man, tired, kind, then accusing.'),
    'evelyn':       dict(kokoro='bf_emma', voice='Microsoft Zira Desktop',  rate=2, pitch=0.976, fx='evelyn',    who='Evelyn', direction='Soft and close. Loving, then frightened, then a stranger, then grieving.'),
    'charlotte':    dict(kokoro='af_heart', voice='Microsoft Zira Desktop',  rate=3, pitch=1.256, fx='child',     who='Charlotte (six)', direction='Small, cold, far away, patient.'),
    'waitress':     dict(kokoro='af_nicole', voice='Microsoft Zira Desktop',  rate=1, pitch=0.951, fx='whisper',   who='The Waitress', direction='Whispered, from the next room.'),
    'daniel':       dict(kokoro='am_puck', voice='Microsoft David Desktop', rate=2, pitch=0.982, fx='inner',     who='Daniel Mercer', direction='Barely holding together.'),
    'operator':     dict(kokoro='af_alloy', voice='Microsoft Zira Desktop',  rate=3, pitch=0.993, fx='phone',     who='The hotel operator', direction='Bored, very far away, over the house line.'),
    'pa':           dict(kokoro='am_fenrir', voice='Microsoft David Desktop', rate=4, pitch=0.99, fx='pa',        who='The public address', direction='Institutional, flat, echoing down tiled corridors.'),
    'radio':        dict(kokoro='am_echo', voice='Microsoft David Desktop', rate=4, pitch=1.0,  fx='radio',     who='The car radio', direction='An emergency broadcast breaking up into static.'),
    'chorus':       dict(kokoro='am_onyx', voice='Microsoft David Desktop', rate=1, pitch=0.965,  fx='chorus',    who='Fourteen voices at once', direction='Every guest at the table, together, flat.'),
    'evelyn_then_daniel': dict(kokoro='bf_emma', voice='Microsoft Zira Desktop', rate=2, pitch=0.976, fx='evelyn', who='Evelyn, then Daniel', direction='She calls; he answers himself.'),
    # Reading aloud: every document, in Daniel's head
    'reader':       dict(kokoro='am_michael', voice='Microsoft David Desktop', rate=2, pitch=0.982, fx='reader',    who='Daniel, reading to himself', direction='Quiet, close, a little unsteady. Reading in a cold room with a torch.'),
    # The guest-room nightmares
    'agnes':        dict(kokoro='bf_isabella', voice='Microsoft Zira Desktop',  rate=1, pitch=0.965,  fx='drowned',   who='Agnes Kell (Room 313, 1955)', direction='From under water. Polite, terrified, very tired.'),
    'lorna':        dict(kokoro='af_bella', voice='Microsoft Zira Desktop',  rate=3, pitch=1.0,  fx='gramophone',who='Lorna Vale, hostess of the Winter Ball', direction='Bright party voice, cracking at the edges.'),
    'orme':         dict(kokoro='bm_george', voice='Microsoft David Desktop', rate=0, pitch=0.923, fx='orme',      who='Silas Orme, the bell captain', direction='Very low, very patient, never raised.'),
    'june':         dict(kokoro='af_nicole', voice='Microsoft Zira Desktop',  rate=1, pitch=0.982, fx='whisper',   who='June Ashby (Room 318)', direction='Whispered through a door. Keeping a secret from someone who will never come.'),
    'tommy':        dict(kokoro='af_sky', voice='Microsoft Zira Desktop',  rate=4, pitch=1.304, fx='child',     who='Tommy Price, aged seven', direction='Playing. Delighted. Inside a wall.'),
    'margaret':     dict(kokoro='bf_emma', voice='Microsoft Zira Desktop',  rate=2, pitch=0.99, fx='gramophone',who='Margaret Harrow', direction='Fond, distracted, changing her dress for the hundredth time.'),
    'paul':         dict(kokoro='am_puck', voice='Microsoft David Desktop', rate=3, pitch=1.016, fx='phone',     who='Paul Fenwick, photographer', direction='Close to the camera, whispering, then too calm.'),
    'ruth':         dict(kokoro='af_sarah', voice='Microsoft Zira Desktop',  rate=3, pitch=0.986, fx='pa',        who='Nurse Ruth Hale', direction='Kind and exhausted, in a tiled room.'),
    'ellen':        dict(kokoro='af_kore', voice='Microsoft Zira Desktop',  rate=2, pitch=0.972, fx='evelyn',    who='Ellen Mercer, Daniel\'s mother', direction='Calling into the dark, and then not calling.'),
    'reflection':   dict(kokoro='am_puck', voice='Microsoft David Desktop', rate=2, pitch=0.982, fx='mirror',    who='Daniel, the reflection', direction='Your own voice, half a beat late, from behind the glass.'),
    # The figures' voices (no two the same: own Kokoro voice, pitch and treatment)
    'fig_porter':   dict(kokoro='am_eric', voice='Microsoft David Desktop', rate=-1, pitch=0.86, fx='orme',     who='A porter (figure)', direction='Deep, courteous, wrong. Saying the same things since 1955.'),
    'fig_dancer':   dict(kokoro='am_liam', voice='Microsoft David Desktop', rate=0, pitch=0.93, fx='gramophone', who='A ballroom guest (figure)', direction='A party voice through smoke, too cheerful.'),
    'fig_partygoer':dict(kokoro='af_river', voice='Microsoft Zira Desktop', rate=0, pitch=0.95, fx='whisper',   who='A woman from the ball (figure)', direction='Whispered, very close, pleading.'),
    'fig_bather':   dict(kokoro='af_jessica', voice='Microsoft Zira Desktop', rate=-1, pitch=0.93, fx='drowned', who='A woman in the bath (figure)', direction='Under the water, frightened, ashamed.'),
    'fig_drowned':  dict(kokoro='bf_lily', voice='Microsoft Zira Desktop', rate=-2, pitch=0.88, fx='drowned',    who='The drowned (figure)', direction='Slow, bubbling, accusing.'),
    'fig_butcher':  dict(kokoro='am_adam', voice='Microsoft David Desktop', rate=-1, pitch=0.82, fx='breathy',   who='A big man from the kitchens (figure)', direction='Heavy breathing between words, pleased.'),
    'fig_tall':     dict(kokoro='bm_daniel', voice='Microsoft David Desktop', rate=-3, pitch=0.8, fx='whisper',  who='A very tall man (figure)', direction='A whisper from too high up.'),
    'fig_nurse':    dict(kokoro='af_nova', voice='Microsoft Zira Desktop', rate=1, pitch=0.97, fx='pa',          who='A night nurse (figure)', direction='Tired and firm, echoing in a tiled ward.'),
    'fig_clown':    dict(kokoro='bm_lewis', voice='Microsoft David Desktop', rate=2, pitch=1.14, fx='mirror',    who='The clown (figure)', direction='Sing-song, childish, doubled.'),
}


# ---------------------------------------------------------------- synthesis
ENGINE = 'kokoro'   # 'kokoro' (Kokoro-82M, Apache-2.0, natural speech) or 'sapi' (the old Windows voices)


def synth(jobs):
    """jobs: list of (path, voice, rate, text). voice is the speaker's Kokoro voice (or SAPI voice for 'sapi')."""
    if ENGINE == 'kokoro':
        tmp = tempfile.mkdtemp(prefix='kamra_vo_')
        jp = os.path.join(tmp, 'jobs.json')
        with open(jp, 'w', encoding='utf-8') as f:
            # SAPI rate -10..10 -> Kokoro speed (rate 3 ~ 1.15x: brisk, conversational)
            json.dump([dict(path=p, voice=v, speed=round(1.0 + r * 0.05, 2), text=t.replace('...', ',')) for p, v, r, t in jobs], f)
        subprocess.run(['uv', 'run', '--python', '3.12', '--with', 'kokoro', '--with', 'soundfile', '--with', 'misaki[en]',
                        'python', os.path.join(HERE, 'kokoro_synth.py'), jp], check=True)
        return
    synth_sapi(jobs)


def synth_sapi(jobs):
    """jobs: list of (path, voice, rate, text). One PowerShell process for all of them."""
    ps = ['Add-Type -AssemblyName System.Speech;',
          '$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(%d, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono);' % SR,
          '$jobs = Get-Content -Raw -Encoding UTF8 $args[0] | ConvertFrom-Json;',
          'foreach ($j in $jobs) { $s = New-Object System.Speech.Synthesis.SpeechSynthesizer; $s.SelectVoice($j.voice); $s.Rate = [int]$j.rate;',
          ' $s.SetOutputToWaveFile($j.path, $fmt); $s.Speak($j.text); $s.Dispose() }']
    tmp = tempfile.mkdtemp(prefix='kamra_vo_')
    jp = os.path.join(tmp, 'jobs.json')
    with open(jp, 'w', encoding='utf-8') as f:
        json.dump([dict(path=p, voice=v, rate=r, text=t.replace('...', ',')) for p, v, r, t in jobs], f)
    sp = os.path.join(tmp, 'synth.ps1')
    with open(sp, 'w', encoding='utf-8') as f:
        f.write('\n'.join(ps))
    subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', sp, jp], check=True)


def read_wav(p):
    with wave.open(p, 'rb') as w:
        n = w.getnframes()
        raw = w.readframes(n)
    return [s / 32768.0 for s in struct.unpack('<%dh' % (len(raw) // 2), raw)]


def write_wav(p, x):
    peak = max(1e-6, max(abs(v) for v in x))
    g = 0.89 / peak
    with wave.open(p, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(struct.pack('<%dh' % len(x), *[int(max(-1.0, min(1.0, v * g)) * 32767) for v in x]))


# ---------------------------------------------------------------- treatments (standard library DSP)
def resample(x, f):
    """Play at f x speed (f < 1: lower and slower)."""
    n = int(len(x) / f)
    out = [0.0] * n
    for i in range(n):
        t = i * f
        j = int(t)
        a = t - j
        out[i] = x[j] * (1 - a) + (x[j + 1] if j + 1 < len(x) else 0.0) * a
    return out


def lowpass(x, hz):
    a = 1 - math.exp(-2 * math.pi * hz / SR)
    y, out = 0.0, []
    for v in x:
        y += a * (v - y)
        out.append(y)
    return out


def highpass(x, hz):
    lp = lowpass(x, hz)
    return [a - b for a, b in zip(x, lp)]


def band(x, lo, hi):
    return lowpass(highpass(x, lo), hi)


def pad(x, seconds):
    return x + [0.0] * int(seconds * SR)


def reverb(x, size=1.0, damp=0.35, mix=0.35, tail=2.0):
    """Schroeder: 4 damped combs in parallel, 2 allpasses in series."""
    x = pad(x, tail)
    n = len(x)
    wet = [0.0] * n
    for d, g in ((1557, 0.84), (1617, 0.83), (1491, 0.82), (1422, 0.81)):
        d = int(d * size)
        buf = [0.0] * n
        lp = 0.0
        for i in range(n):
            fb = buf[i - d] if i >= d else 0.0
            lp = fb * (1 - damp) + lp * damp
            buf[i] = x[i] + lp * g
            wet[i] += fb
    for d, g in ((225, 0.5), (556, 0.5)):
        d = int(d * size)
        out = [0.0] * n
        for i in range(n):
            bd = out[i - d] if i >= d else 0.0
            xd = wet[i - d] if i >= d else 0.0
            out[i] = -g * wet[i] + xd + g * bd
        wet = out
    return [a * (1 - mix) + b * mix * 0.25 for a, b in zip(x, wet)]


def reverse_swell(x, size=1.4):
    """The reverb tail played backwards before the voice: it breathes in before it speaks."""
    r = reverb(list(reversed(x)), size=size, mix=1.0, tail=1.2)
    pre = list(reversed(r))
    lead = len(pre) - len(x)
    out = [p * 0.55 for p in pre]
    for i, v in enumerate(x):
        out[lead + i] += v
    return out


def double(x, delay_ms=22, detune=0.985, level=0.55):
    d = int(SR * delay_ms / 1000)
    y = resample(x, detune)
    n = max(len(x), len(y) + d)
    out = [0.0] * n
    for i, v in enumerate(x):
        out[i] += v
    for i, v in enumerate(y):
        out[i + d] += v * level
    return out


def whisperify(x, rnd):
    """Replace the voiced tone with breath: noise shaped by the speech envelope, plus a ghost of the voice."""
    env, e = [], 0.0
    for v in x:
        e = max(abs(v), e * 0.995)
        env.append(e)
    noise = highpass([rnd.uniform(-1, 1) for _ in x], 1800)
    return [n * en * 1.6 + v * 0.22 for n, en, v in zip(noise, env, x)]


def crackle(x, rnd, density=0.0012, level=0.25, hiss=0.02):
    return [v + (rnd.uniform(-level, level) if rnd.random() < density else 0.0) + rnd.uniform(-hiss, hiss) for v in x]


def dropouts(x, rnd):
    out, gate, hold = [], 1.0, 0
    for v in x:
        if hold <= 0:
            gate = 0.0 if rnd.random() < 0.25 else 1.0
            hold = int(SR * rnd.uniform(0.05, 0.25))
        hold -= 1
        out.append(v * gate)
    return out


def treat(fx, x, rnd):
    if fx == 'voss':
        return reverb(lowpass(double(x, 14, 0.992, 0.45), 6500), size=1.2, mix=0.3, tail=1.6)
    if fx == 'whisper':
        return reverse_swell(reverb(whisperify(x, rnd), size=1.5, mix=0.5, tail=2.5))
    if fx == 'phone':
        return reverb(crackle(band(x, 380, 3100), rnd, 0.002, 0.15, 0.012), size=0.5, mix=0.15, tail=0.6)
    if fx == 'gramophone':
        return reverb(crackle(band(x, 260, 3800), rnd, 0.003, 0.35, 0.03), size=1.6, mix=0.35, tail=2.0)
    if fx == 'boiler':
        return reverb(lowpass(x, 5200), size=1.8, mix=0.4, tail=2.2)
    if fx == 'evelyn':
        return reverse_swell(reverb(double(x, 31, 0.978, 0.3), size=1.9, mix=0.45, tail=2.6))
    if fx == 'child':
        return reverb(lowpass(x, 4200), size=2.2, mix=0.6, tail=3.0)
    if fx == 'inner':
        return reverb(double(x, 9, 0.995, 0.6), size=0.7, mix=0.2, tail=0.8)
    if fx == 'pa':
        return reverb(band(x, 300, 3600), size=2.4, mix=0.55, tail=3.0)
    if fx == 'radio':
        return crackle(dropouts(band(x, 500, 2600), rnd), rnd, 0.01, 0.4, 0.12)
    if fx == 'reader':
        return reverb(lowpass(double(x, 7, 0.996, 0.35), 7000), size=0.6, mix=0.16, tail=0.7)
    if fx == 'drowned':
        return reverse_swell(reverb(lowpass(double(x, 25, 0.97, 0.5), 1900), size=1.7, mix=0.55, tail=2.6))
    if fx == 'orme':
        return reverb(lowpass(double(x, 18, 0.985, 0.6), 4500), size=2.0, mix=0.45, tail=2.8)
    if fx == 'breathy':
        return reverb(lowpass(double(whisperify(x, rnd), 12, 0.98, 0.4), 3800), size=0.9, mix=0.3, tail=1.2)
    if fx == 'mirror':
        return reverse_swell(reverb(double(x, 45, 0.97, 0.75), size=1.3, mix=0.4, tail=2.0))
    return x


# ---------------------------------------------------------------- main
def main():
    os.makedirs(OUT, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix='kamra_vo_raw_')
    jobs, plan = [], []
    only_missing = '--only-missing' in sys.argv
    # --ns=<Namespace>: only that namespace's lines (so one session can make its lines without redoing everyone's)
    only_ns = next((a.split('=', 1)[1] for a in sys.argv if a.startswith('--ns=')), None)
    for ns, key, who, text in LINES:
        if only_ns and ns != only_ns:
            continue
        sp = SPEAKERS[who]
        name = 'VO_%s_%s' % (ns, key)
        if only_missing and os.path.exists(os.path.join(OUT, name + '.wav')):
            continue
        if who == 'chorus':
            # fourteen voices, together: both voices at several pitches, stacked a few milliseconds apart
            parts = []
            chorus = [('am_onyx', 0.86), ('bm_george', 0.92), ('am_michael', 1.0), ('bf_emma', 0.94), ('af_bella', 1.0), ('af_heart', 1.18), ('bm_fable', 0.9)]                 if ENGINE == 'kokoro' else [('Microsoft David Desktop', 0.78), ('Microsoft David Desktop', 0.9), ('Microsoft David Desktop', 1.02),
                                            ('Microsoft Zira Desktop', 0.86), ('Microsoft Zira Desktop', 0.98), ('Microsoft Zira Desktop', 1.25),
                                            ('Microsoft David Desktop', 0.84)]
            for i, (voice, pitch) in enumerate(chorus):
                p = os.path.join(tmp, '%s_%d.wav' % (name, i))
                jobs.append((p, voice, -2, text))
                parts.append((p, pitch))
            plan.append((name, who, parts))
        elif who == 'evelyn_then_daniel':
            a, b = text.split(' | ')
            pa, pb = os.path.join(tmp, name + '_a.wav'), os.path.join(tmp, name + '_b.wav')
            if ENGINE == 'kokoro':
                jobs += [(pa, 'bf_emma', 2, a), (pb, 'am_puck', 2, b)]
            else:
                jobs += [(pa, 'Microsoft Zira Desktop', -1, a), (pb, 'Microsoft David Desktop', -1, b)]
            plan.append((name, who, [(pa, 0.93), (pb, 0.95)]))
        else:
            p = os.path.join(tmp, name + '.wav')
            jobs.append((p, sp['kokoro'] if ENGINE == 'kokoro' else sp['voice'], sp['rate'], text))
            plan.append((name, who, [(p, sp['pitch'])]))
    print('synthesising %d takes...' % len(jobs))
    synth(jobs)
    rnd = random.Random(1999)
    for name, who, parts in plan:
        if who == 'chorus':
            mix = []
            for i, (p, pitch) in enumerate(parts):
                x = resample(read_wav(p), pitch)
                off = int(SR * 0.006 * i)
                if len(mix) < len(x) + off:
                    mix += [0.0] * (len(x) + off - len(mix))
                for j, v in enumerate(x):
                    mix[j + off] += v * 0.5
            y = reverb(mix, size=1.5, mix=0.4, tail=2.5)
        elif who == 'evelyn_then_daniel':
            ev = treat('evelyn', resample(read_wav(parts[0][0]), parts[0][1]), rnd)
            dn = treat('inner', resample(read_wav(parts[1][0]), parts[1][1]), rnd)
            y = ev + [0.0] * int(0.6 * SR) + dn
        else:
            p, pitch = parts[0]
            y = treat(SPEAKERS[who]['fx'], resample(read_wav(p), pitch), rnd)
        write_wav(os.path.join(OUT, name + '.wav'), y)
        print('  %-28s %5.1fs  %s' % (name, len(y) / SR, who))
    write_script()


def write_script():
    rows = ['# KAMRA: voice script', '',
            'Every spoken line in the game. File names are what the game looks for (`VO_<namespace>_<key>.wav` in',
            '`SourceAssets/Generated/Audio/`, imported to `/Game/Kamra/Audio/SFX/`). The current files are **placeholders**',
            'made with the Windows built-in voices by `Tools/Voice/make_voices.py`. Replace them with consented recordings',
            'using the same names, then run the importer.', '']
    for who, sp in SPEAKERS.items():
        mine = [l for l in LINES if l[2] == who]
        if not mine:
            continue
        rows += ['## %s' % sp['who'], '', '*%s*' % sp['direction'], '', '| File | Line |', '|---|---|']
        rows += ['| `VO_%s_%s` | %s |' % (ns, key, text.replace('|', '/')) for ns, key, _, text in mine]
        rows.append('')
    with open(SCRIPT_MD, 'w', encoding='utf-8') as f:
        f.write('\n'.join(rows))


if __name__ == '__main__':
    main()
