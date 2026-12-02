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
    (S, 'H0a', 'harrow', "Harrow. A guest, yes. I'm waiting for my wife. She went up to change for dinner. When did I check in? Oh, I never checked out, old man. Not quite the same thing."),
    (S, 'H0b', 'harrow', "Marvellous place. Do you know the east wing? Quiet hours. They're very strict about the quiet hours."),
    (S, 'H1a', 'harrow', "My wife? Still changing for dinner. Since 1955, I suppose, if you want to be tiresome about it. You've been here before, haven't you? You sat just there. You liked this tune."),
    (S, 'H1b', 'harrow', "The fire? There wasn't a fire. There was a storm, and the doctor, and the doors were locked from outside. Fire is what they wrote down afterwards."),
    (S, 'H2a', 'harrow', "I don't believe we've been introduced. Are you staff? You have the look of staff. No. Of a patient. It's the hands."),
    (S, 'H2b', 'harrow', "Doctor Voss used to sit where you're standing and listen to me play. He said music was a corridor you could walk back down. I don't care for corridors."),
    (S, 'H3a', 'harrow', "She's not coming down, is she. My wife. I've known for years. It's easier to wait. You know that better than anyone, Danny."),
    (S, 'H3b', 'harrow', "Everyone at the table tonight is someone you've met. Don't sit at the head. That chair isn't for you."),
    # Arthur Bell, by the boiler
    (S, 'A0a', 'arthur', "You're the new man. Inspection, is it? They told me I'd abandoned the place. I'm still here, aren't I. Somebody has to keep the boiler lit."),
    (S, 'A0b', 'arthur', "It changes at night. Not much. A door here and there. Keep to the rooms you know, and don't go in the labyrinth after dark. And don't go in the east wing. You'll want to. Don't."),
    (S, 'A1a', 'arthur', "Have we met? You've got a face I know. From the valley, maybe. From before."),
    (S, 'A1b', 'arthur', "Someone walks about above the third floor at night. There's nothing above the third floor. I go up with a torch and there's just the roof, and the snow, and the footsteps carry on under me."),
    (S, 'A2a', 'arthur', "You always come back here, Danny. Every winter. Every single time. Inspector this year, is it? Last year you were a guest. The year before, you said you were the doctor."),
    (S, 'A2b', 'arthur', "I used to walk you round the labyrinth. Holding your arm. You'd stop at the little door, and you'd cry, and you'd never once open it."),
    (S, 'A3a', 'arthur', "I'm not the caretaker. I was never the caretaker. I was on nights on Ward C. You knew that. You gave me the name off a mailbox in the valley."),
    (S, 'A3b', 'arthur', "You had the lighter. Nobody knows how you got the lighter. I got Evelyn as far as the stairs. I couldn't get her any further."),
    # Evelyn, by the library fire
    (S, 'E0a', 'evelyn', "Daniel. You came. I knew you'd come. ... You remember that much, then."),
    (S, 'E0b', 'evelyn', "It's warm in here. Stay in the warm, Daniel. Don't go out to the labyrinth. Please. Not this time."),
    (S, 'E1a', 'evelyn', "Do I know you? ... I'm sorry. Are you a guest? Are you meant to be in this part of the building?"),
    (S, 'E1b', 'evelyn', "The east wing is closed. There was an accident. I'm not supposed to talk about it. ... You're not supposed to be out of your room."),
    (S, 'E2a', 'evelyn', "You think I was your wife. ... I sat with you for three years, Daniel. I held your hand when you couldn't sleep. That's not nothing. But it isn't that."),
    (S, 'E2b', 'evelyn', "Voss thinks if you walk the room enough times you'll remember. I think every time you walk it, you build a new room. You're very good at rooms."),
    (S, 'E3a', 'evelyn', "You promised you wouldn't leave me here. ... You left Charlotte. And then you left me. You're very good at leaving, Danny."),
    (S, 'E3b', 'evelyn', "There's smoke in the corridor. Can you smell it? You can always smell it. It's December the fourteenth. It's always December the fourteenth."),
    # Dr. Voss, the night manager
    (S, 'V0', 'voss', "Mister Mercer. We've been expecting you. The keys you need are all here. Take your time. Everybody does."),
    (S, 'V1', 'voss', "You keep asking what happened here. ... You've never once asked what you did."),
    (S, 'V2', 'voss', "The labyrinth will be cold tonight. Dress warmly. And when you reach the little door, this time, open it."),
    (S, 'V3', 'voss', "You know who I am. You have always known. Sit down, Daniel, and tell me about your sister."),
    (S, 'V4', 'voss', "You shouldn't have come up. ... There is only one room left on the board. You know which one. Your room is ready, Mister Mercer."),
    (K, 'WhatAnswer', 'voss', "You keep asking what happened here. You've never once asked what you did."),
    (K, 'VossAnswer', 'voss', "I am the only person who ever understood you, Daniel. And I am the reason you are still here. Both of those are true. Decide which one you can live with."),
    (K, 'Expecting', 'voss_whisper', "We've been expecting you."),
    # The hotel's voices
    (S, 'W4', 'voss_phone', "He's standing by the desk now. He's looking at the telephone. Don't turn round, Daniel."),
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
    ('KamraPuzzle', 'PhoneOperator', 'operator', "Operator. The manager's safe? Mister Voss always set it to the night it happened. The day, then the month. Will there be anything else?"),
    ('KamraPuzzle', 'PhoneCharlotte', 'charlotte', "It's cold, Danny. Are you coming up?"),
    ('KamraPuzzle', 'PhoneEvelyn', 'evelyn', "Room three nineteen. ... You shouldn't have brought him here. ... You know exactly who I am."),
    ('KamraPuzzle', 'PhoneVoss', 'voss_phone', "Ward C, nurses' station. Patient zero one four, is that you? You should be in your room, Daniel. We've been expecting your call."),
    ('KamraPuzzle', 'PhoneHarrow', 'harrow', "Harrow? Harrow's still at the piano."),
    # Endings
    (K, 'AcceptTitle', 'daniel', "I'm sorry. I should have come back."),
    (K, 'ClosingTitle', 'daniel', "I remember now."),
    (K, 'SecretTitle', 'evelyn', "You finally found me."),
    (K, 'LoopTitle', 'voss_phone', "Welcome back, Mister Mercer."),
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
    return out


