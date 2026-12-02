"""KAMRA - original hotel music, composed and synthesised here (standard library only).

Two pieces, each in a clean and a warped version:
  MUS_Hotel_Lounge_Loop        a slow lounge piece on an old piano and soft organ (lobby, grand hall, nights 1-2)
  MUS_Hotel_Lounge_Warped_Loop the same, slowed, wow-and-flutter, half drowned (nights 3-5)
  MUS_Ballroom_Waltz_Loop      a 3/4 waltz on a scratchy gramophone (the ballroom, nights 1-2)
  MUS_Ballroom_Waltz_Warped_Loop the waltz, wrong: slower, sagging pitch, a skip in the record (nights 3-5)
  SFX_Piano_Note_C..B          single notes for the piano puzzle

    python Tools/Audio/make_music.py      # writes SourceAssets/Generated/Audio/MUS_*.wav

All melodies and harmony are original to this project.
"""
import math, os, random, struct, wave

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(REPO, 'SourceAssets', 'Generated', 'Audio')
SR = 22050


def midi(n):
    return 440.0 * 2 ** ((n - 69) / 12.0)


def piano(freq, dur, vel=0.6):
    """A plucked, slightly out-of-tune old upright: three detuned partial stacks with a fast decay."""
    n = int(dur * SR)
    out = [0.0] * n
    for det in (-0.0025, 0.0, 0.0031):
        f = freq * (1 + det)
        for k, a in ((1, 1.0), (2, 0.42), (3, 0.2), (4, 0.11), (5, 0.05)):
            w = 2 * math.pi * f * k / SR
            decay = 2.2 + k * 1.3
            for i in range(n):
                t = i / SR
                out[i] += a * math.sin(w * i) * math.exp(-decay * t) / 3.0
    att = int(0.004 * SR)
    for i in range(min(att, n)):
        out[i] *= i / att
    return [v * vel for v in out]


def organ(freq, dur, vel=0.25):
    """Soft reed organ pad: slow attack and release, gentle vibrato."""
    n = int(dur * SR)
    out = []
    for i in range(n):
        t = i / SR
        vib = 1 + 0.003 * math.sin(2 * math.pi * 5.2 * t)
        ph = 2 * math.pi * freq * vib * t
        s = math.sin(ph) + 0.35 * math.sin(2 * ph) + 0.15 * math.sin(3 * ph)
        env = min(1.0, t / 0.25) * min(1.0, (dur - t) / 0.35)
        out.append(s * env * vel / 1.5)
    return out


def mix_into(buf, part, at):
    i0 = int(at * SR)
    if len(buf) < i0 + len(part):
        buf.extend([0.0] * (i0 + len(part) - len(buf)))
    for i, v in enumerate(part):
        buf[i0 + i] += v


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


def reverb(x, size=1.0, mix=0.3, damp=0.4):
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


def warp(x, speed=0.86, wow=0.012, flutter=0.004, rnd=None):
    """Tape that is wrong: slower, pitch sagging and wobbling."""
    out, t = [], 0.0
    i = 0
    while t < len(x) - 2:
        j = int(t)
        a = t - j
        out.append(x[j] * (1 - a) + x[j + 1] * a)
        time = i / SR
        rate = speed * (1 + wow * math.sin(2 * math.pi * 0.35 * time) + flutter * math.sin(2 * math.pi * 7.0 * time))
        rate *= 1 - 0.04 * max(0.0, math.sin(2 * math.pi * 0.05 * time)) ** 8   # now and then it sags hard
        t += rate
        i += 1
    return out


def crackle(x, rnd, density=0.002, level=0.3, hiss=0.012):
    return [v + (rnd.uniform(-level, level) if rnd.random() < density else 0.0) + rnd.uniform(-hiss, hiss) for v in x]


def skip(x, rnd, every=9.0, length=0.35):
    """A record that sticks: now and then a fragment repeats."""
    out = list(x)
    t = every
    while t * SR < len(x) - SR:
        i0 = int(t * SR)
        seg = x[i0:i0 + int(length * SR)]
        for rep in range(2):
            j = i0 + int(length * SR) * (rep + 1)
            for k, v in enumerate(seg):
                if j + k < len(out):
                    out[j + k] = v
        t += every * rnd.uniform(0.8, 1.3)
    return out


def loop_seamless(x, fade=1.5):
    """Crossfade the tail into the head so the file loops without a click."""
    f = int(fade * SR)
    head, body, tail = x[:f], x[f:-f], x[-f:]
    return [body[i] if i >= f else body[i] for i in range(len(body))] if len(x) < 3 * f else \
        [h * (i / f) + t * (1 - i / f) for i, (h, t) in enumerate(zip(head, tail))] + body


def write(name, x):
    peak = max(1e-6, max(abs(v) for v in x))
    g = 0.8 / peak
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(struct.pack('<%dh' % len(x), *[int(max(-1, min(1, v * g)) * 32767) for v in x]))
    print('  %-34s %5.1fs' % (name, len(x) / SR))