LINES += game_lines()

# speaker: base voice, SAPI rate (-10..10), resample factor (<1 lower+slower), treatment
SPEAKERS = {
    'voss':         dict(voice='Microsoft David Desktop', rate=0, pitch=0.86, fx='voss',      who='Dr. Elias Voss (the night manager)', direction='Calm, educated, unhurried. Never raises his voice. Too close to the microphone.'),
    'voss_whisper': dict(voice='Microsoft David Desktop', rate=-1, pitch=0.84, fx='whisper',   who='Dr. Elias Voss', direction='From right behind your ear. A whisper.'),
    'voss_phone':   dict(voice='Microsoft David Desktop', rate=0, pitch=0.9,  fx='phone',     who='Dr. Elias Voss, on the telephone', direction='Over a bad line, very gentle.'),
    'harrow':       dict(voice='Microsoft David Desktop', rate=-1, pitch=0.93, fx='gramophone',who='Mr. Harrow', direction='An old gentleman, charming, faintly drunk, as if from a 1950s recording.'),
    'arthur':       dict(voice='Microsoft David Desktop', rate=1, pitch=1.04, fx='boiler',    who='Arthur Bell', direction='Plain-spoken working man, tired, kind, then accusing.'),
    'evelyn':       dict(voice='Microsoft Zira Desktop',  rate=-1, pitch=0.93, fx='evelyn',    who='Evelyn', direction='Soft and close. Loving, then frightened, then a stranger, then grieving.'),
    'charlotte':    dict(voice='Microsoft Zira Desktop',  rate=0, pitch=1.32, fx='child',     who='Charlotte (six)', direction='Small, cold, far away, patient.'),
    'waitress':     dict(voice='Microsoft Zira Desktop',  rate=-2, pitch=0.86, fx='whisper',   who='The Waitress', direction='Whispered, from the next room.'),
    'daniel':       dict(voice='Microsoft David Desktop', rate=-1, pitch=0.95, fx='inner',     who='Daniel Mercer', direction='Barely holding together.'),
    'operator':     dict(voice='Microsoft Zira Desktop',  rate=0,  pitch=0.98, fx='phone',     who='The hotel operator', direction='Bored, very far away, over the house line.'),
    'pa':           dict(voice='Microsoft David Desktop', rate=1, pitch=0.97, fx='pa',        who='The public address', direction='Institutional, flat, echoing down tiled corridors.'),
    'radio':        dict(voice='Microsoft David Desktop', rate=1,  pitch=1.0,  fx='radio',     who='The car radio', direction='An emergency broadcast breaking up into static.'),
    'chorus':       dict(voice='Microsoft David Desktop', rate=-2, pitch=0.9,  fx='chorus',    who='Fourteen voices at once', direction='Every guest at the table, together, flat.'),
    'evelyn_then_daniel': dict(voice='Microsoft Zira Desktop', rate=-1, pitch=0.93, fx='evelyn', who='Evelyn, then Daniel', direction='She calls; he answers himself.'),
    # Reading aloud: every document, in Daniel's head
    'reader':       dict(voice='Microsoft David Desktop', rate=-1, pitch=0.95, fx='reader',    who='Daniel, reading to himself', direction='Quiet, close, a little unsteady. Reading in a cold room with a torch.'),
    # The guest-room nightmares
    'agnes':        dict(voice='Microsoft Zira Desktop',  rate=-2, pitch=0.9,  fx='drowned',   who='Agnes Kell (Room 313, 1955)', direction='From under water. Polite, terrified, very tired.'),
    'lorna':        dict(voice='Microsoft Zira Desktop',  rate=0,  pitch=1.0,  fx='gramophone',who='Lorna Vale, hostess of the Winter Ball', direction='Bright party voice, cracking at the edges.'),
    'orme':         dict(voice='Microsoft David Desktop', rate=-3, pitch=0.78, fx='orme',      who='Silas Orme, the bell captain', direction='Very low, very patient, never raised.'),
    'june':         dict(voice='Microsoft Zira Desktop',  rate=-2, pitch=0.95, fx='whisper',   who='June Ashby (Room 318)', direction='Whispered through a door. Keeping a secret from someone who will never come.'),
    'tommy':        dict(voice='Microsoft Zira Desktop',  rate=1,  pitch=1.38, fx='child',     who='Tommy Price, aged seven', direction='Playing. Delighted. Inside a wall.'),
    'margaret':     dict(voice='Microsoft Zira Desktop',  rate=-1, pitch=0.97, fx='gramophone',who='Margaret Harrow', direction='Fond, distracted, changing her dress for the hundredth time.'),
    'paul':         dict(voice='Microsoft David Desktop', rate=0,  pitch=1.02, fx='phone',     who='Paul Fenwick, photographer', direction='Close to the camera, whispering, then too calm.'),
    'ruth':         dict(voice='Microsoft Zira Desktop',  rate=0,  pitch=0.96, fx='pa',        who='Nurse Ruth Hale', direction='Kind and exhausted, in a tiled room.'),
    'ellen':        dict(voice='Microsoft Zira Desktop',  rate=-1, pitch=0.92, fx='evelyn',    who='Ellen Mercer, Daniel\'s mother', direction='Calling into the dark, and then not calling.'),
    'reflection':   dict(voice='Microsoft David Desktop', rate=-1, pitch=0.95, fx='mirror',    who='Daniel, the reflection', direction='Your own voice, half a beat late, from behind the glass.'),
}


# ---------------------------------------------------------------- synthesis (System.Speech via PowerShell)
def synth(jobs):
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
    if fx == 'mirror':
        return reverse_swell(reverb(double(x, 45, 0.97, 0.75), size=1.3, mix=0.4, tail=2.0))
    return x


# ---------------------------------------------------------------- main
def main():
    os.makedirs(OUT, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix='kamra_vo_raw_')
    jobs, plan = [], []
    only_missing = '--only-missing' in sys.argv
    for ns, key, who, text in LINES:
        sp = SPEAKERS[who]
        name = 'VO_%s_%s' % (ns, key)
        if only_missing and os.path.exists(os.path.join(OUT, name + '.wav')):
            continue
        if who == 'chorus':
            # fourteen voices, together: both voices at several pitches, stacked a few milliseconds apart
            parts = []
            for i, (voice, pitch) in enumerate([('Microsoft David Desktop', 0.78), ('Microsoft David Desktop', 0.9), ('Microsoft David Desktop', 1.02),
                                                ('Microsoft Zira Desktop', 0.86), ('Microsoft Zira Desktop', 0.98), ('Microsoft Zira Desktop', 1.25),
                                                ('Microsoft David Desktop', 0.84)]):
                p = os.path.join(tmp, '%s_%d.wav' % (name, i))
                jobs.append((p, voice, -2, text))
                parts.append((p, pitch))
            plan.append((name, who, parts))
        elif who == 'evelyn_then_daniel':
            a, b = text.split(' | ')
            pa, pb = os.path.join(tmp, name + '_a.wav'), os.path.join(tmp, name + '_b.wav')
            jobs += [(pa, 'Microsoft Zira Desktop', -1, a), (pb, 'Microsoft David Desktop', -1, b)]
            plan.append((name, who, [(pa, 0.93), (pb, 0.95)]))
        else:
            p = os.path.join(tmp, name + '.wav')
            jobs.append((p, sp['voice'], sp['rate'], text))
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