# ---------------------------------------------------------------- the lounge piece (4/4, 66 bpm, A minor - C - F - E)
def lounge():
    beat = 60.0 / 66
    chords = [(57, 60, 64), (53, 57, 60), (48, 52, 55), (52, 56, 59),     # Am  F  C  E
              (57, 60, 64), (50, 53, 57), (52, 56, 59), (52, 56, 59)]     # Am  Dm E  E
    melody = [  # (beat offset in bar, midi, length in beats)
        [(0, 76, 1.5), (1.5, 74, 0.5), (2, 72, 1), (3, 71, 1)],
        [(0, 72, 2), (2, 69, 2)],
        [(0, 67, 1), (1, 69, 0.5), (1.5, 72, 1.5), (3, 76, 1)],
        [(0, 75, 3), (3, 71, 1)],
        [(0, 76, 1), (1, 77, 1), (2, 76, 1), (3, 72, 1)],
        [(0, 74, 2), (2, 69, 1), (3, 72, 1)],
        [(0, 71, 1.5), (1.5, 72, 0.5), (2, 74, 2)],
        [(0, 68, 2.5), (2.5, 71, 1.5)],
    ]
    buf = []
    for rep in range(2):
        for bar, (ch, mel) in enumerate(zip(chords, melody)):
            t0 = (rep * 8 + bar) * 4 * beat
            mix_into(buf, organ(midi(ch[0] - 12), 4 * beat + 0.3, 0.22), t0)
            for k, n in enumerate(ch):
                mix_into(buf, organ(midi(n), 4 * beat + 0.3, 0.12), t0)
                mix_into(buf, piano(midi(n), 1.6, 0.18), t0 + beat * (1 + k * 0.08))     # soft broken chord on beat 2
                mix_into(buf, piano(midi(n), 1.4, 0.12), t0 + beat * 3)
            for off, note, ln in mel:
                if rep == 1 and bar % 2 == 1:
                    note -= 12                                                            # second time round: lower, sadder
                mix_into(buf, piano(midi(note), ln * beat + 0.8, 0.5), t0 + off * beat)
    return buf


# ---------------------------------------------------------------- the waltz (3/4, 92 bpm, D minor - G minor - A - D minor)
def waltz():
    beat = 60.0 / 92
    bars = [((50, 53, 57), [(0, 74, 2), (2, 72, 1)]), ((50, 53, 57), [(0, 69, 3)]),
            ((55, 58, 62), [(0, 70, 1), (1, 72, 1), (2, 74, 1)]), ((55, 58, 62), [(0, 74, 2), (2, 70, 1)]),
            ((57, 61, 64), [(0, 73, 1.5), (1.5, 72, 0.5), (2, 70, 1)]), ((57, 61, 64), [(0, 69, 3)]),
            ((50, 53, 57), [(0, 74, 1), (1, 77, 1), (2, 76, 1)]), ((52, 55, 58), [(0, 73, 3)]),
            ((53, 57, 60), [(0, 77, 2), (2, 76, 1)]), ((50, 53, 57), [(0, 74, 2), (2, 72, 1)]),
            ((57, 61, 64), [(0, 69, 1), (1, 73, 1), (2, 76, 1)]), ((50, 53, 57), [(0, 74, 3)])]
    buf = []
    for rep in range(2):
        for i, (ch, mel) in enumerate(bars):
            t0 = (rep * len(bars) + i) * 3 * beat
            mix_into(buf, piano(midi(ch[0] - 12), 1.2, 0.45), t0)                     # oom
            for b in (1, 2):                                                          # pah pah
                for n in ch:
                    mix_into(buf, piano(midi(n), 0.6, 0.16), t0 + b * beat)
            for n in ch:
                mix_into(buf, organ(midi(n), 3 * beat + 0.2, 0.08), t0)             # strings, far away
            for off, note, ln in mel:
                mix_into(buf, piano(midi(note), ln * beat + 0.6, 0.46), t0 + off * beat)
    return buf


def piano_notes(rnd):
    """Single notes for the ballroom piano puzzle (C4..B4), on the same old upright."""
    for n, k in zip(['C', 'D', 'E', 'F', 'G', 'A', 'B'], [60, 62, 64, 65, 67, 69, 71]):
        x = reverb(lowpass(piano(midi(k), 2.2, 0.8), 4800), 1.4, 0.3)
        write('SFX_Piano_Note_' + n, crackle(x, rnd, 0.0005, 0.08, 0.002))


def main():
    os.makedirs(OUT, exist_ok=True)
    rnd = random.Random(1955)
    print('composing...')
    lo = lounge()
    clean = reverb(lowpass(lo, 5200), 1.3, 0.28)
    write('MUS_Hotel_Lounge_Loop', loop_seamless(crackle(clean, rnd, 0.0008, 0.12, 0.004)))
    wrong = reverb(lowpass(warp(lo, 0.84, 0.018, 0.006), 3600), 2.2, 0.55)
    write('MUS_Hotel_Lounge_Warped_Loop', loop_seamless(crackle(wrong, rnd, 0.002, 0.25, 0.01)))
    wa = waltz()
    gramo = reverb(highpass(lowpass(wa, 3800), 260), 1.6, 0.32)
    write('MUS_Ballroom_Waltz_Loop', loop_seamless(crackle(gramo, rnd, 0.004, 0.35, 0.02)))
    sick = reverb(highpass(lowpass(skip(warp(wa, 0.8, 0.025, 0.008), rnd, 8.0, 0.3), 3000), 300), 2.4, 0.5)
    write('MUS_Ballroom_Waltz_Warped_Loop', loop_seamless(crackle(sick, rnd, 0.006, 0.45, 0.025)))
    piano_notes(random.Random(7))


if __name__ == '__main__':
    main()
