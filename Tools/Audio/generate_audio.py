#!/usr/bin/env python3
"""KAMRA procedural sound generator.

Every sound in the vertical-slice set is synthesised from scratch here: filtered
noise, modal (resonant-body) synthesis, stick-slip friction, additive tones and
convolution with synthetic room impulse responses. No samples, no third-party
audio, no AI generation. Output is deterministic: each sound draws from a
NumPy Generator seeded with the CRC32 of its file name.

Run from the repository root:

    uv run --with numpy --with scipy Tools/Audio/generate_audio.py

Options:
    --out DIR        output folder (default SourceAssets/Generated/Audio)
    --only TEXT ...  only build sounds whose name contains any TEXT (skips manifest)
    --no-manifest    do not rewrite Docs/assets/AUDIO_MANIFEST.md

Formats: 48 kHz, 16-bit PCM WAV with TPDF dither. Point sources are mono,
ambience beds and the scare sting are stereo. Loops are built seamless (either
fully periodic or with an equal-power crossfade of the tail into the head) and
the seam is verified after writing.
"""

from __future__ import annotations

import argparse
import sys
import time
import zlib
from dataclasses import dataclass, field
from pathlib import Path
from typing import Callable

import numpy as np
from scipy import signal
from scipy.interpolate import PchipInterpolator
from scipy.io import wavfile

SR = 48_000
ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUT = ROOT / "SourceAssets" / "Generated" / "Audio"
MANIFEST = ROOT / "Docs" / "assets" / "AUDIO_MANIFEST.md"

AMBIENCE_DB = -12.0
SFX_DB = -3.0


# ---------------------------------------------------------------------------
# Registry
# ---------------------------------------------------------------------------

@dataclass
class Spec:
    name: str
    fn: Callable
    kwargs: dict = field(default_factory=dict)
    loop: bool = False
    stereo: bool = False
    target_db: float = SFX_DB
    use: str = ""

    @property
    def generator(self) -> str:
        args = ", ".join(f"{k}={v}" for k, v in self.kwargs.items())
        return f"`{self.fn.__name__}({args})`"


REGISTRY: list[Spec] = []


# The mix (Robin, 8 Dec 2026: "more professionally made"). Every sound used to peak at -3 dB, so a menu tick hit as hard
# as a scare. Peak targets by role: stings at the top, creatures present, foley and UI quiet, room detail far back.
MIX = {
    # stingers: the only things allowed at the top
    "SFX_Scare_Sting_01": -3, "SFX_Death_Sting": -3, "SFX_Death_Scream": -3, "SFX_Blink_Scare": -4,
    "SFX_SecondExit_Appear": -6, "SFX_Expedition_Enter": -6, "SFX_Ending_DoorsOpen_Dawn": -6, "SFX_Glass_Break": -6,
    # creatures: present and close, not deafening
    "SFX_Creature_Screech": -4, "SFX_Creature_Charge": -5, "SFX_Shear_Lunge": -5, "SFX_Choir_Lunge": -5, "SFX_Drowned_Grab": -5,
    "SFX_Choir_Reveal": -6, "SFX_Creature_Clicks": -8, "SFX_Drowned_Surface": -8, "SFX_Creature_Crawl_Loop": -10,
    "SFX_Familiar_Vanish": -10, "SFX_Creature_Breath_Loop": -12, "SFX_Shear_Blade_Scrape_Loop": -12, "SFX_Familiar_Footsteps": -12,
    "SFX_Choir_Breath_Loop": -14, "SFX_Wall_Scratch_Loop": -14,
    # events you cause: clear but below the creatures
    "SFX_Camera_Flash": -8, "SFX_Seal_Break": -8, "SFX_Evidence_Found": -8, "SFX_Expedition_Exit_Relief": -8,
    "SFX_Desk_Bell": -10, "SFX_Bottle_Throw": -10, "SFX_Wall_Knock_Hollow": -10, "SFX_Wall_Knock_Solid": -10, "SFX_Attendant_Appear": -10,
    "SFX_Heartbeat_Loop": -9, "SFX_Photo_Pickup": -12, "SFX_Key_Handover": -12, "SFX_Elevator_Ding": -12, "SFX_Elevator_Doors": -12,
    "SFX_Nursery_MusicBox": -12, "SFX_Player_Breath_Hide_Loop": -12,
    # foley and UI: quiet
    "SFX_Pickup": -14, "SFX_Key_Pickup": -14, "SFX_EvidenceBoard_Pin": -14, "SFX_Register_Sign": -14, "SFX_Hide_UnderBed": -14,
    "SFX_Portrait_Turn": -14, "SFX_Typewriter_Key": -16, "SFX_Candle_Light": -16, "SFX_Candle_Snuff": -16,
    "SFX_Flashlight_Click": -18, "SFX_Light_Flicker": -18, "SFX_UI_Hover": -18, "SFX_UI_Confirm": -13, "SFX_UI_Back": -14,
    # room detail: far back
    # variant groups (keyed by their template name)
    "SFX_Footstep_Carpet_{v:02d}": -16, "SFX_Footstep_Wood_{v:02d}": -14, "SFX_Water_Wade_{v:02d}": -12,
    "SFX_Knock_Distant_{v:02d}": -10, "SFX_Creature_Step_{v:02d}": -8, "SFX_Shear_Step_{v:02d}": -8, "SFX_Shear_Snip_{v:02d}": -7,
    "SFX_Hollow_Move_{v:02d}": -9, "SFX_Shriek_{v:02d}": -4, "SFX_Player_Gasp_{v:02d}": -10, "SFX_Blood_Gurgle_{v:02d}": -12,
    "SFX_Clock_Tick_Loop": -20, "SFX_Water_Drip_Loop": -20, "SFX_Blood_Drip_Loop": -20, "SFX_Attendant_Hum_Loop": -22,
}


def sound(name, *, loop=False, stereo=False, target_db=SFX_DB, use="", variants=None):
    def deco(fn):
        for v in (variants or [None]):
            kwargs = {} if v is None else {"variant": v}
            full = name.format(v=v) if v is not None else name
            REGISTRY.append(Spec(full, fn, kwargs, loop, stereo, MIX.get(full, MIX.get(name, target_db)), use))
        return fn
    return deco


def rng_for(name: str) -> np.random.Generator:
    return np.random.default_rng(zlib.crc32(name.encode("utf-8")))


# ---------------------------------------------------------------------------
# DSP helpers
# ---------------------------------------------------------------------------

def secs(s: float) -> int:
    return int(round(s * SR))


def tvec(n: int) -> np.ndarray:
    return np.arange(n) / SR


def db(v: float) -> float:
    return 10.0 ** (v / 20.0)


def nrm(x):
    """Peak-normalise to 1."""
    p = np.max(np.abs(x))
    return x / p if p > 0 else x


def rmsn(x):
    """RMS-normalise to 1."""
    r = np.sqrt(np.mean(np.square(x)))
    return x / r if r > 0 else x


def white(rng, n):
    return rng.standard_normal(n)


def _coloured(rng, n, exponent):
    spec = np.fft.rfft(rng.standard_normal(n))
    f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 20.0)
    spec *= f ** (-exponent / 2.0)
    spec[0] = 0.0
    return rmsn(np.fft.irfft(spec, n))


def pink(rng, n):
    """1/f noise. Built in the frequency domain, so it is circular (loops)."""
    return _coloured(rng, n, 1.0)


def brown(rng, n):
    """1/f^2 noise, floored at 20 Hz. Circular."""
    return _coloured(rng, n, 2.0)


def _filt(x, kind, freq, order):
    sos = signal.butter(order, freq, btype=kind, fs=SR, output="sos")
    return signal.sosfilt(sos, x, axis=-1)


def lp(x, f, order=2):
    return _filt(x, "lowpass", f, order)


def hp(x, f, order=2):
    return _filt(x, "highpass", f, order)


def bp(x, lo, hi, order=2):
    return _filt(x, "bandpass", [lo, hi], order)


def reson(x, f, q):
    """Two-pole resonator (unity gain at centre)."""
    b, a = signal.iirpeak(f, q, fs=SR)
    return signal.lfilter(b, a, x, axis=-1)


def fft_band(x, lo=None, hi=None, order=2):
    """Zero-phase, circular Butterworth-magnitude band filter (keeps loops periodic)."""
    n = x.shape[-1]
    f = np.fft.rfftfreq(n, 1 / SR)
    g = np.ones_like(f)
    if hi:
        g /= np.sqrt(1 + (f / hi) ** (2 * order))
    if lo:
        g /= np.sqrt(1 + (lo / np.maximum(f, 1e-3)) ** (2 * order))
    return np.fft.irfft(np.fft.rfft(x, axis=-1) * g, n, axis=-1)


def fft_gauss(x, centres, bw_oct):
    """Circular narrow-band filter: sum of log-Gaussian bands."""
    n = x.shape[-1]
    f = np.maximum(np.fft.rfftfreq(n, 1 / SR), 1.0)
    g = sum(a * gauss_band(f, fc, bw_oct) for fc, a in centres)
    return np.fft.irfft(np.fft.rfft(x) * g, n)


def gauss_band(f, fc, bw_oct):
    return np.exp(-0.5 * (np.log2(np.maximum(f, 1.0) / fc) / bw_oct) ** 2)


def control(rng, n, rate, lo=0.0, hi=1.0):
    """Smooth random control signal (monotone cubic through random points)."""
    npts = int(np.ceil(n / SR * rate)) + 4
    xs = (np.arange(npts) - 1) * SR / rate
    ys = rng.random(npts)
    y = PchipInterpolator(xs, ys)(np.arange(n))
    return lo + (hi - lo) * np.clip(y, 0.0, 1.0)


def at(ctrl, t):
    """Sample a per-sample control at STFT frame times t (seconds)."""
    t = np.asarray(t)
    return np.interp(t.ravel(), np.arange(len(ctrl)) / SR, ctrl).reshape(t.shape)


def stft_shape(x, gain_fn, nper=4096):
    """Time-varying spectral shaping: gain_fn(f[:,None], t[None,:]) -> gains."""
    hop = nper // 4
    f, t, z = signal.stft(x, fs=SR, nperseg=nper, noverlap=nper - hop)
    g = gain_fn(f[:, None], t[None, :])
    _, y = signal.istft(z * g, fs=SR, nperseg=nper, noverlap=nper - hop)
    out = np.zeros(len(x))
    m = min(len(x), len(y))
    out[:m] = y[:m]
    return out


def decay_env(n, t60, attack=0.0005):
    t = tvec(n)
    a = np.minimum(1.0, t / attack) if attack > 0 else 1.0
    return a * np.exp(-6.91 * t / t60)


def hump(n, power=1.0):
    return np.sin(np.pi * np.linspace(0, 1, n)) ** power


def glide(n, pts):
    """Piecewise-linear curve; pts = [(position 0..1, value), ...]."""
    xs, ys = zip(*pts)
    return np.interp(np.linspace(0, 1, n), xs, ys)


def burst(rng, dur, t60, lo=None, hi=None, attack=0.0003):
    """Decaying noise burst: the excitation for impacts."""
    n = secs(dur)
    x = rng.standard_normal(n) * decay_env(n, t60, attack)
    if lo:
        x = hp(x, lo)
    if hi:
        x = lp(x, hi)
    return x


def mix(*parts):
    """Sum 1-D arrays of different lengths (zero-padded to the longest)."""
    out = np.zeros(max(len(p) for p in parts))
    for p in parts:
        out[:len(p)] += p
    return out


def place(buf, x, t, gain=1.0, pan=None):
    """Mix x into buf at time t. Mono into stereo uses a constant-power pan (-1..1)."""
    i = secs(t)
    if i >= buf.shape[-1]:
        return
    x = np.asarray(x) * gain
    if buf.ndim == 2 and x.ndim == 1:
        a = ((pan or 0.0) + 1.0) * np.pi / 4.0
        x = np.vstack([np.cos(a) * x, np.sin(a) * x])
    m = min(x.shape[-1], buf.shape[-1] - i)
    buf[..., i:i + m] += x[..., :m]


# --- resonant bodies -------------------------------------------------------

def strike(exc, modes, dur):
    """Modal synthesis: excitation convolved with a bank of damped sinusoids."""
    n = secs(dur)
    t = tvec(n)
    ir = np.zeros(n)
    for f, t60, a in modes:
        if 20.0 < f < 0.45 * SR:
            ir += a * np.exp(-6.91 * t / t60) * np.sin(2 * np.pi * f * t)
    return signal.fftconvolve(exc, ir)


def _modes(rng, f0, ratios, decays, amps, t60, jitter):
    j = rng.uniform(1 - jitter, 1 + jitter, len(ratios))
    return [(f0 * r * k, t60 * d, a) for r, d, a, k in zip(ratios, decays, amps, j)]


def wood(rng, f0, t60=0.2, jitter=0.03):
    return _modes(rng, f0, [1, 1.71, 2.45, 3.3, 4.6, 6.1, 7.8],
                  [1, .75, .6, .45, .35, .28, .2], [1, .6, .5, .35, .25, .18, .12], t60, jitter)


def metal(rng, f0, t60=0.05, jitter=0.03):
    return _modes(rng, f0, [1, 1.53, 2.31, 2.87, 3.62, 4.75],
                  [1, .8, .7, .55, .45, .35], [1, .8, .6, .5, .4, .3], t60, jitter)


def board(rng, f0, t60=0.14, jitter=0.04):
    return _modes(rng, f0, [1, 2.24, 3.6, 5.1, 6.9, 8.8],
                  [1, .72, .5, .36, .25, .18], [1, .7, .5, .35, .25, .2], t60, jitter)


def creak(rng, dur, rate, res, *, jitter=0.15, grit=0.4, env=None):
    """Stick-slip friction: a jittery pulse train driving a resonator bank.

    rate: pulses/s (scalar or per-sample array). res: [(freq, Q, gain), ...].
    """
    n = secs(dur)
    rate = np.broadcast_to(np.asarray(rate, dtype=float), (n,)).copy()
    rate *= 1.0 + jitter * control(rng, n, 25, -1, 1)
    phase = np.cumsum(rate) / SR
    idx = np.flatnonzero(np.diff(np.floor(phase)) > 0)
    pulses = np.zeros(n)
    pulses[idx] = np.abs(1.0 + grit * rng.standard_normal(len(idx)))
    if env is None:
        env = hump(n, 0.6) * (1 + 0.35 * control(rng, n, 9, -1, 1))
    pulses *= env
    k = rng.standard_normal(secs(0.0012)) * decay_env(secs(0.0012), 0.0006, 0)
    exc = signal.fftconvolve(pulses, k)[:n]
    return lp(sum(g * reson(exc, f, q) for f, q, g in res), 7000)


# --- rooms -----------------------------------------------------------------

def room_ir(rng, rt60, *, dur=None, predelay=0.0, hf=0.5, lf=1.15, early=6,
            er_span=0.04, flutter=None, stereo=False):
    """Synthetic room impulse: frequency-dependent exponential noise tail,
    sparse early reflections and optional flutter echo (parallel walls)."""

    def one():
        n = secs(dur or min(rt60 * 1.25, 6.0))
        t = tvec(n)
        nz = rng.standard_normal(n)
        late = (lp(nz, 250) * np.exp(-6.91 * t / (rt60 * lf))
                + bp(nz, 250, 2500) * np.exp(-6.91 * t / rt60)
                + hp(nz, 2500) * np.exp(-6.91 * t / (rt60 * hf)))
        late *= 1.0 - np.exp(-t / 0.012)
        late /= np.sqrt(np.sum(late ** 2))
        er = np.zeros(n)
        for _ in range(early):
            i = rng.integers(secs(0.002), secs(er_span))
            er[i] += rng.uniform(0.15, 0.45) * rng.choice([-1, 1])
        if flutter:
            gap = secs(flutter)
            for k in range(1, 40):
                if k * gap >= n:
                    break
                er[k * gap] += 0.35 * 0.8 ** k * (-1) ** k
        er = lp(er, 5000)
        ir = np.concatenate([np.zeros(secs(predelay) + 1), late + er])
        return ir / np.sqrt(np.sum(ir ** 2))

    return (one(), one()) if stereo else one()


def reverb(x, ir, wet, dry=1.0):
    """Convolve x (mono or stereo) with ir (array, or (L, R) tuple for stereo)."""
    if isinstance(ir, tuple):
        if x.ndim == 1:
            x = np.vstack([x, x])
        y = np.vstack([signal.fftconvolve(x[c], ir[c]) for c in range(2)])
    elif x.ndim == 1:
        y = signal.fftconvolve(x, ir)
    else:
        y = np.vstack([signal.fftconvolve(c, ir) for c in x])
    y *= wet
    y[..., :x.shape[-1]] += dry * x
    return y


# --- loops -----------------------------------------------------------------

def loopify(x, n, fade):
    """Seamless loop of n samples: the material after n is equal-power
    crossfaded into the head, so sample n-1 flows straight into sample 0."""
    x = np.atleast_2d(x)
    assert x.shape[1] >= n + fade, "not enough material to loop"
    out = x[:, :n].copy()
    k = np.arange(fade) / fade
    fin, fout = np.sin(0.5 * np.pi * k), np.cos(0.5 * np.pi * k)
    out[:, :fade] = x[:, :fade] * fin + x[:, n:n + fade] * fout
    return out


def ice_ticks(rng, n, rate):
    """Snow/ice pellets on glass and stone: Poisson clicks, rate per sample (1/s)."""
    hits = rng.random(n) < (rate / SR)
    imp = np.zeros(n)
    imp[hits] = rng.uniform(0.2, 1.0, hits.sum()) * rng.choice([-1, 1], hits.sum())
    k = hp(rng.standard_normal(secs(0.002)) * decay_env(secs(0.002), 0.0008, 0), 3000)
    return signal.fftconvolve(imp, k)[:n]


# ---------------------------------------------------------------------------
# Ambience loops (stereo)
# ---------------------------------------------------------------------------

@sound("SFX_Blizzard_Exterior_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Exterior arrival view / entrance: full blizzard, gust-driven howl, ice pellets.")
def blizzard_exterior(rng):
    L, F, W = secs(30), secs(4), secs(1.5)
    n = L + F + W
    shared = control(rng, n, 0.35)
    swell = control(rng, n, 0.07)
    out = np.zeros((2, n))
    for ch in range(2):
        g = 0.65 * shared + 0.35 * control(rng, n, 0.5)
        if ch == 1:
            g = np.roll(g, secs(0.25))  # gusts sweep across the listener
        g = np.clip(0.55 * g + 0.45 * swell, 0, 1) ** 1.4

        def body_gain(f, t, g=g):
            gt = at(g, t)
            fc = 180 + 2200 * gt
            return (0.35 + 0.65 * gt) / np.sqrt(1 + (f / fc) ** 4) * (f > 25)

        body = stft_shape(pink(rng, n), body_gain)

        howl = np.zeros(n)
        for base, amp in ((430, 1.0), (690, 0.7), (1150, 0.4)):
            wob = control(rng, n, 0.9, -1, 1)

            def howl_gain(f, t, base=base, wob=wob, g=g):
                gt = at(g, t)
                fc = base * (1 + 0.35 * gt + 0.04 * at(wob, t))
                return gt ** 2.2 * gauss_band(f, fc, 0.035)

            howl += amp * stft_shape(white(rng, n), howl_gain, 8192)

        hiss = bp(white(rng, n), 2500, 9000) * (0.25 + 0.75 * g)
        ticks = ice_ticks(rng, n, 45 * g)
        rumble = lp(brown(rng, n), 110, 4) * (0.5 + 0.5 * g)
        out[ch] = (rmsn(body) + db(-6) * rmsn(howl) + db(-21) * rmsn(hiss)
                   + db(-22) * rmsn(ticks) + db(-6) * rmsn(rumble))
    return loopify(out[:, W:], L, F)


@sound("SFX_Wind_Interior_Gusts_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Inside near windows/entrance: muffled storm, draught whistle, window-frame rattles.")
def wind_interior(rng):
    L, F, W = secs(30), secs(4), secs(2)
    n = L + F + W
    g = control(rng, n, 0.25) ** 1.8
    out = np.zeros((2, n))
    for ch in range(2):
        gc = np.clip(g * (0.85 + 0.15 * control(rng, n, 0.6)), 0, 1)

        def body_gain(f, t, gc=gc):
            gt = at(gc, t)
            fc = 120 + 500 * gt
            return (0.3 + 0.7 * gt) / np.sqrt(1 + (f / fc) ** 6) * (f > 25)

        body = stft_shape(pink(rng, n), body_gain)

        def moan_gain(f, t, gc=gc):
            gt = at(gc, t)
            return gt ** 2 * gauss_band(f, 95 * (1 + 0.1 * gt), 0.08)

        moan = stft_shape(white(rng, n), moan_gain, 8192)
        out[ch] = rmsn(body) + db(-8) * rmsn(moan)

    # Draught whistling through a window frame (left of centre).
    def whistle_gain(f, t):
        gt = at(g, t)
        return np.clip(gt - 0.25, 0, 1) ** 2.5 * gauss_band(f, 760 * (1 + 0.12 * gt), 0.012)

    whistle = rmsn(stft_shape(white(rng, n), whistle_gain, 16384))
    place(out, db(-14) * whistle, 0.0, pan=-0.45)

    # Window-frame rattles when a gust peaks.
    above = g > 0.7
    starts = np.flatnonzero(above[1:] & ~above[:-1])
    last = -1e9
    for s in starts:
        if s - last < secs(3):
            continue
        last = s
        t0 = s / SR
        k = rng.integers(6, 14)
        rate = rng.uniform(14, 22)
        for j in range(k):
            tick = strike(burst(rng, 0.002, 0.0008, hi=9000),
                          metal(rng, rng.uniform(1100, 1300), 0.025) + wood(rng, 260, 0.04), 0.08)
            place(out, nrm(tick), t0 + j / rate + rng.uniform(0, 0.012),
                  db(-20) * np.sin(np.pi * (j + 0.5) / k), pan=-0.6)

    out = reverb(out, room_ir(rng, 0.55, hf=0.45, stereo=True), wet=0.25)
    return loopify(out[:, W:], L, F)


def _periodic_tones(T, n, partials, rng):
    """Sum of sinusoids whose frequencies are snapped to multiples of 1/T so the
    result is exactly periodic over the loop (no crossfade needed)."""
    t = tvec(n)
    y = np.zeros(n)
    for f, a in partials:
        fq = round(f * T) / T
        y += a * np.sin(2 * np.pi * fq * t + rng.uniform(0, 2 * np.pi))
    return y


def _distant_storm(rng, n, level_cut=250):
    g = control(rng, n, 0.22) ** 1.6

    def gain(f, t):
        gt = at(g, t)
        fc = 70 + level_cut * gt
        return (0.25 + 0.75 * gt) / np.sqrt(1 + (f / fc) ** 6) * (f > 20)

    return rmsn(stft_shape(pink(rng, n), gain))


@sound("SFX_RoomTone_Lobby_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Lobby/reception bed: large still room, boiler hum, storm through thick walls, building settling.")
def roomtone_lobby(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(3)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        bed = rmsn(lp(pink(rng, n), 500))
        rumble = rmsn(lp(brown(rng, n), 70, 4))
        air = rmsn(bp(white(rng, n), 3000, 8000))
        out[ch] = bed + db(-3) * rumble + db(-26) * air + db(-14) * _distant_storm(rng, n)

    # Two faint settling creaks somewhere in the big room.
    hall = room_ir(rng, 2.2, predelay=0.03, hf=0.4, stereo=True)
    for _ in range(2):
        d = rng.uniform(0.5, 0.9)
        c = creak(rng, d, glide(secs(d), [(0, 26), (1, 13)]),
                  [(210, 6, 1), (470, 8, .6), (990, 10, .3)], jitter=0.25)
        c = reverb(lp(nrm(c), 1500), hall, wet=0.9, dry=0.15)
        place(out, db(-12) * c / np.max(np.abs(c)), rng.uniform(W / SR + 2, (W + L) / SR - 5))

    out = loopify(out[:, W:], L, F)
    # Distant boiler/blower hum, exactly periodic in the loop length.
    for ch in range(2):
        hum = _periodic_tones(T, L, [(46.5, 1), (93, .5), (139.5, .3), (186, .15), (232.5, .08)], rng)
        am = 1 + 0.2 * np.sin(2 * np.pi * 3 * tvec(L) / T + ch)
        out[ch] += db(-12) * rmsn(hum) * am
    return out


@sound("SFX_RoomTone_Corridor_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Third-floor corridor bed: carpeted, close walls (flutter), wall-sconce buzz, ticking pipes.")
def roomtone_corridor(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(2)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        bed = rmsn(lp(pink(rng, n), 350))
        rumble = rmsn(lp(brown(rng, n), 60, 4))
        out[ch] = bed + db(-4) * rumble + db(-20) * _distant_storm(rng, n, 150)

    corridor = room_ir(rng, 0.9, hf=0.3, flutter=0.013, stereo=True)
    for _ in range(4):  # heating pipes ticking as they expand
        tick = strike(burst(rng, 0.004, 0.0015, hi=4000), metal(rng, rng.uniform(380, 440), 0.18), 0.6)
        tick = reverb(lp(nrm(tick), 3000), corridor, wet=0.6, dry=0.5)
        place(out, db(-16) * tick / np.max(np.abs(tick)), rng.uniform(W / SR + 1, (W + L) / SR - 2))

    out = loopify(out[:, W:], L, F)
    # Wall-sconce transformer buzz: 120 Hz with odd-ish harmonics, slightly left.
    t = tvec(L)
    buzz = np.tanh(3 * np.sin(2 * np.pi * 120 * t)) + 0.3 * np.sin(2 * np.pi * 240 * t + 0.4)
    buzz = rmsn(fft_band(buzz, lo=100)) * (1 + 0.15 * np.sin(2 * np.pi * 5 * t / T))
    out[0] += db(-22) * buzz
    out[1] += db(-27) * buzz
    return out


@sound("SFX_Dread_Bed_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Low tension drone layered under room tone when the creature is near / director raises intensity.")
def dread_bed(rng):
    """Fully periodic: every tone and modulator repeats exactly every T seconds,
    and the noise layers are built and filtered circularly in the FFT domain."""
    T = 60
    n = secs(T)
    t = tvec(n)
    out = np.zeros((2, n))
    partials = [(36.7, 1.0), (55.0, .45), (73.4, .35), (77.8, .25), (110.0, .12), (155.6, .06)]
    for ch in range(2):
        tones = np.zeros(n)
        for i, (f, a) in enumerate(partials):
            # Two slightly detuned copies -> slow beating; detune differs per channel.
            d = 0.15 + 0.1 * ch + 0.05 * i
            pair = _periodic_tones(T, n, [(f, a), (f + d, a * 0.8)], rng)
            lfo = 1 + 0.35 * np.sin(2 * np.pi * (i % 5 + 1) * t / T + rng.uniform(0, 6.28))
            tones += pair * lfo
        tones = np.tanh(1.3 * nrm(tones))  # gentle saturation, still periodic

        breath = fft_band(brown(rng, n), 40, 220)
        breath *= 0.4 + 0.6 * np.sin(np.pi * 7 * t / T) ** 2  # ~8.6 s breathing cycle

        air = fft_gauss(white(rng, n), [(1700, 1.0), (2350, .7), (3100, .4)], 0.02)
        air *= np.sin(np.pi * (2 + ch) * t / T + 0.3 * ch) ** 6  # sparse metallic swells

        out[ch] = rmsn(tones) + db(-8) * rmsn(breath) + db(-28) * rmsn(air)
    return out


# ---------------------------------------------------------------------------
# Footsteps (mono)
# ---------------------------------------------------------------------------

@sound("SFX_Footstep_Carpet_{v:02d}", variants=[1, 2, 3, 4],
       use="Player footstep on hotel carpet (lobby rugs, corridor). Randomise among 01-04.")
def footstep_carpet(rng, variant):
    buf = np.zeros(secs(0.6))
    for when, g, bright in ((0.008, 1.0, 1.0), (0.008 + rng.uniform(0.07, 0.1), 0.45, 1.4)):
        thump = nrm(lp(burst(rng, 0.08, 0.03), 350 * bright))
        m = secs(0.12)
        f = rng.uniform(65, 85)
        body = np.sin(2 * np.pi * f * tvec(m)) * decay_env(m, 0.06, 0.002)
        pad = nrm(bp(burst(rng, 0.06, 0.025), 180, 1100 * bright))
        place(buf, mix(thump, 0.6 * body, 0.4 * pad), when, g * rng.uniform(0.85, 1.1))
    m = secs(0.14)
    scuff = bp(white(rng, m), 1500, 5000) * hump(m, 1.5)
    place(buf, nrm(scuff), 0.03, 0.07 * rng.uniform(0.6, 1.3))
    if variant == 3:  # a board shifts under the carpet
        c = creak(rng, 0.18, 55, [(240, 6, 1), (610, 8, .5)], jitter=0.2)
        place(buf, nrm(lp(c, 900)), 0.04, 0.12)
    return reverb(buf, room_ir(rng, 0.5, hf=0.35), wet=0.1)


@sound("SFX_Footstep_Wood_{v:02d}", variants=[1, 2, 3, 4],
       use="Player footstep on bare floorboards / parquet edges. Randomise among 01-04.")
def footstep_wood(rng, variant):
    buf = np.zeros(secs(0.7))
    f0 = rng.uniform(150, 200)
    for when, g in ((0.006, 1.0), (0.006 + rng.uniform(0.06, 0.09), 0.5)):
        heel = nrm(strike(lp(burst(rng, 0.006, 0.0015), 3500), board(rng, f0), 0.4))
        click = nrm(hp(burst(rng, 0.004, 0.001), 2500))
        thud = nrm(lp(burst(rng, 0.03, 0.02), 200))
        place(buf, mix(heel, 0.25 * click, 0.4 * thud), when, g * rng.uniform(0.85, 1.1))
    if variant in (2, 4):
        rate = glide(secs(0.3), [(0, 70), (1, 45)])
        c = creak(rng, 0.3, rate, [(f0 * 1.6, 7, 1), (f0 * 4.1, 9, .6), (2100, 12, .3)])
        place(buf, nrm(c), 0.03, 0.25)
    return reverb(buf, room_ir(rng, 0.6, hf=0.5), wet=0.15)


# ---------------------------------------------------------------------------
# The opening: the drive up the pass, in the dark (mono, 2D under the black screen)
# ---------------------------------------------------------------------------

@sound("SFX_Car_Interior_Loop", loop=True, target_db=-10.0,
       use="Opening: inside an old car climbing the pass: engine drone, road rumble, heater fan, snow on the roof.")
def car_interior(rng):
    L, F = secs(8.0), secs(1.0)
    n = L + F
    t = np.arange(n) / SR
    rpm = 34 + 2.5 * control(rng, n, 0.4, -1, 1)          # firing rate wanders as the road climbs
    phase = 2 * np.pi * np.cumsum(rpm) / SR
    engine = np.sin(phase) + 0.55 * np.sin(2 * phase + 0.3) + 0.3 * np.sin(3 * phase + 1.1) + 0.15 * np.sin(4.5 * phase)
    engine = lp(engine * (1 + 0.25 * control(rng, n, 3, -1, 1)), 260)
    road = lp(brown(rng, n), 180) * (0.8 + 0.4 * control(rng, n, 1.2))
    fan = bp(pink(rng, n), 300, 1800) * 0.25
    roof = hp(white(rng, n), 3500) * 0.05 * control(rng, n, 2)
    out = nrm(engine) * 0.7 + nrm(road) * 0.6 + nrm(fan) * 0.35 + nrm(roof) * 0.2
    return loopify(out, L, F)


@sound("SFX_Wipers_Loop", loop=True, target_db=-14.0,
       use="Opening: windscreen wipers: rubber squeak across wet glass, a soft thunk at each end of the stroke.")
def wipers(rng):
    period = 1.25
    L, F = secs(period * 4), secs(0.3)
    buf = np.zeros(L + F)
    for k in range(5):
        t0 = k * period
        for half in (0.0, period / 2):
            sweep = bp(white(rng, secs(0.42)), 900, 4200) * hump(secs(0.42), 1.5)
            place(buf, nrm(sweep), t0 + half + 0.02, 0.22)
            thunk = strike(lp(burst(rng, 0.008, 0.003), 900), wood(rng, 70, 0.08), 0.18)
            place(buf, nrm(thunk), t0 + half + 0.47, 0.5)
    return loopify(buf, L, F)


@sound("SFX_Radio_Static", target_db=-12.0,
       use="Opening: the car radio losing the station: tuning whistle, a broadcast voice breaking up into static.")
def radio_static(rng):
    n = secs(4.5)
    t = np.arange(n) / SR
    hiss = bp(white(rng, n), 500, 5000) * (0.5 + 0.5 * control(rng, n, 6))
    # a voice-like murmur: formant-filtered buzz, chopped by the bad signal
    f0 = 120 + 25 * control(rng, n, 4, -1, 1)
    buzz = np.sign(np.sin(2 * np.pi * np.cumsum(f0) / SR)) * 0.5
    voice = sum(reson(buzz, f, 9) * g for f, g in ((700, 1.0), (1200, 0.6), (2500, 0.3)))
    syll = (control(rng, n, 7) > 0.45).astype(float)
    signal_ = np.clip(control(rng, n, 1.5, -0.3, 1.2), 0, 1) * np.clip(1.6 - t / 2.8, 0, 1)   # fades to only static
    whistle = np.sin(2 * np.pi * np.cumsum(2600 + 400 * control(rng, n, 0.8, -1, 1)) / SR) * 0.04
    out = nrm(bp(voice * syll, 300, 3200)) * 0.8 * signal_ + nrm(hiss) * (0.35 + 0.5 * (1 - signal_)) + whistle
    return out * np.clip(np.minimum(t / 0.05, (4.5 - t) / 0.6), 0, 1)


# ---------------------------------------------------------------------------
# Hallway events (Robin: "doors slam shut in the distance", "children laughing")
# ---------------------------------------------------------------------------

@sound("SFX_Door_Slam_Distant", target_db=-7.0,
       use="Hallway event: a heavy door slammed somewhere far off in the hotel; mostly the corridor's long echo.")
def door_slam_distant(rng):
    buf = np.zeros(secs(4.5))
    thud = strike(lp(burst(rng, 0.014, 0.005), 1400), wood(rng, 68, 0.5), 1.4)
    place(buf, nrm(thud), 0.05, 1.0)
    place(buf, nrm(lp(burst(rng, 0.08, 0.05), 110)), 0.05, 0.7)
    place(buf, _latch(rng, 1900), 0.07, 0.25)
    out = reverb(buf, room_ir(rng, 2.6, hf=0.3, predelay=0.03), wet=0.85, dry=0.35)
    return lp(out, 2400)   # through walls and down corridors: the top end is gone


def _giggle(rng, n_syll, f0, vowel):
    """One child's run of giggles: breathy 'ha'/'hee' syllables, pitch and loudness falling away."""
    formants = {"a": ((950, 9, 1.0), (1650, 11, .55), (3100, 14, .25)),
                "i": ((420, 8, .9), (2800, 12, .7), (3700, 14, .3))}[vowel]
    out = np.zeros(secs(0.18 * n_syll + 0.4))
    t0 = 0.0
    for k in range(n_syll):
        dur = rng.uniform(0.08, 0.13)
        n = secs(dur)
        pitch = f0 * (1.0 - 0.035 * k) * (1 + 0.05 * rng.standard_normal())
        f = pitch * (1 + 0.06 * np.sin(np.linspace(0, np.pi, n)))
        phase = np.cumsum(f) / SR
        glot = (phase % 1.0) - 0.5                        # bright pulse train
        voice = sum(reson(glot, fr, q) * g for fr, q, g in formants)
        breath = hp(white(rng, n), 1500) * 0.35
        env = hump(n, 0.7) * (0.92 ** k)
        syl = nrm(voice) * env + breath * env * 0.5
        h = secs(0.03)
        place(out, nrm(hp(white(rng, h), 1200)) * np.linspace(0, 1, h) * 0.25, t0, 1.0)  # the 'h'
        place(out, syl, t0 + 0.02, 1.0)
        t0 += dur + rng.uniform(0.03, 0.07)
    return out


@sound("SFX_Bats_Flutter", target_db=-9.0,
       use="Hallway event: a handful of bats bursting past overhead - leathery wing beats, squeaks, gone behind you.")
def bats_flutter(rng):
    buf = np.zeros(secs(2.4))
    for b in range(6):
        rate = rng.uniform(9, 14)
        t0 = rng.uniform(0.0, 0.35)
        for k in range(int(rate * 1.6)):
            t = t0 + k / rate + rng.normal(0, 0.006)
            beat = bp(white(rng, secs(0.035)), 300, 2500) * decay_env(secs(0.035), 0.018)
            place(buf, nrm(beat), t, 0.5 * (1 - 0.5 * t / 2.0))
        for _ in range(int(rng.integers(1, 4))):
            n = secs(rng.uniform(0.03, 0.06))
            f = np.linspace(rng.uniform(6000, 8000), rng.uniform(4000, 5500), n)
            squeak = np.sin(2 * np.pi * np.cumsum(f) / SR) * hump(n)
            place(buf, squeak, rng.uniform(0.1, 1.4), 0.12)
    env = np.interp(np.arange(len(buf)), [0, secs(0.3), secs(1.0), len(buf) - 1], [0.4, 1.0, 0.8, 0.0])
    return reverb(buf * env, room_ir(rng, 0.9, hf=0.5), wet=0.3)


@sound("SFX_Children_Laugh_{v:02d}", variants=[1, 2, 3], target_db=-12.0,
       use="Hallway event: children giggling in a room nearby, through a wall. There are no children in the hotel.")
def children_laugh(rng, variant):
    buf = np.zeros(secs(3.0))
    kids = 1 + variant % 3
    for c in range(kids):
        start = rng.uniform(0.05, 0.6)
        g = _giggle(rng, int(rng.integers(4, 9)), rng.uniform(340, 470), "a" if rng.random() < 0.6 else "i")
        place(buf, g, start, rng.uniform(0.6, 1.0))
    out = reverb(buf, room_ir(rng, 1.4, hf=0.35, predelay=0.012), wet=0.55)
    return lp(out, 3200)   # muffled: the next room


# ---------------------------------------------------------------------------
# Doors (mono)
# ---------------------------------------------------------------------------

def _latch(rng, f0=1850):
    return nrm(strike(burst(rng, 0.004, 0.0012, hi=9000), metal(rng, f0, 0.06), 0.25))


DOOR_DB = -17.0  # doors are background detail: quiet, never a bang (Robin, 7 Dec 2026)


def _squeak(rng, dur, lo, hi, gain_curve=None):
    """A thin, light hinge squeak: slow stick-slip glide through high, narrow resonances."""
    rate = glide(secs(dur), [(0, lo), (0.35, hi), (0.7, hi * 0.8), (1, lo * 0.9)])
    sq = creak(rng, dur, rate, [(2300, 22, 1), (3500, 26, .55), (5200, 30, .25)], jitter=0.08, grit=0.15,
               env=gain_curve)
    return nrm(hp(sq, 900))


@sound("SFX_Door_Open", target_db=DOOR_DB,
       use="Hotel room door, eased open: soft latch click, a light high hinge squeak, a breath of air. Quiet on purpose.")
def door_open(rng):
    buf = np.zeros(secs(2.2))
    tick = strike(burst(rng, 0.003, 0.001, hi=7000), metal(rng, 2500 * rng.uniform(.95, 1.05), 0.025), 0.06)
    place(buf, nrm(tick), 0.02, 0.08)
    place(buf, _latch(rng, 1900), 0.16, 0.22)
    place(buf, _squeak(rng, 0.55, 55, 130), 0.32, 0.32)
    if rng.uniform() < 0.8:  # a second, smaller chirp as the door settles
        place(buf, _squeak(rng, 0.22, 70, 110), 0.95, 0.14)
    m = secs(1.1)
    place(buf, nrm(lp(white(rng, m), 400) * hump(m)), 0.3, 0.04)
    return reverb(buf, room_ir(rng, 0.6, hf=0.4), wet=0.18)


@sound("SFX_Door_Close", target_db=DOOR_DB,
       use="Hotel room door, closed carefully: short light squeak, soft wooden touch, latch catches. Quiet on purpose.")
def door_close(rng):
    buf = np.zeros(secs(2.0))
    place(buf, _squeak(rng, 0.3, 80, 120), 0.02, 0.22)
    hit = 0.38
    thud = strike(lp(burst(rng, 0.01, 0.004), 1400), wood(rng, 82, 0.22), 0.6)
    place(buf, nrm(thud), hit, 0.35)
    place(buf, _latch(rng, 2100), hit + 0.012, 0.28)
    return reverb(buf, room_ir(rng, 0.7, hf=0.4), wet=0.2)


@sound("SFX_Door_Locked_Rattle", target_db=-12.0, use="Player tries a locked door (Room 312): handle jiggles, bolt knocks the strike plate.")
def door_locked_rattle(rng):
    buf = np.zeros(secs(2.2))
    for t0, s, k in ((0.02, 1.0, 3), (0.42, 0.85, 2), (0.70, 1.1, 4), (1.15, 0.9, 3)):
        press = creak(rng, 0.06, 450, [(2500, 12, 1), (4100, 16, .5)], jitter=0.1)
        place(buf, nrm(press), t0, 0.06 * s)
        tt = t0 + 0.03
        for _ in range(k):
            place(buf, _latch(rng, 1700 * rng.uniform(.95, 1.05)), tt, 0.7 * s * rng.uniform(.8, 1))
            body = strike(lp(burst(rng, 0.008, 0.003), 1800), wood(rng, 95, 0.18), 0.4)
            place(buf, nrm(body), tt + 0.002, 0.3 * s)
            esc = strike(burst(rng, 0.002, 0.0006, hi=10000), metal(rng, 4200, 0.015), 0.05)
            place(buf, nrm(esc), tt + rng.uniform(0.004, 0.01), 0.15 * s)
            tt += rng.uniform(0.028, 0.05)
        place(buf, _latch(rng, 2400), t0 + 0.25, 0.12 * s)  # handle springs back
    return reverb(buf, room_ir(rng, 0.7, hf=0.45), wet=0.2)


# ---------------------------------------------------------------------------
# Knocks, walls, creature (mono)
# ---------------------------------------------------------------------------

KNOCK_PATTERNS = {
    1: [(0.0, 1.0), (0.27, 0.95), (0.55, 1.0)],                 # three even raps
    2: [(0.0, 1.0), (1.05, 1.0)],                                # two slow, heavy blows
    3: [(0.0, .9), (0.3, .85), (0.62, .9), (1.45, .8), (2.7, .7)],  # slowing, as if listening
}


@sound("SFX_Knock_Distant_{v:02d}", variants=[1, 2, 3],
       use="Knocking on a door somewhere else on the floor, heard through walls (director cue).")
def knock_distant(rng, variant):
    heavy = variant == 2
    f0 = rng.uniform(95, 105) if heavy else rng.uniform(120, 140)
    pattern = KNOCK_PATTERNS[variant]
    buf = np.zeros(secs(pattern[-1][0] + 3.0))
    for when, s in pattern:
        exc = lp(burst(rng, 0.012 if heavy else 0.008, 0.003), (700 if heavy else 1200) + 800 * s)
        modes = [(f0 * r * rng.uniform(.98, 1.02), t60, a) for r, t60, a in
                 zip([1, 1.48, 2.1, 2.9, 3.6, 4.8, 6.2], [.22, .18, .13, .1, .08, .06, .05],
                     [1, .7, .6, .45, .35, .25, .2])]
        k = mix(nrm(strike(exc, modes, 0.5)), 0.15 * nrm(hp(burst(rng, 0.002, 0.0007), 1500)))
        if heavy:
            k = mix(k, 0.5 * nrm(lp(burst(rng, 0.05, 0.03), 140)))
        place(buf, k, 0.01 + when, s * rng.uniform(0.9, 1.05))
    buf = hp(lp(buf, 1100, 4), 70)  # through walls
    return reverb(buf, room_ir(rng, 1.9, predelay=0.025, hf=0.4), wet=0.7, dry=0.3)


@sound("SFX_Wall_Scratch_Loop", loop=True,
       use="Room 312 'sounds in walls': something scratching inside the wall cavity. Point source on the wall.")
def wall_scratch(rng):
    L, F, W = secs(12), secs(1), secs(1)
    n = L + F + W
    buf = np.zeros(n)

    def stroke(dur, grain_rate, bright):
        m = secs(dur)
        env = hump(m, 0.6) * (1 + 0.3 * control(rng, m, 12, -1, 1))
        fr = bp(white(rng, m), 600 + 600 * bright, 3000 + 3000 * bright)
        hits = rng.random(m) < grain_rate / SR
        imp = np.zeros(m)
        imp[hits] = rng.uniform(0.3, 1.0, hits.sum())
        k = rng.standard_normal(secs(0.002)) * decay_env(secs(0.002), 0.0012, 0)
        grain = signal.fftconvolve(imp, k)[:m]
        grain = sum(reson(grain, f, 5) for f in rng.uniform(1200, 3200, 2))
        return env * (0.6 * rmsn(fr) + 0.9 * rmsn(grain))

    t = 0.0
    while t < n / SR:
        kind = rng.choice(["drag", "scritch", "cluster"], p=[.4, .35, .25])
        if kind == "drag":
            d = rng.uniform(0.5, 1.2)
            place(buf, stroke(d, rng.uniform(60, 140), rng.uniform(.3, .6)), t, rng.uniform(.5, .8))
            t += d + rng.uniform(0.2, 1.2)
        elif kind == "scritch":
            d = rng.uniform(0.12, 0.3)
            place(buf, stroke(d, rng.uniform(200, 350), rng.uniform(.6, .9)), t, rng.uniform(.6, 1.0))
            t += d + rng.uniform(0.15, 0.9)
        else:
            for _ in range(3):
                d = rng.uniform(0.1, 0.18)
                place(buf, stroke(d, rng.uniform(220, 380), rng.uniform(.6, .9)), t, rng.uniform(.7, 1.0))
                t += d + rng.uniform(0.08, 0.14)
            t += rng.uniform(0.4, 1.4)

    wall = lp(buf, 1800, 3) + 0.5 * reson(buf, 210, 4) + 0.3 * reson(buf, 470, 6)
    wall = hp(wall, 80)
    wall = reverb(wall, room_ir(rng, 0.18, hf=0.5), wet=0.4)
    return loopify(wall[W:], L, F)[0]


@sound("SFX_Creature_Step_{v:02d}", variants=[1, 2, 3],
       use="Stiltwalker footfall: pointed limb tip strikes, heavy weight transfer, floor groans, joint click.")
def creature_step(rng, variant):
    buf = np.zeros(secs(1.6))
    tip = strike(hp(burst(rng, 0.0015, 0.0005), 1500), metal(rng, rng.uniform(1800, 2100), 0.025, 0.08), 0.15)
    place(buf, nrm(tip), 0.01, 0.8)
    delay = rng.uniform(0.015, 0.04)
    weight = strike(lp(burst(rng, 0.03, 0.012), 400),
                    [(45, .3, 1), (68, .25, .7), (110, .18, .5)], 0.8)
    place(buf, nrm(weight), 0.01 + delay, 1.0)
    place(buf, nrm(lp(burst(rng, 0.08, 0.05), 180)), 0.01 + delay, 0.5)
    groan_len = rng.uniform(0.45, 0.7)
    groan = creak(rng, groan_len, glide(secs(groan_len), [(0, 18), (1, 9)]),
                  [(160, 5, 1), (340, 6, .7), (720, 8, .4)], jitter=0.3, grit=0.6)
    place(buf, nrm(groan), 0.08, 0.35)
    if variant != 2:  # a joint clicks / creaks as the limb lifts
        j = creak(rng, 0.1, 300 * rng.uniform(.8, 1.2), [(2300, 10, 1), (3600, 14, .5)], jitter=0.1)
        place(buf, nrm(j), 0.25 + rng.uniform(0, 0.15), 0.25)
    return reverb(buf, room_ir(rng, 0.9, hf=0.35, flutter=0.013), wet=0.25)


@sound("SFX_Creature_Clicks", use="Stiltwalker vocalisation: irregular accelerating bone/throat clicks over a breathy hiss.")
def creature_clicks(rng):
    n = secs(4.2)
    buf = np.zeros(n)
    kernel_len = secs(0.04)
    for start, count in ((0.1, 9), (1.3, 14), (2.5, 6)):
        t = start
        gap = rng.uniform(0.07, 0.09)
        for i in range(count):
            exc = np.zeros(kernel_len)
            exc[:secs(0.0015)] = burst(rng, 0.0015, 0.0005)
            click = sum(g * reson(exc, f * rng.uniform(.92, 1.08), q)
                        for f, q, g in ((950, 6, 1), (2300, 9, .7), (3700, 12, .4)))
            click += 0.3 * reson(exc, 280, 3)
            amp = rng.uniform(0.5, 1.0) * (0.6 + 0.4 * i / count)
            place(buf, nrm(click), t, amp)
            if rng.random() < 0.25:  # rattled double click
                place(buf, nrm(click), t + 0.004, amp * 0.5)
            t += gap * rng.uniform(0.85, 1.15)
            gap = max(0.022, gap * 0.9)
    breath_env = glide(n, [(0, 0), (0.05, 1), (0.3, .4), (0.35, 1), (0.6, .5), (0.62, .8), (0.9, .3), (1, 0)])
    breath = lp(bp(white(rng, n), 400, 2200), 2500, 4) * (1 + 0.4 * control(rng, n, 6, -1, 1))
    buf += 0.012 * rmsn(breath) * breath_env * np.max(np.abs(buf))
    return reverb(buf, room_ir(rng, 0.6, hf=0.4), wet=0.25)


# ---------------------------------------------------------------------------
# Scare sting (stereo)
# ---------------------------------------------------------------------------

@sound("SFX_Scare_Sting_01", stereo=True,
       use="Authored scare cue (non-diegetic, 2D): riser into a struck-metal hit, sub drop and a dissonant decaying cluster.")
def scare_sting(rng):
    hit = 0.7
    n = secs(7.0)
    out = np.zeros((2, n))
    t = tvec(n)

    # Riser: noise sweeping up + tones gliding into the hit.
    m = secs(hit)
    rise = (np.arange(m) / m) ** 3

    def riser_gain(f, tt):
        fc = 300 * 10 ** (np.clip(tt / hit, 0, 1))
        return gauss_band(f, fc, 0.5)

    for ch in range(2):
        r = stft_shape(white(rng, m), riser_gain, 2048) * rise
        tones = np.zeros(m)
        for f in (180, 184, 191):
            fr = glide(m, [(0, f), (1, f * 1.22)]) * (1 + 0.003 * ch)
            tones += np.sin(2 * np.pi * np.cumsum(fr) / SR)
        out[ch, :m] += 0.35 * rmsn(r) * rise + 0.25 * rmsn(tones) * rise

    # Hit: struck metal sheet with many inharmonic modes.
    freqs = np.geomspace(150, 4500, 25) * rng.uniform(0.93, 1.07, 25)
    modes = [(f, rng.uniform(0.4, 2.5), 1 / np.sqrt(i + 1)) for i, f in enumerate(freqs)]
    sheet = nrm(strike(lp(burst(rng, 0.02, 0.008), 6000), modes, 3.0))
    place(out, sheet, hit, 0.8, pan=-0.15)
    place(out, nrm(strike(lp(burst(rng, 0.02, 0.008), 6000), modes, 3.0)), hit + 0.011, 0.5, pan=0.4)

    # Sub drop + thud.
    m = secs(2.5)
    fr = 28 + 30 * np.exp(-tvec(m) / 0.35)
    sub = np.sin(2 * np.pi * np.cumsum(fr) / SR) * decay_env(m, 1.8, 0.005)
    place(out, nrm(sub), hit, 0.9)
    place(out, nrm(lp(burst(rng, 0.15, 0.08), 150)), hit, 0.6)

    # Dissonant cluster: band-limited saws, pitch sags, timbre darkens.
    voices = [(110.0, -0.7), (116.54, 0.6), (164.81, -0.3), (174.61, 0.35), (246.94, 0.0)]
    m = n - secs(hit)
    tt = tvec(m)
    env = decay_env(m, 4.5, 0.01) * (0.6 + 0.4 * np.exp(-tt / 0.3))
    for f0, pan in voices:
        f = f0 * 2 ** (-(40 / 1200) * np.minimum(tt / 4.0, 1) + 0.002 * control(rng, m, 3, -1, 1))
        phase = 2 * np.pi * np.cumsum(f) / SR
        v = np.zeros(m)
        for k in range(1, int(8000 / f0)):
            v += np.sin(k * phase) / k * np.exp(-k * 0.05 * (1 + 3 * tt))
        place(out, rmsn(v) * env, hit, 0.12, pan=pan)

    return reverb(out, room_ir(rng, 3.2, predelay=0.02, hf=0.45, stereo=True), wet=0.5)


# ---------------------------------------------------------------------------
# Interaction + UI (mono)
# ---------------------------------------------------------------------------

@sound("SFX_Pickup", use="Player picks up a collectible/evidence item: handling rustle, small object tick, light weight.")
def pickup(rng):
    n = secs(0.7)
    buf = np.zeros(n)
    m = secs(0.28)
    shape = glide(m, [(0, 0), (.1, 1), (.4, .2), (.55, .8), (1, 0)])
    rustle = bp(white(rng, m), 1200, 7000) * shape * (1 + 0.6 * control(rng, m, 80, -1, 1))
    place(buf, nrm(rustle), 0.005, 0.35)
    tick = strike(burst(rng, 0.003, 0.001), wood(rng, 1900, 0.03), 0.12)
    place(buf, nrm(tick), 0.06, 0.6)
    place(buf, nrm(lp(burst(rng, 0.03, 0.015), 250)), 0.07, 0.35)
    return reverb(buf, room_ir(rng, 0.4, hf=0.5), wet=0.1)


@sound("SFX_UI_Hover", target_db=-9.0, use="Menu item hover: tiny bakelite tick. Mastered quieter on purpose.")
def ui_hover(rng):
    buf = np.zeros(secs(0.12))
    place(buf, strike(burst(rng, 0.0015, 0.0004, hi=12000),
                      [(2850, .012, 1), (4650, .008, .6), (610, .02, .4)], 0.06), 0.002)
    return buf


@sound("SFX_UI_Confirm", target_db=-6.0, use="Menu confirm: switch clack then a muted reception desk-bell tone.")
def ui_confirm(rng):
    buf = np.zeros(secs(1.3))
    for when, g in ((0.004, 1.0), (0.045, 0.6)):  # press + release
        clack = strike(burst(rng, 0.002, 0.0006, hi=10000),
                       [(1700, .015, 1), (3400, .012, .7), (5200, .008, .4), (400, .02, .5)], 0.06)
        place(buf, nrm(clack), when, g)
    m = secs(1.2)
    tt = tvec(m)
    bell = np.zeros(m)
    for r, t60, a in ((1, .9, 1), (2.02, .5, .5), (2.76, .4, .35), (5.4, .2, .2), (8.93, .1, .1)):
        for det in (0.0, 1.5):  # paired partials beat slightly
            bell += a * np.exp(-6.91 * tt / t60) * np.sin(2 * np.pi * (740 * r + det) * tt)
    bell = lp(bell * np.minimum(1, tt / 0.002), 5000)
    place(buf, nrm(bell), 0.05, 0.55)
    return buf


# ---------------------------------------------------------------------------
# Batch 2: distraction, hiding, props, title menu, creature alarm, death
# ---------------------------------------------------------------------------

def wrap_tail(y, n):
    """Fold everything past n back onto the start (circular), for exact loops."""
    out = y[..., :n].copy()
    tail = y[..., n:]
    while tail.shape[-1]:
        k = min(n, tail.shape[-1])
        out[..., :k] += tail[..., :k]
        tail = tail[..., k:]
    return out


def _click(rng, formants, kernel_s=0.03):
    """One dry resonant click (bone/chitin)."""
    exc = np.zeros(secs(kernel_s))
    exc[:secs(0.0012)] = burst(rng, 0.0012, 0.0004)
    return nrm(sum(g * reson(exc, f * rng.uniform(.92, 1.08), q) for f, q, g in formants))


@sound("SFX_Bottle_Throw", use="Distraction tool: glass bottle leaving the hand, spinning air whoosh.")
def bottle_throw(rng):
    buf = np.zeros(secs(0.8))
    m = secs(0.08)
    place(buf, nrm(bp(white(rng, m), 1500, 6000) * hump(m)), 0.0, 0.15)  # sleeve/grip release
    m = secs(0.55)
    dur = m / SR

    def whoosh_gain(f, t):
        fc = np.interp(t / dur, [0, .45, 1], [350, 1400, 700])
        env = np.interp(t / dur, [0, .4, 1], [0, 1, 0]) ** 1.5
        return env * gauss_band(f, fc, 0.9)

    whoosh = stft_shape(white(rng, m), whoosh_gain, 1024)
    spin = bp(white(rng, m), 550, 900) * (0.5 + 0.5 * np.sin(2 * np.pi * 9 * tvec(m))) ** 2
    spin *= glide(m, [(0, 0), (.4, 1), (1, 0)]) ** 1.5
    place(buf, nrm(whoosh) + 0.3 * nrm(spin), 0.04)
    return buf


@sound("SFX_Glass_Break", use="Bottle shatters on a hard floor. Loud distraction cue the Stiltwalker investigates.")
def glass_break(rng):
    buf = np.zeros(secs(2.4))
    hit = 0.02
    freqs = np.geomspace(1100, 9000, 14) * rng.uniform(.94, 1.06, 14)
    body = [(f, rng.uniform(.04, .25), 1 / np.sqrt(i + 1)) for i, f in enumerate(freqs)]
    place(buf, nrm(strike(lp(burst(rng, 0.004, 0.0012), 12000), body, 0.4)), hit, 1.0)
    place(buf, nrm(hp(burst(rng, 0.003, 0.001), 1500)), hit, 0.6)
    place(buf, nrm(hp(burst(rng, 0.06, 0.025), 2000)), hit, 0.5)   # crunch
    place(buf, nrm(lp(burst(rng, 0.04, 0.02), 300)), hit, 0.5)     # floor thud

    def shard(lo, hi, t60_lo, t60_hi, k):
        modes = [(f, rng.uniform(t60_lo, t60_hi), rng.uniform(.4, 1)) for f in rng.uniform(lo, hi, k)]
        return nrm(strike(burst(rng, 0.0015, 0.0005), modes, 0.2))

    for _ in range(5):  # larger chunks, some bounce
        t = hit + rng.uniform(0.05, 0.35)
        g = rng.uniform(0.3, 0.6)
        s = shard(1500, 5000, .03, .12, 6)
        place(buf, s, t, g)
        if rng.random() < 0.6:
            place(buf, s, t + rng.uniform(0.06, 0.12), g * 0.5)
    for _ in range(110):  # tinkling shower thinning out
        dt = min(rng.exponential(0.18), 1.6)
        place(buf, shard(3000, 11000, .01, .05, 3), hit + 0.01 + dt,
              0.35 * np.exp(-dt / 0.4) * rng.uniform(0.3, 1))
    for _ in range(4):  # last few pieces skitter away
        place(buf, shard(3500, 9000, .01, .03, 3), hit + rng.uniform(0.9, 1.7), rng.uniform(.04, .09))
    return reverb(buf, room_ir(rng, 0.9, hf=0.7), wet=0.25)


@sound("SFX_Hide_Wardrobe", target_db=-13.0, use="Hiding: louvred wardrobe door eased open and pulled shut, wood creak, soft knock and catch.")
def hide_wardrobe(rng):
    buf = np.zeros(secs(2.6))
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), metal(rng, 2700, 0.02), 0.06)), 0.02, 0.2)
    wood_res = [(310, 6, 1), (660, 8, .7), (1350, 10, .4), (2400, 14, .2)]
    c = creak(rng, 0.7, glide(secs(0.7), [(0, 15), (.4, 40), (1, 22)]), wood_res, jitter=0.25)
    place(buf, nrm(c), 0.05, 0.5)
    t = 0.1
    for _ in range(8):  # loose louvre slats
        place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), wood(rng, 1150 * rng.uniform(.9, 1.1), 0.02), 0.06)),
              t, 0.1 * rng.uniform(.5, 1))
        t += rng.uniform(0.02, 0.05)
    c = creak(rng, 0.4, glide(secs(0.4), [(0, 30), (1, 18)]), wood_res, jitter=0.25)
    place(buf, nrm(c), 1.35, 0.35)
    place(buf, nrm(strike(lp(burst(rng, 0.008, 0.003), 900), wood(rng, 165, 0.12), 0.4)), 1.78, 0.7)
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), metal(rng, 2900, 0.02), 0.06)), 1.79, 0.25)
    return reverb(buf, room_ir(rng, 0.35, hf=0.4), wet=0.2)


@sound("SFX_Hide_UnderBed", use="Hiding: body sliding on carpet under a bed frame, fabric rustle, faint bedspring creak.")
def hide_underbed(rng):
    buf = np.zeros(secs(2.8))
    for start, dur, g in ((0.05, 1.0, 1.0), (1.25, 0.9, 0.8)):
        m = secs(dur)
        env = glide(m, [(0, 0), (.15, 1), (.7, .8), (1, 0)])
        friction = bp(pink(rng, m), 250, 2800) * env * (1 + 0.5 * control(rng, m, 15, -1, 1))
        fibres = lp(ice_ticks(rng, m, 150 * env), 6000)
        rustle = bp(white(rng, m), 2000, 7000) * env * control(rng, m, 30)
        place(buf, rmsn(friction) + 0.5 * rmsn(fibres) + 0.25 * rmsn(rustle), start, g)
        place(buf, 4 * nrm(lp(burst(rng, 0.05, 0.03), 220)), start + 0.03, 0.4 * g)  # elbow on the floor
    for t in (0.6, 1.9):
        sp = creak(rng, 0.25, 220, [(1900, 20, 1), (2750, 25, .7), (3800, 30, .4)], jitter=0.1)
        place(buf, 4 * nrm(sp), t, 0.12)
    return reverb(lp(buf, 6000), room_ir(rng, 0.4, hf=0.35), wet=0.12)


@sound("SFX_Desk_Bell", use="Reception service bell: one ding with a long natural decay (lobby desk, Attendant).")
def desk_bell(rng):
    n = secs(4.5)
    buf = np.zeros(n)
    m = secs(4.4)
    tt = tvec(m)
    f0 = 1480 * rng.uniform(.99, 1.01)
    bell = np.zeros(m)
    for r, t60, a in ((0.5, 2.0, .15), (1, 3.4, 1), (2.71, 1.6, .55), (5.06, .8, .3), (8.0, .4, .15), (11.6, .22, .08)):
        split = rng.uniform(0.6, 2.5)  # dome asymmetry splits each mode into a beating pair
        for sgn, w in ((-1, 1.0), (1, rng.uniform(.5, 1))):
            bell += a * w * np.exp(-6.91 * tt / t60) * np.sin(2 * np.pi * (f0 * r + sgn * split / 2) * tt
                                                                + rng.uniform(0, .3))
    bell *= np.minimum(1, tt / 0.001)
    place(buf, nrm(bell), 0.01, 1.0)
    place(buf, nrm(hp(burst(rng, 0.002, 0.0006), 3000)), 0.008, 0.3)     # hammer tap
    place(buf, nrm(creak(rng, 0.04, 600, [(3200, 15, 1)], jitter=0.1)), 0.012, 0.05)  # plunger spring
    return reverb(buf, room_ir(rng, 1.8, hf=0.5), wet=0.18)


@sound("SFX_Typewriter_Key", use="Title-menu selection: one 1970s typewriter key strike (key, typebar, platen, escapement).")
def typewriter_key(rng):
    buf = np.zeros(secs(0.5))
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006, hi=9000),
                          [(950, .02, 1), (1900, .015, .6), (3100, .01, .4)], 0.05)), 0.005, 0.35)
    m = secs(0.025)
    place(buf, nrm(bp(white(rng, m), 2000, 8000) * hump(m)), 0.01, 0.05)
    slug = strike(burst(rng, 0.0012, 0.0004), [(2300, .012, 1), (4100, .009, .7), (6200, .006, .5)], 0.05)
    place(buf, nrm(slug), 0.028, 1.0)
    place(buf, nrm(lp(burst(rng, 0.015, 0.006), 1800)), 0.028, 0.6)       # platen
    place(buf, nrm(strike(burst(rng, 0.003, 0.001, hi=4000), metal(rng, 520, 0.09), 0.3)), 0.028, 0.3)
    place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, 3600, 0.02), 0.08)), 0.052, 0.3)
    place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, 3700, 0.02), 0.08)), 0.061, 0.15)
    return reverb(buf, room_ir(rng, 0.4, hf=0.5), wet=0.12)


@sound("SFX_Clock_Tick_Loop", loop=True, use="Wall clock ticking at 1 Hz (tick/tock); point source, 2 s seamless loop.")
def clock_tick(rng):
    n = secs(2.0)
    buf = np.zeros(n)
    for t, f, g in ((0.25, 2800, 1.0), (1.25, 2550, 0.8)):  # escapement tick, then a slightly darker tock
        click = strike(burst(rng, 0.0012, 0.0004), metal(rng, f, 0.02), 0.1)
        case = strike(lp(burst(rng, 0.003, 0.001), 3000), wood(rng, 420, 0.08), 0.3)
        place(buf, mix(nrm(click), 0.5 * nrm(case)), t, g)
        place(buf, nrm(strike(burst(rng, 0.001, 0.0003), metal(rng, 5200, 0.01), 0.04)), t + 0.009, 0.12 * g)
    return wrap_tail(reverb(buf, room_ir(rng, 0.8, hf=0.45), wet=0.15), n)


@sound("SFX_Flashlight_Click", use="Heavy metal flashlight: chunky switch click with tube ring.")
def flashlight_click(rng):
    buf = np.zeros(secs(0.35))
    place(buf, nrm(creak(rng, 0.03, 500, [(2800, 12, 1)], jitter=0.1)), 0.0, 0.05)
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006, hi=12000), metal(rng, 2200, 0.035), 0.1)), 0.03, 1.0)
    place(buf, nrm(strike(burst(rng, 0.003, 0.001, hi=6000), [(940, .08, 1), (2480, .06, .6), (4800, .04, .4)], 0.3)),
          0.03, 0.45)
    place(buf, nrm(lp(burst(rng, 0.01, 0.005), 400)), 0.03, 0.4)
    place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, 3400, 0.02), 0.06)), 0.042, 0.35)
    return reverb(buf, room_ir(rng, 0.3, hf=0.5), wet=0.08)


@sound("SFX_Creature_Screech", use="Stiltwalker alarm on spotting the player: dry accelerating bone clicks rising into a strained, inhuman hiss.")
def creature_screech(rng):
    buf = np.zeros(secs(2.8))
    bone = ((1400, 7, 1), (3100, 10, .7), (5200, 14, .4))
    t, gap = 0.02, 0.065
    while t < 1.15:  # clicks accelerate until they smear into a rattle
        place(buf, _click(rng, bone), t, (0.4 + 0.5 * t / 1.15) * rng.uniform(.7, 1))
        t += gap * rng.uniform(0.8, 1.2)
        gap = max(0.007, gap * 0.86)
    while t < 2.3:  # rattle continues under the hiss
        place(buf, _click(rng, bone), t, 0.3 * rng.uniform(.3, 1))
        t += rng.uniform(0.02, 0.05)

    m = secs(1.9)
    dur = m / SR

    def hiss_gain(f, tt):
        k = np.clip(tt / dur, 0, 1) ** 0.7
        g = 0.15 * gauss_band(f, 2500, 1.2)
        for lo, hi, a in ((900, 2400, 1), (1800, 4200, .8), (3000, 6500, .5)):
            g = g + a * gauss_band(f, lo + (hi - lo) * k, 0.18)
        return g

    hiss = stft_shape(white(rng, m), hiss_gain, 2048)
    rate = glide(m, [(0, 40), (1, 90)]) * (1 + 0.25 * control(rng, m, 20, -1, 1))
    rasp = 0.55 + 0.45 * np.abs(np.sin(np.pi * np.cumsum(rate) / SR)) ** 3  # irregular, non-glottal flutter
    env = glide(m, [(0, 0), (.25, .5), (.8, 1), (.92, .9), (1, 0)]) ** 1.5
    place(buf, nrm(hiss * rasp * env), 0.7, 0.9)
    return reverb(buf, room_ir(rng, 0.5, hf=0.4), wet=0.15)


@sound("SFX_Death_Sting", stereo=True,
       use="Non-diegetic death cue (2D): low restrained dissonant cluster that dissolves into wind.")
def death_sting(rng):
    n = secs(4.0)
    out = np.zeros((2, n))
    place(out, nrm(lp(burst(rng, 0.25, 0.15), 90)), 0.02, 0.7)
    m = n - secs(0.02)
    tt = tvec(m)
    env = np.sin(0.5 * np.pi * np.minimum(tt / 0.25, 1)) * np.exp(-6.91 * tt / 3.0)
    for f0, pan in ((55.0, -.4), (58.27, .4), (77.78, -.2), (82.41, .25), (116.54, 0.0)):
        f = f0 * 2 ** (-(60 / 1200) * np.minimum(tt / 3.0, 1))
        phase = 2 * np.pi * np.cumsum(f) / SR
        v = sum(np.sin(k * phase) / k * np.exp(-k * 0.12 * (1 + tt)) for k in range(1, int(2000 / f0)))
        place(out, rmsn(v) * env, 0.02, 0.2, pan=pan)
    m = n - secs(1.1)
    wenv = glide(m, [(0, 0), (.45, 1), (.75, .8), (1, 0)]) ** 2
    for ch in range(2):
        g = control(rng, m, 0.8)

        def wind_gain(f, t, g=g):
            fc = 150 + 500 * at(g, t)
            return 1 / np.sqrt(1 + (f / fc) ** 6) * (f > 25)

        w = stft_shape(pink(rng, m), wind_gain) * wenv
        out[ch, secs(1.1):] += 0.08 * rmsn(w)
    out = reverb(out, room_ir(rng, 2.5, hf=0.4, stereo=True), wet=0.35)[:, :n]
    fo = secs(0.3)
    out[:, -fo:] *= np.cos(0.5 * np.pi * np.linspace(0, 1, fo))
    return out


def _wall_knock(rng, hollow):
    buf = np.zeros(secs(1.2))
    for when, s in ((0.01, 1.0), (0.21, 0.9)):
        if hollow:  # thin panel over a cavity: low, boomy, rings
            exc = lp(burst(rng, 0.008, 0.003), 1400)
            panel = strike(exc, wood(rng, 135, 0.28, 0.04), 0.8)
            cavity = reson(mix(exc, np.zeros(secs(0.6))), 230, 9)
            tok = strike(exc, [(720, .06, 1), (1050, .05, .6)], 0.2)
            k = mix(nrm(panel), 0.6 * nrm(cavity), 0.35 * nrm(tok))
        else:  # plaster on masonry: dull, short
            exc = lp(burst(rng, 0.006, 0.002), 1500)
            k = mix(nrm(strike(exc, wood(rng, 380, 0.035, 0.05), 0.15)), 0.5 * nrm(lp(burst(rng, 0.02, 0.008), 500)))
        place(buf, k, when, s * rng.uniform(0.9, 1.0))
    return reverb(buf, room_ir(rng, 0.5, hf=0.45), wet=0.12 if hollow else 0.06)


@sound("SFX_Wall_Knock_Hollow", use="Room 312 puzzle: player knocks on a wall with a hollow cavity behind it (boomy, ringing).")
def wall_knock_hollow(rng):
    return _wall_knock(rng, hollow=True)


@sound("SFX_Wall_Knock_Solid", use="Room 312 puzzle: the same knock on a solid wall (dull, short) for contrast.")
def wall_knock_solid(rng):
    return _wall_knock(rng, hollow=False)


# ---------------------------------------------------------------------------
# Batch 3: Room 312 events, creature presence/chase, player tension
# ---------------------------------------------------------------------------

def _tip(rng, f=None, g=1.0):
    """A hard pointed limb tip striking plaster/wood."""
    f = f or rng.uniform(1600, 2400)
    tip = nrm(strike(hp(burst(rng, 0.0015, 0.0005), 1500), metal(rng, f, 0.02, 0.08), 0.08))
    thud = nrm(lp(burst(rng, 0.012, 0.005), 600))
    return g * mix(tip, 0.4 * thud)


@sound("SFX_Door_Unlock", target_db=-12.0, use="Key turns in an old mortise lock (Room 312 door): pins, cam, heavy bolt retracts.")
def door_unlock(rng):
    buf = np.zeros(secs(1.6))
    m = secs(0.25)
    place(buf, nrm(bp(white(rng, m), 2000, 7000) * hump(m, 0.5)), 0.0, 0.12)  # key slides in
    for t in np.sort(rng.uniform(0.02, 0.23, 5)):  # over the pins
        place(buf, nrm(strike(burst(rng, 0.001, 0.0003), metal(rng, rng.uniform(3200, 4400), 0.02), 0.06)), t, 0.25)
    turn = creak(rng, 0.25, 300, [(3000, 14, 1), (4500, 18, .5)], jitter=0.2)
    place(buf, nrm(turn), 0.35, 0.12)
    place(buf, _latch(rng, 1500), 0.62, 1.0)                                   # bolt throws back
    place(buf, nrm(strike(lp(burst(rng, 0.008, 0.003), 1500), wood(rng, 95, 0.2), 0.4)), 0.622, 0.5)
    place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, 3900, 0.03), 0.08)), 0.66, 0.2)  # spring
    place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, 3500, 0.02), 0.06)), 0.82, 0.12)  # key settles
    return reverb(buf, room_ir(rng, 0.7, hf=0.45), wet=0.2)


@sound("SFX_Key_Pickup", use="Picking up a brass room key on a heavy fob: fob clack, ring jingle.")
def key_pickup(rng):
    buf = np.zeros(secs(0.8))
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), [(1200, .03, 1), (2100, .02, .6)], 0.08)), 0.02, 0.6)
    for _ in range(rng.integers(4, 7)):
        place(buf, nrm(strike(burst(rng, 0.001, 0.0003), metal(rng, rng.uniform(3200, 4500), rng.uniform(.05, .15)), 0.3)),
              rng.uniform(0.04, 0.35), rng.uniform(0.3, 0.8))
    m = secs(0.15)
    place(buf, nrm(bp(white(rng, m), 1500, 6000) * hump(m)), 0.0, 0.1)
    return reverb(buf, room_ir(rng, 0.4, hf=0.5), wet=0.1)


@sound("SFX_Creature_Breath_Loop", loop=True,
       use="Stiltwalker idle presence: slow, airy, narrow-throat breathing with stray clicks. Spatialised, 8 s loop.")
def creature_breath(rng):
    L, F, W = secs(8), secs(1), secs(0.5)
    n = L + F + W
    buf = np.zeros(n)
    t = 0.0
    while t < n / SR:
        for kind in ("in", "out"):
            dur = rng.uniform(0.9, 1.4) if kind == "in" else rng.uniform(1.0, 1.6)
            m = secs(dur)
            shift = rng.uniform(0.92, 1.08)

            def gain(f, tt, kind=kind, dur=dur, shift=shift):
                k = np.clip(tt / dur, 0, 1)
                rise = (1 + 0.25 * k) if kind == "in" else (1.1 - 0.15 * k)
                g = 0.5 * gauss_band(f, 450 * shift, 0.4)
                for fc, a in ((1100, 1), (2600, .7), (4200, .4)):
                    g = g + a * gauss_band(f, fc * shift * rise, 0.12)
                return g

            b = stft_shape(white(rng, m), gain, 2048)
            rate = rng.uniform(25, 45) * (1 + 0.3 * control(rng, m, 8, -1, 1))
            rasp = 0.75 + 0.25 * np.abs(np.sin(np.pi * np.cumsum(rate) / SR)) ** 3
            env = glide(m, [(0, 0), (.3, 1), (.7, .8), (1, 0)]) ** (1.5 if kind == "in" else 1.0)
            place(buf, rmsn(b) * rasp * env, t, 0.6 if kind == "in" else 1.0)
            t += dur + rng.uniform(0.1, 0.3)
        if rng.random() < 0.6:
            place(buf, 3 * _click(rng, ((1400, 7, 1), (3100, 10, .7))), t - rng.uniform(0.2, 0.5), 0.5)
        t += rng.uniform(0.3, 0.8)
    out = reverb(buf, room_ir(rng, 0.5, hf=0.4), wet=0.15)
    return loopify(out[W:], L, F)[0]


@sound("SFX_Creature_Crawl_Loop", loop=True,
       use="Stiltwalker crawling on walls/ceiling: several limb tips tapping in shifting rhythms, short scrapes. 6 s loop.")
def creature_crawl(rng):
    L, F, W = secs(6), secs(0.5), secs(0.5)
    n = L + F + W
    buf = np.zeros(n)
    for limb in range(4):
        period = rng.uniform(0.35, 0.7)
        f = rng.uniform(1600, 2400)
        t = rng.uniform(0, period)
        while t < n / SR:
            place(buf, _tip(rng, f * rng.uniform(.97, 1.03)), t, rng.uniform(0.4, 1.0))
            t += period * rng.uniform(0.7, 1.4)
    for _ in range(5):
        m = secs(rng.uniform(0.1, 0.22))
        scrape = bp(white(rng, m), 900, 3500) * hump(m, 0.7) * (1 + 0.5 * control(rng, m, 60, -1, 1))
        place(buf, 0.12 * rmsn(scrape), rng.uniform(0, n / SR - 0.3))
    out = reverb(lp(buf, 7000), room_ir(rng, 0.6, hf=0.4), wet=0.2)
    return loopify(out[W:], L, F)[0]


@sound("SFX_Creature_Charge", use="Stiltwalker bursts into speed (chase start): accelerating limb strikes, heavy weight, skid.")
def creature_charge(rng):
    buf = np.zeros(secs(2.6))
    t, gap, i = 0.02, 0.12, 0
    while t < 1.8:
        place(buf, _tip(rng), t, rng.uniform(0.5, 0.9))
        if i % 2 == 0:
            w = strike(lp(burst(rng, 0.03, 0.012), 400), [(45, .25, 1), (68, .2, .7), (110, .15, .5)], 0.5)
            place(buf, nrm(w), t + 0.015, 0.6 + 0.3 * t / 1.8)
        t += gap * rng.uniform(0.85, 1.15)
        gap = max(0.05, gap * 0.94)
        i += 1
    groan = creak(rng, 1.2, glide(secs(1.2), [(0, 10), (1, 22)]), [(160, 5, 1), (340, 6, .7), (720, 8, .4)],
                  jitter=0.3, grit=0.6)
    place(buf, nrm(groan), 0.3, 0.3)
    m = secs(0.35)
    skid = bp(white(rng, m), 600, 4000) * glide(m, [(0, 1), (1, 0)]) * (1 + 0.6 * control(rng, m, 80, -1, 1))
    place(buf, 0.5 * nrm(skid), 1.8)
    return reverb(buf, room_ir(rng, 0.9, hf=0.35, flutter=0.013), wet=0.25)


@sound("SFX_Heartbeat_Loop", loop=True, target_db=-6.0,
       use="Player tension layer (2D) during chase/hiding: low heartbeat at 120 bpm, 4 s seamless loop.")
def heartbeat(rng):
    n = secs(4.0)
    buf = np.zeros(n + secs(0.5))  # spill past the end is folded back by wrap_tail
    for b in range(8):
        for off, g, f0 in ((0.0, 1.0, 52), (0.16, 0.7, 46)):  # lub, dub
            m = secs(0.25)
            f = f0 * (1 - 0.2 * np.minimum(tvec(m) / 0.1, 1))
            beat = np.sin(2 * np.pi * np.cumsum(f) / SR) * decay_env(m, 0.12, 0.008)
            beat = mix(nrm(beat), 0.4 * nrm(lp(burst(rng, 0.05, 0.03), 120)))
            place(buf, beat, b * 0.5 + 0.05 + off + rng.uniform(-0.004, 0.004), g * rng.uniform(0.92, 1.0))
    return wrap_tail(lp(buf, 400), n)


@sound("SFX_Player_Breath_Hide_Loop", loop=True, target_db=-6.0,
       use="Player held, shaky nasal breathing while hiding (2D). 6 s loop.")
def player_breath_hide(rng):
    L, F, W = secs(6), secs(0.8), secs(0.3)
    n = L + F + W
    buf = np.zeros(n)
    t = 0.0
    while t < n / SR:
        for dur, g in ((rng.uniform(1.0, 1.2), 0.7), (rng.uniform(1.3, 1.5), 1.0)):
            m = secs(dur)
            b = fft_gauss(white(rng, m), [(600, 1), (1200, .7), (2500, .35)], 0.35)
            shake = 1 + 0.25 * np.sin(2 * np.pi * rng.uniform(6, 8) * tvec(m)) * control(rng, m, 3)
            env = glide(m, [(0, 0), (.25, 1), (.75, .7), (1, 0)])
            place(buf, rmsn(lp(b, 3500)) * shake * env, t, g)
            t += dur + rng.uniform(0.1, 0.25)
        t += rng.uniform(0.1, 0.4)
    return loopify(buf[W:], L, F)[0]


@sound("SFX_SecondExit_Appear", use="Room 312: the impossible second exit forms in the wall: pressure swell, wood groans, plaster crumble, settle.")
def second_exit_appear(rng):
    n = secs(4.0)
    buf = np.zeros(n)
    m = secs(3.0)
    swell = lp(brown(rng, m), 80, 4) * glide(m, [(0, 0), (.8, 1), (1, 0)]) ** 2
    place(buf, rmsn(swell), 0.0, 0.5)
    for t in (0.8, 2.0):
        g = creak(rng, 0.9, glide(secs(0.9), [(0, 28), (1, 45)]), [(120, 4, 1), (260, 6, .7), (540, 8, .4)],
                  jitter=0.3, grit=0.6)
        place(buf, nrm(g), t, 0.5)
    m = secs(0.8)
    crumble = lp(ice_ticks(rng, m, glide(m, [(0, 300), (1, 20)])), 3000)
    place(buf, nrm(crumble), 2.2, 0.35)
    for _ in range(6):
        place(buf, nrm(lp(burst(rng, 0.01, 0.004), 900)), 2.2 + rng.uniform(0, 0.8), rng.uniform(.1, .25))
    place(buf, nrm(strike(lp(burst(rng, 0.015, 0.006), 1200), wood(rng, 70, 0.4), 1.0)), 2.6, 0.8)
    m = secs(1.2)
    place(buf, nrm(lp(white(rng, m), 400) * glide(m, [(0, 0), (.7, 1), (1, 0)])), 1.5, 0.12)  # air drawn in
    return reverb(buf, room_ir(rng, 0.6, hf=0.4), wet=0.25)


@sound("SFX_Photo_Pickup", use="Picking up the 1974 photograph: stiff paper slide, flex crackle.")
def photo_pickup(rng):
    buf = np.zeros(secs(0.6))
    m = secs(0.18)
    slide = bp(white(rng, m), 1500, 8000) * hump(m, 0.8) * (1 + 0.5 * control(rng, m, 50, -1, 1))
    place(buf, nrm(slide), 0.01, 0.5)
    m = secs(0.15)
    crackle = hp(ice_ticks(rng, m, 400 * hump(m)), 2000)
    place(buf, nrm(crackle), 0.2, 0.6)
    m = secs(0.05)
    place(buf, nrm(bp(white(rng, m), 400, 2000) * hump(m)), 0.33, 0.3)  # air as it flexes back
    return reverb(buf, room_ir(rng, 0.4, hf=0.5), wet=0.08)


NOTE = {n: 440 * 2 ** ((i - 9) / 12) for i, n in enumerate("C C# D D# E F F# G G# A Bb B".split())}
NOTE.update({"A#": NOTE["Bb"], "Db": NOTE["C#"], "Eb": NOTE["D#"], "Gb": NOTE["F#"], "Ab": NOTE["G#"]})


def hz(name):
    return NOTE[name[:-1]] * 2 ** (int(name[-1]) - 4)


# An original melody written for KAMRA (D minor, 3/4).
MUSIC_BOX_TUNE = [("A4", 1), ("D5", 1), ("F5", 1), ("E5", 1.5), ("D5", .5), ("C#5", 1), ("D5", 2), ("F5", 1),
                  ("A5", 1), ("G5", 1), ("F5", 1.5), ("E5", .5), ("D5", 1), ("Bb4", 1), ("A4", 1), ("C#5", 1),
                  ("D5", 3)]


@sound("SFX_Nursery_MusicBox", use="Room 312 nursery: music box playing an original tune, detuned with age, winding down.")
def nursery_musicbox(rng):
    beats = sum(d for _, d in MUSIC_BOX_TUNE)
    buf = np.zeros(secs(16))
    t, beat = 0.05, 0.0
    for name, d in MUSIC_BOX_TUNE:
        slow = 1 + 1.4 * (beat / beats) ** 3  # spring running down
        notes = [name] + (["D3"] if beat % 3 == 0 else [])
        for nm in notes:
            f = hz(nm) * 2 ** (rng.uniform(-8, 8) / 1200)
            tine = strike(burst(rng, 0.0008, 0.0003), [(f, 1.6, 1), (f * 2.01, .5, .25), (f * 6.3, .12, .3)], 2.0)
            place(buf, nrm(tine), t, (0.5 if nm == "D3" else 1.0) * rng.uniform(0.8, 1.0) / slow ** 0.3)
        place(buf, nrm(strike(burst(rng, 0.001, 0.0003), metal(rng, 5200, 0.01), 0.03)), t, 0.04)  # pin pluck
        t += 0.36 * d * slow
        beat += d
    box = buf + 0.4 * reson(buf, 420, 3) + 0.25 * reson(buf, 780, 4)  # small wooden case
    return reverb(box, room_ir(rng, 0.6, hf=0.4), wet=0.2)


@sound("SFX_Light_Flicker", use="Wall sconce / ceiling light flickering: ballast buzz gating on and off with switch ticks.")
def light_flicker(rng):
    n = secs(1.8)
    t = tvec(n)
    buzz = np.tanh(3 * np.sin(2 * np.pi * 120 * t)) + 0.3 * np.sin(2 * np.pi * 240 * t)
    buzz = lp(hp(buzz, 100), 6000) + 0.08 * bp(white(rng, n), 3000, 8000)
    gate = np.zeros(n)
    pos = 0
    on = True
    edges = []
    while pos < n:
        seg = secs(rng.uniform(0.02, 0.15) if on else rng.uniform(0.03, 0.3))
        gate[pos:pos + seg] = 1.0 if on else 0.0
        edges.append(pos / SR)
        pos += seg
        on = not on
    gate = lp(gate, 200)
    out = buzz * gate
    for e in edges[1:]:
        place(out, nrm(hp(burst(rng, 0.002, 0.0006), 2500)), e, 0.4 * rng.uniform(.5, 1))
    return reverb(out * glide(n, [(0, 1), (.9, 1), (1, 0)]), room_ir(rng, 0.7, hf=0.4), wet=0.15)


# ---------------------------------------------------------------------------
# Batch 4: The Shear, Hollow Guests, The Attendant, hub
# ---------------------------------------------------------------------------

BLADE = [(1820, 30, 1.0), (3410, 35, .7), (5630, 40, .45), (7900, 45, .25)]


def _blade_ring(rng, dur=0.6, t60=0.5, scale=1.0):
    j = rng.uniform(.97, 1.03)
    return [(f * j * scale, t60 * (1 - 0.15 * i), a) for i, (f, _, a) in enumerate(BLADE)]


@sound("SFX_Shear_Blade_Scrape_Loop", loop=True,
       use="The Shear: blade limb dragged along plaster while it searches. Spatialised, 4 s loop.")
def shear_scrape(rng):
    L, F, W = secs(4), secs(0.4), secs(0.3)
    n = L + F + W
    pressure = 0.3 + 0.7 * control(rng, n, 1.5) ** 1.5
    rate = 150 + 250 * control(rng, n, 2)
    squeal = creak(rng, n / SR, rate, [(f, q, g) for f, q, g in BLADE], jitter=0.3, grit=0.6, env=pressure)
    friction = bp(white(rng, n), 1000, 6000) * pressure
    grit = hp(ice_ticks(rng, n, 120 * pressure), 1500)
    buf = rmsn(squeal) + 0.6 * rmsn(friction) + 0.4 * rmsn(grit)
    out = reverb(buf, room_ir(rng, 0.6, hf=0.45), wet=0.2)
    return loopify(out[W:], L, F)[0]


@sound("SFX_Shear_Snip_{v:02d}", variants=[1, 2, 3],
       use="The Shear: blade limbs closing like shears (searching / threat). Randomise among 01-03.")
def shear_snip(rng, variant):
    buf = np.zeros(secs(1.2))
    slide = secs(rng.uniform(0.06, 0.12))
    s = creak(rng, slide / SR, glide(slide, [(0, 300), (1, 900)]), BLADE, jitter=0.2, env=np.linspace(0.3, 1, slide))
    place(buf, nrm(s), 0.01, 0.5)
    hit = 0.01 + slide / SR
    place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, rng.uniform(2500, 3800), 0.06), 0.2)), hit, 1.0)
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), _blade_ring(rng, t60=0.7), 1.0)), hit, 0.5)
    if variant == 3:  # double snip
        place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, 3100, 0.05), 0.2)), hit + 0.11, 0.6)
    return reverb(buf, room_ir(rng, 0.7, hf=0.45), wet=0.2)


@sound("SFX_Shear_Lunge", use="The Shear attacks: fast blade whoosh, clash and ring, heavy landing, skid.")
def shear_lunge(rng):
    buf = np.zeros(secs(2.0))
    m = secs(0.35)
    dur = m / SR

    def gain(f, t):
        k = np.clip(t / dur, 0, 1)
        return np.interp(k, [0, .7, 1], [0, 1, 0]) ** 1.5 * gauss_band(f, 600 * 4 ** k, 0.7)

    place(buf, nrm(stft_shape(white(rng, m), gain, 1024)), 0.0, 0.7)
    hit = 0.33
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), _blade_ring(rng, t60=0.9), 1.2)), hit, 0.9)
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), _blade_ring(rng, t60=0.8, scale=1.13), 1.2)), hit + 0.012, 0.7)
    place(buf, nrm(strike(lp(burst(rng, 0.03, 0.012), 400), [(50, .25, 1), (80, .2, .7), (130, .15, .4)], 0.5)),
          hit + 0.02, 0.8)
    m = secs(0.3)
    skid = bp(white(rng, m), 800, 5000) * glide(m, [(0, 1), (1, 0)]) * (1 + 0.6 * control(rng, m, 70, -1, 1))
    place(buf, nrm(skid), hit + 0.05, 0.4)
    return reverb(buf, room_ir(rng, 0.8, hf=0.4), wet=0.22)


@sound("SFX_Shear_Step_{v:02d}", variants=[1, 2, 3],
       use="The Shear moving: a light ripple of many pointed legs. Randomise among 01-03.")
def shear_step(rng, variant):
    buf = np.zeros(secs(0.6))
    t = 0.005
    for _ in range(rng.integers(6, 9)):
        tick = strike(hp(burst(rng, 0.001, 0.0003), 2000), metal(rng, rng.uniform(2600, 3600), 0.015, 0.1), 0.05)
        place(buf, nrm(tick), t, rng.uniform(0.4, 1.0))
        place(buf, nrm(lp(burst(rng, 0.006, 0.003), 700)), t, 0.2)
        t += rng.uniform(0.01, 0.025)
    return reverb(buf, room_ir(rng, 0.6, hf=0.4), wet=0.15)


@sound("SFX_Hollow_Move_{v:02d}", variants=[1, 2, 3],
       use="Hollow Guest has moved while unseen: porcelain grinding on porcelain, settling clink. Randomise 01-03.")
def hollow_move(rng, variant):
    dur = rng.uniform(0.6, 1.2)
    buf = np.zeros(secs(dur + 1.0))
    porcelain = [(2200 * rng.uniform(.95, 1.05), 25, 1), (3900 * rng.uniform(.95, 1.05), 28, .7), (6100, 30, .4),
                 (900, 8, .4)]
    m = secs(dur)
    g = creak(rng, dur, 80 + 120 * control(rng, m, 4), porcelain, jitter=0.4, grit=0.7)
    place(buf, nrm(g), 0.01, 0.8)
    place(buf, nrm(hp(ice_ticks(rng, m, 200 * hump(m)), 2000)), 0.01, 0.35)
    place(buf, nrm(strike(burst(rng, 0.001, 0.0003), [(f, .15, a) for f, _, a in porcelain[:3]], 0.5)),
          0.01 + dur, 0.5)
    return reverb(buf, room_ir(rng, 0.9, hf=0.5), wet=0.25)


@sound("SFX_Hollow_Near_Loop", loop=True, target_db=AMBIENCE_DB,
       use="Hollow Guest proximity cue: faint high beating ring (2D or wide radius). 6 s exactly periodic loop.")
def hollow_near(rng):
    T = 6
    n = secs(T)
    t = tvec(n)
    ring = _periodic_tones(T, n, [(7200, 1), (7250, .8), (9600, .3)], rng)
    ring *= 0.7 + 0.3 * np.sin(2 * np.pi * t / T) ** 2
    air = fft_band(white(rng, n), 5000, 11000) * (0.6 + 0.4 * np.sin(2 * np.pi * 2 * t / T + 1) ** 2)
    return rmsn(ring) + db(-18) * rmsn(air)


@sound("SFX_Attendant_Hum_Loop", loop=True,
       use="The Attendant: wordless closed-mouth hum of an original, never-resolving tune. Spatialised, 16 s loop.")
def attendant_hum(rng):
    L, F = secs(16), secs(0.5)
    n = L + F + secs(0.5)
    phrases = [[("G3", .9), ("A#3", .6), ("A3", 1.2), ("F3", 1.4)],
               [("D3", .8), ("F3", .6), ("G#3", 1.0), ("G3", 1.6)],
               [("A3", .7), ("G3", .7), ("F3", .6), ("E3", .6), ("F3", 1.8)]]
    f = np.full(n, hz("F3"))
    amp = np.zeros(n)
    t = 0.7
    for ph in phrases:
        start = t
        for name, d in ph:
            f[secs(t):] = hz(name)
            t += d
        i0, i1 = secs(start), secs(t)
        amp[i0:i1] = glide(i1 - i0, [(0, 0), (.04, 1), (.6, 1.1), (.93, .9), (1, 0)])
        f[i0:i1] *= 2 ** (glide(i1 - i0, [(0, 0), (1, -18)]) / 1200)  # sags flat over each phrase
        t += rng.uniform(0.6, 0.9)
    assert t < L / SR, "hum must finish before the loop seam"
    f = lp(f, 15)  # portamento
    f *= 1 + 0.004 * np.sin(2 * np.pi * 5.2 * tvec(n)) + 0.002 * control(rng, n, 6, -1, 1)
    phase = 2 * np.pi * np.cumsum(f) / SR
    src = sum(np.sin(k * phase) / k ** 1.3 for k in range(1, 22))
    b, a = signal.iirnotch(900, 2, fs=SR)
    voice = signal.lfilter(b, a, reson(src, 270, 3) + 0.08 * reson(src, 2300, 8) + 0.5 * lp(src, 400))
    voice = lp(voice, 1200) * amp
    out = reverb(voice, room_ir(rng, 0.9, hf=0.45), wet=0.2)
    return loopify(out, L, F)[0]


@sound("SFX_Attendant_Appear", use="The Attendant appears: soft displacement of air, faint pressure bump.")
def attendant_appear(rng):
    n = secs(2.0)
    buf = np.zeros(n)
    m = secs(1.4)
    air = lp(pink(rng, m), 700) * glide(m, [(0, 0), (.55, 1), (.62, .3), (1, 0)]) ** 2
    place(buf, rmsn(air), 0.05, 1.0)
    m = secs(0.8)
    bump = np.sin(2 * np.pi * 32 * tvec(m)) * hump(m, 2)
    place(buf, nrm(bump), 0.6, 1.5)
    m = secs(0.9)
    place(buf, rmsn(fft_band(white(rng, m), 6000, 10000)) * hump(m, 3), 0.55, 0.08)
    return reverb(buf, room_ir(rng, 1.2, hf=0.4), wet=0.25)


@sound("SFX_Elevator_Ding", use="Hub elevator arrival chime: striker clunk and a single struck bar tone.")
def elevator_ding(rng):
    buf = np.zeros(secs(3.0))
    place(buf, nrm(strike(lp(burst(rng, 0.004, 0.0015), 3000), metal(rng, 700, 0.05), 0.2)), 0.005, 0.25)
    m = secs(2.8)
    tt = tvec(m)
    f0 = 1046.5
    bar = sum(a * np.exp(-6.91 * tt / t60) * np.sin(2 * np.pi * f0 * r * tt)
              for r, t60, a in ((1, 2.4, 1), (2.76, 1.0, .4), (5.40, .4, .15), (8.93, .2, .06)))
    place(buf, nrm(bar * np.minimum(1, tt / 0.001)), 0.01, 0.9)
    return reverb(buf, room_ir(rng, 1.6, hf=0.5), wet=0.2)


@sound("SFX_Elevator_Doors", use="Hub elevator doors: motor whine, rollers rumbling along the track, end-stop thump.")
def elevator_doors(rng):
    n = secs(3.2)
    buf = np.zeros(n)
    m = secs(2.4)
    env = glide(m, [(0, 0), (.1, 1), (.85, 1), (1, 0)])
    t = tvec(m)
    whine = (np.sin(2 * np.pi * 95 * t) + 0.5 * np.sin(2 * np.pi * 190 * t) + 0.2 * np.sin(2 * np.pi * 380 * t))
    whine *= glide(m, [(0, .6), (.2, 1), (.85, 1), (1, .5)])
    roll = lp(brown(rng, m), 300) + 0.3 * bp(white(rng, m), 800, 3000) * control(rng, m, 12)
    place(buf, (0.3 * rmsn(whine) + rmsn(roll)) * env, 0.15)
    for tt in np.sort(rng.uniform(0.3, 2.4, 9)):
        place(buf, nrm(strike(burst(rng, 0.0015, 0.0005), metal(rng, rng.uniform(1500, 2500), 0.02), 0.06)), tt, 0.2)
    place(buf, nrm(strike(lp(burst(rng, 0.01, 0.004), 1200), metal(rng, 300, 0.15) + wood(rng, 110, 0.2), 0.6)),
          2.55, 1.0)
    place(buf, nrm(strike(lp(burst(rng, 0.004, 0.0015), 2500), metal(rng, 420, 0.25), 0.8)), 0.02, 0.4)  # start clunk
    return reverb(buf, room_ir(rng, 0.9, hf=0.45), wet=0.2)


@sound("SFX_Elevator_Travel_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Inside the moving elevator car (2D): motor drone, cable and rail rumble, rail-joint clicks. 10 s loop.")
def elevator_travel(rng):
    T = 10
    L, F, W = secs(T), secs(1.5), secs(0.5)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        out[ch] = rmsn(lp(brown(rng, n), 180)) + db(-10) * rmsn(bp(white(rng, n), 300, 2500)) * (
            0.7 + 0.3 * control(rng, n, 1.5))
    out = loopify(out[:, W:], L, F)
    t = tvec(L)
    for ch in range(2):
        motor = _periodic_tones(T, L, [(98, 1), (196, .5), (294, .25), (588, .1)], rng)
        out[ch] += db(-8) * rmsn(motor) * (1 + 0.1 * np.sin(2 * np.pi * 2 * t / T + ch))
    clicks = np.zeros((2, L + secs(1)))
    for k in range(4):  # rail joints, evenly spaced so the loop stays steady
        c = strike(lp(burst(rng, 0.004, 0.0015), 2000), metal(rng, 520, 0.12) + wood(rng, 140, 0.1), 0.5)
        place(clicks, nrm(c), k * T / 4 + 0.7, db(-6), pan=rng.uniform(-.3, .3))
    out += wrap_tail(reverb(clicks, room_ir(rng, 0.4, hf=0.4, stereo=True), wet=0.3), L) * np.max(np.abs(out))
    return out


@sound("SFX_EvidenceBoard_Pin", use="Pinning evidence to the cork board: paper rustle, pin pushed into cork, head tick.")
def evidence_pin(rng):
    buf = np.zeros(secs(0.7))
    m = secs(0.2)
    place(buf, nrm(bp(white(rng, m), 1500, 7000) * hump(m) * (1 + 0.5 * control(rng, m, 60, -1, 1))), 0.0, 0.35)
    m = secs(0.06)
    push = lp(white(rng, m), 1500) * glide(m, [(0, 0), (.6, 1), (1, 0)])
    place(buf, nrm(push), 0.2, 0.4)
    place(buf, nrm(strike(lp(burst(rng, 0.006, 0.002), 1200), [(300, .05, 1), (620, .03, .5)], 0.2)), 0.25, 0.8)
    place(buf, nrm(strike(burst(rng, 0.0008, 0.0003), metal(rng, 4500, 0.015), 0.05)), 0.252, 0.3)
    return reverb(buf, room_ir(rng, 0.5, hf=0.5), wet=0.1)


@sound("SFX_Register_Sign", use="Signing the guest register at the desk: pen-down taps and scribbled strokes on paper.")
def register_sign(rng):
    buf = np.zeros(secs(2.2))
    t = 0.05
    for _ in range(rng.integers(7, 11)):
        d = rng.uniform(0.06, 0.22)
        m = secs(d)
        stroke = bp(white(rng, m), 2000, 8000) * hump(m, 0.5) * (1 + 0.5 * np.sin(2 * np.pi * rng.uniform(8, 18) * tvec(m)))
        place(buf, nrm(strike(lp(burst(rng, 0.002, 0.0008), 3000), wood(rng, 300, 0.04), 0.06)), t, 0.25)
        place(buf, nrm(stroke + 0.3 * reson(stroke, 350, 3)), t, rng.uniform(0.5, 0.9))
        t += d + rng.uniform(0.02, 0.12)
        if t > 1.9:
            break
    place(buf, nrm(strike(lp(burst(rng, 0.002, 0.0008), 3000), wood(rng, 300, 0.05), 0.08)), t + 0.05, 0.5)  # final dot
    return reverb(buf, room_ir(rng, 1.2, hf=0.45), wet=0.12)


@sound("SFX_Key_Handover", use="The Attendant slides a room key across the desk: wood slide, fob tap, key jingle.")
def key_handover(rng):
    buf = np.zeros(secs(1.2))
    m = secs(0.4)
    slide = bp(white(rng, m), 400, 3000) * glide(m, [(0, 0), (.2, 1), (.8, .7), (1, 0)])
    place(buf, nrm(slide + 0.5 * reson(slide, 240, 4)), 0.02, 0.5)
    place(buf, nrm(strike(burst(rng, 0.002, 0.0006), [(1200, .03, 1), (2100, .02, .6)], 0.08)), 0.43, 0.6)
    for _ in range(rng.integers(3, 6)):
        place(buf, nrm(strike(burst(rng, 0.001, 0.0003), metal(rng, rng.uniform(3200, 4500), rng.uniform(.05, .15)), 0.3)),
              0.43 + rng.uniform(0.0, 0.2), rng.uniform(0.25, 0.6))
    return reverb(buf, room_ir(rng, 1.2, hf=0.45), wet=0.15)


# ---------------------------------------------------------------------------
# Batch 4: expedition ambiences (stereo, 30 s)
# ---------------------------------------------------------------------------

def _events_loop(L, tail, place_fn):
    """Build a circular event layer: place_fn fills a (2, L + tail) buffer,
    the spill past L is folded onto the start."""
    buf = np.zeros((2, L + tail))
    place_fn(buf)
    return wrap_tail(buf, L)


def _bass_pluck(rng, f, dur):
    m = secs(dur)
    t = tvec(m)
    return (np.sin(2 * np.pi * f * t) + 0.4 * np.sin(4 * np.pi * f * t)) * decay_env(m, dur * 0.8, 0.005)


def _chord_stab(rng, freqs, dur):
    m = secs(dur)
    t = tvec(m)
    v = sum(sum(np.sin(2 * np.pi * f * k * t * (1 + rng.uniform(-.002, .002))) / k for k in range(1, 6)) for f in freqs)
    return lp(v, 1200) * glide(m, [(0, 0), (.08, 1), (.6, .6), (1, 0)])


@sound("SFX_Amb_Ballroom_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Ballroom expedition: vast empty hall, settling creaks, a faint band playing a waltz somewhere behind the walls.")
def amb_ballroom(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(3)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        out[ch] = rmsn(lp(pink(rng, n), 300)) + db(-4) * rmsn(lp(brown(rng, n), 60, 4)) + db(-18) * _distant_storm(rng, n)
    out = loopify(out[:, W:], L, F)

    hall = room_ir(rng, 3.2, predelay=0.04, hf=0.35, stereo=True)

    def band(buf):
        beat = 60 / 84
        chords = [("D2", ["D3", "F3", "A3"]), ("Bb1", ["D3", "F3", "Bb3"]), ("G1", ["D3", "G3", "Bb3"]),
                  ("A1", ["C#3", "E3", "A3"])]
        bar, t = 0, 3.0
        while t < T - 4:
            root, notes = chords[bar % 4]
            place(buf, nrm(_bass_pluck(rng, hz(root), beat * 0.9)), t, 1.0, pan=-0.1)
            for b in (1, 2):
                place(buf, nrm(_chord_stab(rng, [hz(x) for x in notes], beat * 0.7)), t + b * beat, 0.5, pan=0.15)
            t += 3 * beat
            bar += 1
        env = glide(buf.shape[1], [(0, 0), (.1, 0), (.25, 1), (.5, .35), (.7, 1), (.86, 0), (1, 0)])
        buf *= env
        buf[:] = lp(buf, 450, 4)  # through several walls

    music = _events_loop(L, secs(4), band)
    music = reverb(music, hall, wet=0.8, dry=0.25)
    music = wrap_tail(music, L)

    def creaks(buf):
        for _ in range(3):
            d = rng.uniform(0.5, 0.9)
            c = creak(rng, d, glide(secs(d), [(0, 24), (1, 12)]), [(190, 6, 1), (430, 8, .6), (900, 10, .3)], jitter=0.25)
            place(buf, lp(nrm(c), 1500), rng.uniform(1, T - 1), pan=rng.uniform(-.7, .7))

    cr = wrap_tail(reverb(_events_loop(L, secs(1), creaks), hall, wet=0.9, dry=0.15), L)
    level = np.max(np.abs(out))
    return out + db(-10) * level * nrm(music) + db(-14) * level * nrm(cr)


@sound("SFX_Amb_Boiler_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Boiler-room expedition: burner roar, pump hum, ticking pipes, steam hisses, distant metal clanks.")
def amb_boiler(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(2)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        roar = bp(pink(rng, n), 60, 500) * (0.8 + 0.2 * control(rng, n, 3))
        out[ch] = rmsn(roar) + db(-2) * rmsn(lp(brown(rng, n), 120, 4))
    out = loopify(out[:, W:], L, F)
    t = tvec(L)
    for ch in range(2):
        pump = _periodic_tones(T, L, [(58.5, 1), (117, .6), (175.5, .3), (234, .15)], rng)
        out[ch] += db(-6) * rmsn(pump) * (1 + 0.15 * np.sin(2 * np.pi * 6 * t / T))
    concrete = room_ir(rng, 1.6, hf=0.5, stereo=True)

    def events(buf):
        for _ in range(8):  # pipe ticks
            c = strike(burst(rng, 0.003, 0.001, hi=5000), metal(rng, rng.uniform(350, 650), 0.2), 0.6)
            place(buf, nrm(c), rng.uniform(0, T), rng.uniform(.2, .5), pan=rng.uniform(-.8, .8))
        for _ in range(3):  # steam
            m = secs(rng.uniform(0.6, 1.4))
            place(buf, rmsn(bp(white(rng, m), 2500, 9000)) * hump(m, 0.5) * 0.25, rng.uniform(0, T),
                  pan=rng.uniform(-.8, .8))
        for _ in range(2):  # far clanks
            c = strike(lp(burst(rng, 0.006, 0.002), 2000), metal(rng, rng.uniform(180, 260), 0.6), 1.5)
            place(buf, lp(nrm(c), 1500), rng.uniform(0, T), 0.6, pan=rng.uniform(-.8, .8))

    ev = wrap_tail(reverb(_events_loop(L, secs(2), events), concrete, wet=0.6), L)
    return out + db(-8) * np.max(np.abs(out)) * nrm(ev)


def _drip(rng):
    m = secs(0.08)
    t = tvec(m)
    f0 = rng.uniform(700, 1400)
    f = f0 * (1 + 0.9 * np.minimum(t / 0.03, 1))  # bubble resonance rises as it shrinks
    d = np.sin(2 * np.pi * np.cumsum(f) / SR) * decay_env(m, 0.03, 0.0005)
    return mix(nrm(d), 0.3 * nrm(hp(burst(rng, 0.002, 0.0006), 3000)))


@sound("SFX_Amb_Bathrooms_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Communal bathrooms expedition: tiled reverb, several drips, water moving in pipes, occasional pipe knock.")
def amb_bathrooms(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(2)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        flow = bp(pink(rng, n), 300, 2000) * (0.4 + 0.6 * control(rng, n, 0.3) ** 2)
        out[ch] = rmsn(lp(pink(rng, n), 400)) + db(-8) * rmsn(flow)
    out = loopify(out[:, W:], L, F)
    tiles = room_ir(rng, 1.4, hf=0.85, stereo=True)

    def events(buf):
        for src in range(3):  # each drip source keeps its own pace and position
            pan = rng.uniform(-.8, .8)
            period = rng.uniform(1.1, 3.2)
            t = rng.uniform(0, period)
            while t < T:
                place(buf, _drip(rng), t, rng.uniform(.5, 1.0), pan=pan)
                t += period * rng.uniform(0.9, 1.1)
        for _ in range(2):  # water hammer
            c = strike(lp(burst(rng, 0.01, 0.004), 1200), metal(rng, rng.uniform(200, 300), 0.3), 1.0)
            place(buf, nrm(c), rng.uniform(0, T), 0.5, pan=rng.uniform(-.6, .6))

    ev = wrap_tail(reverb(_events_loop(L, secs(1), events), tiles, wet=0.5), L)
    return out + db(-4) * np.max(np.abs(out)) * nrm(ev)


@sound("SFX_Amb_Linen_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Linen-room expedition: close, dead, fabric-damped air, muffled storm, the odd soft shift of cloth.")
def amb_linen(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(2)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        out[ch] = rmsn(lp(pink(rng, n), 200)) + db(-6) * rmsn(lp(brown(rng, n), 70, 4)) + db(-16) * _distant_storm(rng, n, 120)
    out = loopify(out[:, W:], L, F)
    cloth = room_ir(rng, 0.25, hf=0.2, stereo=True)

    def events(buf):
        for _ in range(4):
            m = secs(rng.uniform(0.3, 0.8))
            r = lp(bp(white(rng, m), 500, 4000), 2000) * hump(m) * (1 + 0.6 * control(rng, m, 25, -1, 1))
            place(buf, nrm(r), rng.uniform(0, T), rng.uniform(.3, .6), pan=rng.uniform(-.7, .7))

    ev = wrap_tail(reverb(_events_loop(L, secs(1), events), cloth, wet=0.3), L)
    return out + db(-12) * np.max(np.abs(out)) * nrm(ev)


def _periodic_fm(T, n, f0, depth, k, rng):
    """Sinusoid whose pitch wobbles by `depth` k times per loop; still exactly periodic."""
    fq = round(f0 * T) / T
    t = tvec(n)
    phase = 2 * np.pi * fq * t - fq * depth * T / k * np.cos(2 * np.pi * k * t / T)
    return np.sin(phase + rng.uniform(0, 2 * np.pi))


@sound("SFX_Amb_Nightmare_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Nightmare expeditions: wrongness bed, a slow detuned drone that bends against itself, distant metal groans.")
def amb_nightmare(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(3)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        out[ch] = rmsn(fft_band(pink(rng, n), 40, 600)) * (0.6 + 0.4 * control(rng, n, 0.2))
    big = room_ir(rng, 4.0, predelay=0.05, hf=0.3, stereo=True)
    for _ in range(3):
        d = rng.uniform(1.5, 2.5)
        g = creak(rng, d, glide(secs(d), [(0, 6), (1, 14)]), [(95, 6, 1), (210, 8, .6), (460, 10, .3)], jitter=0.4)
        g = reverb(lp(nrm(g), 1200), big, wet=0.9, dry=0.1)
        place(out, g / np.max(np.abs(g)) * 0.5, rng.uniform(3, T))
    out = loopify(out[:, W:], L, F)
    t = tvec(L)
    for ch in range(2):
        drone = np.zeros(L)
        for f, a, depth, k in ((41.2, 1, .006, 1), (43.6, .8, .008, 2), (61.7, .5, .01, 3), (87.3, .3, .012, 5),
                               (123.5, .2, .015, 4)):
            drone += a * _periodic_fm(T, L, f * (1 + 0.003 * ch), depth, k, rng)
        drone *= 0.7 + 0.3 * np.sin(2 * np.pi * 2 * t / T + ch) ** 2
        out[ch] = rmsn(out[ch]) * db(-6) + rmsn(np.tanh(1.5 * nrm(drone)))
    return out


# ---------------------------------------------------------------------------
# Batch 4: piano, stingers, music
# ---------------------------------------------------------------------------

def piano_note(rng, f0, vel, length, damp_at=None, detune=0.6):
    """Additive piano: stiff-string inharmonicity, strike-position spectrum,
    two-stage decay, two slightly detuned strings, hammer thump."""
    n = secs(length)
    t = tvec(n)
    B = 1e-4 * (f0 / 110) ** 0.6
    t60 = np.clip(9 * (110 / f0) ** 0.5, 1.5, 12)
    y = np.zeros(n)
    for k in range(1, min(40, int(6000 / f0)) + 1):
        fk = k * f0 * np.sqrt(1 + B * k * k)
        a = abs(np.sin(np.pi * k / 7)) / k ** 0.9 * np.exp(-k * (1 - vel) * 0.25)
        tk = t60 / (1 + 0.25 * (k - 1))
        env = 0.7 * np.exp(-6.91 * t / (tk * 0.25)) + 0.3 * np.exp(-6.91 * t / tk)
        dets = (-detune, detune) if k <= 12 else (0.0,)
        for d in dets:
            y += a * env * np.sin(2 * np.pi * fk * 2 ** (d / 1200) * t + rng.uniform(0, 0.2)) / len(dets)
    y *= 1 - np.exp(-t / 0.002)
    y = nrm(y) + 0.06 * vel * mix(nrm(lp(burst(rng, 0.01, 0.004), 800 + 1500 * vel)), np.zeros(n))[:n]
    if damp_at is not None and damp_at < length:
        i = secs(damp_at)
        y[i:] *= np.exp(-6.91 * tvec(n - i) / 0.25)
    return vel * y


def render_piano(rng, events, length, *, detune=0.6, detune_growth=0.0, rt60=2.4, wet=0.35):
    """events: [(time s, note name, velocity, ring s)] -> stereo piano in a room."""
    out = np.zeros((2, secs(length)))
    for t, name, vel, ring in events:
        f = hz(name)
        d = detune + detune_growth * t / length
        note = piano_note(rng, f, vel, min(ring + 0.4, 7.0), damp_at=ring, detune=d)
        place(out, note, t, 1.0, pan=np.clip((np.log2(f / 260)) * 0.25, -0.5, 0.5))
    body = out + 0.2 * reson(out, 180, 2)
    return reverb(lp(body, 7000), room_ir(rng, rt60, predelay=0.02, hf=0.45, stereo=True), wet=wet)


@sound("SFX_Evidence_Found", stereo=True, use="Stinger (2D): evidence secured; soft low piano dyad and a cold metallic shimmer.")
def evidence_found(rng):
    piano = render_piano(rng, [(0.02, "D3", .45, 3.5), (0.05, "A3", .4, 3.5), (0.5, "E4", .3, 3.0)], 4.0)
    n = piano.shape[1]
    out = piano.copy()
    m = secs(3.0)
    for ch in range(2):
        sh = sum(reson(white(rng, m), f, 60) for f in (2637, 3951 * (1 + 0.002 * ch)))
        place(out[ch], rmsn(sh) * glide(m, [(0, 0), (.4, 1), (1, 0)]) ** 2, 0.3, 0.06 * np.max(np.abs(piano)))
    return out


@sound("SFX_Expedition_Enter", stereo=True,
       use="Stinger (2D): entering an expedition; a door slams far away and the air pressure closes in.")
def expedition_enter(rng):
    n = secs(5.0)
    out = np.zeros((2, n))
    slam = strike(lp(burst(rng, 0.015, 0.006), 1500), wood(rng, 70, 0.5), 1.2)
    slam = reverb(lp(nrm(slam), 600), room_ir(rng, 3.0, predelay=0.05, hf=0.3, stereo=True), wet=0.9, dry=0.2)
    place(out, slam / np.max(np.abs(slam)), 0.1)
    m = secs(1.8)
    place(out, nrm(np.sin(2 * np.pi * 30 * tvec(m)) * hump(m, 1.5)), 0.2, 0.6)  # pressure
    m = n - secs(0.15)
    for ch in range(2):
        def ears(f, t):
            fc = np.interp(t, [0, .2, 1.3], [6000, 6000, 300])
            return 1 / np.sqrt(1 + (f / fc) ** 4)

        room = stft_shape(pink(rng, m), ears)
        out[ch, secs(0.15):] += 0.08 * rmsn(room) * glide(m, [(0, 0), (.05, 1), (.85, .8), (1, 0)])
    m = secs(3.0)
    ring = np.sin(2 * np.pi * 6800 * tvec(m)) * glide(m, [(0, 0), (.3, 1), (1, 0)]) ** 2
    place(out, 0.02 * ring, 0.8)
    return out


@sound("SFX_Expedition_Exit_Relief", stereo=True,
       use="Stinger (2D): back in the hotel hub; tension released, warm open chord, air let out.")
def expedition_exit(rng):
    out = render_piano(rng, [(0.02, "F2", .4, 4), (0.04, "C3", .35, 4), (0.3, "A3", .3, 4), (0.6, "C4", .25, 3.5)], 5.0)
    n = out.shape[1]
    t = tvec(n)
    pad = sum(np.sin(2 * np.pi * hz(x) * t) for x in ("F2", "C3", "A3")) * glide(n, [(0, 0), (.3, 1), (.7, .6), (1, 0)])
    m = secs(2.5)
    air = lp(pink(rng, m), 900) * glide(m, [(0, 0), (.3, 1), (1, 0)])
    lvl = np.max(np.abs(out))
    for ch in range(2):
        out[ch] += 0.15 * lvl * nrm(pad)
        place(out[ch], 0.12 * lvl * rmsn(air) / 4, 0.1)
    return out


@sound("MUS_Piano_Motif", stereo=True, target_db=-6.0,
       use="Music: sparse low piano motif (original), about 40 s; title screen after the first death.")
def mus_piano_motif(rng):
    beat = 1.2
    score = [(0, "D2", .5, 6), (0, "D3", .45, 6), (1.5, "F3", .4, 5), (3, "E3", .38, 5), (4.5, "A2", .42, 6),
             (8, "Bb1", .4, 6), (8, "D3", .45, 6), (9.5, "F3", .38, 5), (11, "G3", .4, 5), (12.5, "Bb2", .35, 6),
             (16, "A1", .45, 6), (16, "D3", .42, 6), (17.5, "F3", .36, 5), (19, "E3", .34, 5), (20.5, "C#3", .4, 6),
             (24, "D2", .45, 6), (24, "D3", .4, 6), (25.5, "A3", .3, 5), (27, "E4", .22, 6),
             (28, "D2", .4, 7), (28, "A2", .35, 7)]
    events = [(0.05 + b * beat * rng.uniform(0.99, 1.01), nm, v * rng.uniform(.93, 1.0), r) for b, nm, v, r in score]
    out = render_piano(rng, events, 42.0, rt60=2.8, wet=0.4)
    return out


DEPARTURE_CHORDS = ["F", "C/E", "Dm", "Bb", "F", "C", "Bb", "Bb", "Dm", "Bb", "F", "C", "Bb", "C", "F", "F"]
CHORD_NOTES = {"F": ["F2", "C3", "F3", "A3"], "C/E": ["E2", "C3", "G3", "C4"], "Dm": ["D2", "A2", "D3", "F3"],
               "Bb": ["Bb1", "F2", "Bb2", "D3"], "C": ["C2", "G2", "C3", "E3"]}
DEPARTURE_MELODY = ["A4", "G4", "A4", "F4", "C5", "G4", "F4", "D4", "F4", "D4", "C4", "E4", "D4", "E4", "F4", "F4"]


@sound("MUS_Ending_Departure", stereo=True, target_db=-6.0,
       use="Music: escape ending (original), about 60 s; bittersweet piano and pad, giving way to open wind.")
def mus_ending_departure(rng):
    beat = 60 / 66
    events = []
    for bar, (ch, mel) in enumerate(zip(DEPARTURE_CHORDS, DEPARTURE_MELODY)):
        t0 = 0.3 + bar * 4 * beat
        notes = CHORD_NOTES[ch]
        for i in range(4):
            events.append((t0 + i * beat, notes[i], 0.32 + 0.05 * (i == 0), 4 * beat if i == 0 else 2.5 * beat))
        events.append((t0 + 0.02, mel, 0.42, 4 * beat))
        if bar % 2 == 1:
            events.append((t0 + 2 * beat, DEPARTURE_MELODY[(bar + 1) % 16], 0.3, 2 * beat))
    events.append((0.3 + 16 * 4 * beat, "F2", 0.35, 7))
    events.append((0.3 + 16 * 4 * beat, "C4", 0.3, 7))
    length = 64.0
    out = render_piano(rng, events, length, rt60=2.4, wet=0.35)
    n = out.shape[1]
    t = tvec(n)
    pad = np.zeros(n)
    for bar, ch in enumerate(DEPARTURE_CHORDS):
        i0, i1 = secs(0.3 + bar * 4 * beat), secs(0.3 + (bar + 1) * 4 * beat)
        seg = sum(np.sin(2 * np.pi * hz(x) * 2 * t[i0:i1]) for x in CHORD_NOTES[ch][1:])
        pad[i0:i1] += seg * hump(i1 - i0, 0.5)
    pad *= glide(n, [(0, 0), (.15, 1), (.8, 1), (1, 0)])
    lvl = np.max(np.abs(out))
    m = secs(25)
    wind = np.zeros((2, m))
    for c in range(2):
        g = control(rng, m, 0.3)

        def wg(f, tt, g=g):
            fc = 200 + 900 * at(g, tt)
            return 1 / np.sqrt(1 + (f / fc) ** 4) * (f > 25)

        wind[c] = rmsn(stft_shape(pink(rng, m), wg)) * glide(m, [(0, 0), (.4, 1), (.85, 1), (1, 0)]) ** 1.5
    for c in range(2):
        out[c] += 0.08 * lvl * nrm(pad)
    place(out, 0.04 * lvl * wind, n / SR - 25)
    return out


RESIDENCY_BARS = [("D2", ["F3", "A3", "D4"], "A4"), ("D2", ["G3", "Bb3", "D4"], "Bb4"), ("A1", ["G3", "C#4", "E4"], "A4"),
                  ("D2", ["F3", "A3", "D4"], "F4"), ("Bb1", ["F3", "Bb3", "D4"], "D5"), ("G1", ["G3", "Bb3", "D4"], "C5"),
                  ("E2", ["G3", "Bb3", "C#4"], "Bb4"), ("A1", ["G3", "C#4", "E4"], "A4"),
                  ("D2", ["F3", "A3", "D4"], "A4"), ("C2", ["F3", "A3", "D4"], "G4"), ("Bb1", ["F3", "Bb3", "D4"], "F4"),
                  ("Eb2", ["G3", "Bb3", "Eb4"], "G4"), ("D2", ["F3", "A3", "C#4"], "E4"), ("Eb2", ["G3", "Bb3", "D4"], "Eb4"),
                  ("D2", ["F3", "A3", "C#4"], "D4"), ("D1", ["D3", "Eb3", "A3"], "Eb4")]


@sound("MUS_Ending_Residency", stereo=True, target_db=-6.0,
       use="Music: 'you stay' ending (original), about 60 s; a slow waltz on a piano drifting out of tune over a low drone.")
def mus_ending_residency(rng):
    events = []
    t = 0.3
    for bar, (bass, chord, mel) in enumerate(RESIDENCY_BARS):
        beat = 60 / 64 * (1 + 0.5 * (bar / len(RESIDENCY_BARS)) ** 2)  # dragging
        events.append((t, bass, 0.4, 3 * beat))
        for b in (1, 2):
            for x in chord:
                events.append((t + b * beat + rng.uniform(0, 0.015), x, 0.25, beat * 0.8))
        events.append((t + rng.uniform(0, 0.03), mel, 0.36, 2 * beat))
        t += 3 * beat
    length = t + 6.0
    out = render_piano(rng, events, length, detune=1.0, detune_growth=14.0, rt60=3.0, wet=0.4)
    n = out.shape[1]
    tt = tvec(n)
    drone = sum(a * np.sin(2 * np.pi * f * tt) for f, a in ((36.7, 1), (37.05, .8), (55.0, .3)))
    drone = drone * glide(n, [(0, 0), (.3, 0), (.8, 1), (1, 0)])
    lvl = np.max(np.abs(out))
    for c in range(2):
        out[c] += 0.25 * lvl * nrm(drone)
    return out


# ---------------------------------------------------------------------------
# Batch 5: The Choir, The Drowned, The Familiar, dawn ending, UI back
# ---------------------------------------------------------------------------

def _hum(rng, f, amp):
    """Wordless closed-mouth hum: band-limited glottal-like source through a
    nasal murmur filter. f and amp are per-sample arrays."""
    n = len(f)
    f = f * (1 + 0.004 * np.sin(2 * np.pi * rng.uniform(4.8, 5.6) * tvec(n)) + 0.002 * control(rng, n, 6, -1, 1))
    phase = 2 * np.pi * np.cumsum(f) / SR
    src = sum(np.sin(k * phase) / k ** 1.3 for k in range(1, 22))
    b, a = signal.iirnotch(900, 2, fs=SR)
    v = signal.lfilter(b, a, reson(src, 270, 3) + 0.08 * reson(src, 2300, 8) + 0.5 * lp(src, 400))
    return lp(v, 1200) * amp


def _breath(rng, dur, shift=1.0, inhale=False):
    m = secs(dur)
    b = fft_gauss(white(rng, m), [(600 * shift, 1), (1200 * shift, .7), (2500 * shift, .35)], 0.3)
    env = glide(m, [(0, 0), (.3, 1), (.7, .8), (1, 0)]) ** (1.5 if inhale else 1.0)
    return rmsn(lp(b, 3500)) * env


@sound("SFX_Choir_Breath_Loop", loop=True, target_db=AMBIENCE_DB,
       use="The Choir nearby: many overlapping breaths, very quiet. Spatialised, 6 s loop.")
def choir_breath(rng):
    L, F, W = secs(6), secs(0.8), secs(0.5)
    n = L + F + W
    buf = np.zeros(n)
    for _ in range(9):  # each throat keeps its own slow pace
        shift = rng.uniform(0.8, 1.25)
        t = rng.uniform(-1.0, 0.5)
        while t < n / SR:
            d = rng.uniform(0.9, 1.6)
            if t + d > 0:
                b = _breath(rng, d, shift, inhale=rng.random() < 0.5)
                s = max(0.0, t)
                place(buf, b[secs(s - t):], s, rng.uniform(0.3, 0.7))
            t += d + rng.uniform(0.4, 1.2)
    out = reverb(buf, room_ir(rng, 0.9, hf=0.4), wet=0.3)
    return loopify(out[W:], L, F)[0]


@sound("SFX_Choir_Reveal", use="The Choir turns towards the player: a chord of hums that slides apart out of tune.")
def choir_reveal(rng):
    n = secs(3.2)
    buf = np.zeros(n)
    m = secs(3.0)
    for name, cents, g in (("D3", 40, 1), ("F3", -60, .8), ("A3", 25, .7), ("D4", -90, .5), ("A2", -20, .6)):
        f = hz(name) * 2 ** (glide(m, [(0, 0), (.3, 0), (1, cents)]) / 1200)
        amp = glide(m, [(0, 0), (.12, .8), (.5, 1), (.85, .9), (1, 0)])
        place(buf, nrm(_hum(rng, f, amp)), rng.uniform(0, 0.08), g)
    return reverb(buf, room_ir(rng, 1.4, hf=0.4), wet=0.3)


@sound("SFX_Choir_Lunge", use="The Choir attacks: hum cluster spikes into a rushing breath, wild vibrato, air whoosh.")
def choir_lunge(rng):
    n = secs(1.8)
    buf = np.zeros(n)
    m = secs(1.1)
    for name, g in (("D3", 1), ("D#3", .8), ("G#3", .7), ("A3", .6)):
        f = hz(name) * 2 ** (glide(m, [(0, 0), (1, 200)]) / 1200)
        f *= 1 + 0.03 * np.sin(2 * np.pi * rng.uniform(9, 13) * tvec(m))
        amp = glide(m, [(0, 0), (.08, 1), (.7, .8), (1, 0)])
        place(buf, nrm(_hum(rng, f, amp)), 0.0, g)
    dur = m / SR

    def rush(f, t):
        k = np.clip(t / dur, 0, 1)
        return np.interp(k, [0, .3, 1], [0, 1, 0]) * gauss_band(f, 700 * 4 ** k, 0.6)

    place(buf, nrm(stft_shape(white(rng, m), rush, 1024)), 0.05, 1.2)
    return reverb(buf, room_ir(rng, 0.9, hf=0.4), wet=0.2)


def _bubbles(rng, count, span, lo=300, hi=1500, g=1.0):
    """A cluster of small bubble 'blips' (pitch rises as each bubble resonates)."""
    buf = np.zeros(secs(span + 0.1))
    for _ in range(count):
        m = secs(0.05)
        t = tvec(m)
        f0 = rng.uniform(lo, hi)
        f = f0 * (1 + 0.6 * np.minimum(t / 0.02, 1))
        b = np.sin(2 * np.pi * np.cumsum(f) / SR) * decay_env(m, rng.uniform(0.015, 0.035), 0.0008)
        place(buf, b, rng.uniform(0, span) ** 1.0, g * rng.uniform(0.2, 1.0))
    return buf


def _splash(rng, dur, cutoff=5000):
    m = secs(dur)
    s = lp(bp(white(rng, m), 300, 9000), cutoff) * decay_env(m, dur * 0.6, 0.004)
    return s * (1 + 0.6 * control(rng, m, 70, -1, 1))


@sound("SFX_Water_Wade_{v:02d}", variants=[1, 2, 3],
       use="Player footstep in shin-deep water (flooded areas). Randomise among 01-03.")
def water_wade(rng, variant):
    buf = np.zeros(secs(1.2))
    m = secs(0.45)
    push = lp(pink(rng, m), 900) * glide(m, [(0, 0), (.4, 1), (1, 0)])  # leg drives through
    place(buf, rmsn(push), 0.0, 0.25)
    place(buf, nrm(_splash(rng, rng.uniform(0.18, 0.3))), 0.18, 0.8)
    place(buf, nrm(_bubbles(rng, rng.integers(15, 30), 0.4)), 0.2, 0.5)
    place(buf, nrm(lp(burst(rng, 0.05, 0.03), 200)), 0.2, 0.4)  # foot meets floor under water
    return reverb(buf, room_ir(rng, 1.0, hf=0.6), wet=0.2)


@sound("SFX_Drowned_Surface", use="The Drowned: something large breaks the water's surface, sheets of water fall back.")
def drowned_surface(rng):
    buf = np.zeros(secs(3.0))
    m = secs(0.8)
    place(buf, nrm(np.sin(2 * np.pi * 38 * tvec(m)) * hump(m, 2)), 0.0, 0.7)  # displacement
    place(buf, nrm(_splash(rng, 0.5, 6000)), 0.15, 1.0)
    place(buf, nrm(_bubbles(rng, 120, 1.0, 200, 1200)), 0.1, 0.6)
    m = secs(1.4)
    fall = lp(bp(white(rng, m), 400, 8000), 5000) * glide(m, [(0, 1), (.3, .7), (1, 0)])
    fall *= 0.4 + 0.6 * control(rng, m, 25)  # broken streams
    place(buf, rmsn(lp(fall, 3000)), 0.45, 0.25)
    for _ in range(25):  # big drops
        place(buf, nrm(_splash(rng, 0.04, 4000)), rng.uniform(0.6, 2.2), rng.uniform(.1, .35))
    return reverb(buf, room_ir(rng, 1.8, hf=0.55), wet=0.3)


@sound("SFX_Drowned_Grab", use="The Drowned seizes the player: sudden splash, wet slap of a grip, churning drag.")
def drowned_grab(rng):
    buf = np.zeros(secs(1.8))
    place(buf, nrm(_splash(rng, 0.25, 7000)), 0.0, 1.0)
    slap = mix(nrm(lp(burst(rng, 0.008, 0.003), 3000)), 0.6 * nrm(lp(burst(rng, 0.04, 0.02), 250)))
    place(buf, slap, 0.06, 0.9)
    m = secs(1.0)
    churn = lp(pink(rng, m), 1200) * glide(m, [(0, 0), (.2, 1), (1, 0)]) * (1 + 0.6 * control(rng, m, 8, -1, 1))
    place(buf, rmsn(churn), 0.15, 0.3)
    place(buf, nrm(_bubbles(rng, 60, 0.9, 200, 900)), 0.15, 0.5)
    return reverb(buf, room_ir(rng, 1.4, hf=0.55), wet=0.25)


@sound("SFX_Water_Drip_Loop", loop=True,
       use="Dripping water point source (flooded areas, bathrooms). 8 s exactly circular loop.")
def water_drip(rng):
    L = secs(8)

    def events(buf):
        for _ in range(3):
            period = rng.uniform(0.9, 2.6)
            t = rng.uniform(0, period)
            while t < 8:
                place(buf, _drip(rng), t, rng.uniform(.5, 1.0))
                t += period * rng.uniform(0.9, 1.1)

    ev = _events_loop(L, secs(0.5), events)[0]
    ev = wrap_tail(reverb(ev, room_ir(rng, 1.2, hf=0.8), wet=0.4), L)
    floor = fft_band(pink(rng, L), 200, 3000)
    return ev + 0.004 * rmsn(floor) * np.max(np.abs(ev))


@sound("SFX_Amb_Flooded_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Flooded-room expedition: lapping water, gurgles, dripping pipes, a large wet room.")
def amb_flooded(rng):
    T = 30
    L, F, W = secs(T), secs(3), secs(2)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        waves = 0.5 + 0.5 * np.sin(2 * np.pi * np.cumsum(0.35 + 0.15 * control(rng, n, 0.2)) / SR) ** 2
        lap = lp(bp(white(rng, n), 150, 2500), 1500) * waves * (1 + 0.5 * control(rng, n, 10, -1, 1))
        out[ch] = rmsn(lp(pink(rng, n), 300)) + db(-3) * rmsn(lap)
    out = loopify(out[:, W:], L, F)
    wet_room = room_ir(rng, 1.8, hf=0.6, stereo=True)

    def events(buf):
        for _ in range(3):
            pan = rng.uniform(-.8, .8)
            period = rng.uniform(1.2, 3.5)
            t = rng.uniform(0, period)
            while t < T:
                place(buf, _drip(rng), t, rng.uniform(.4, .9), pan=pan)
                t += period * rng.uniform(0.85, 1.15)
        for _ in range(6):  # gurgles
            place(buf, nrm(_bubbles(rng, rng.integers(8, 20), 0.4, 150, 700)), rng.uniform(0, T), 0.5,
                  pan=rng.uniform(-.8, .8))
        for _ in range(2):  # pipe knocks
            c = strike(lp(burst(rng, 0.01, 0.004), 1200), metal(rng, rng.uniform(200, 300), 0.3), 1.0)
            place(buf, nrm(c), rng.uniform(0, T), 0.4, pan=rng.uniform(-.6, .6))

    ev = wrap_tail(reverb(_events_loop(L, secs(1), events), wet_room, wet=0.5), L)
    return out + db(-5) * np.max(np.abs(out)) * nrm(ev)


@sound("SFX_Familiar_Footsteps", use="The Familiar: the player's own carpet footsteps, but slightly too slow. About 3 s.")
def familiar_footsteps(rng):
    buf = np.zeros(secs(3.6))
    cadence = 0.68  # the player's walk is about 0.5 s per step
    for i in range(5):
        v = i % 4 + 1
        step = footstep_carpet(rng_for(f"SFX_Footstep_Carpet_{v:02d}"), v)  # identical to the player's
        place(buf, nrm(step), 0.02 + i * cadence * rng.uniform(0.98, 1.02), 0.9 * rng.uniform(0.9, 1.0))
    return buf


@sound("SFX_Familiar_Vanish", use="The Familiar disappears: a soft intake of air, slight pressure dip.")
def familiar_vanish(rng):
    buf = np.zeros(secs(1.6))
    m = secs(0.9)
    dur = m / SR

    def gain(f, t):
        k = np.clip(t / dur, 0, 1)
        return k ** 2 * np.clip((1 - k) / 0.08, 0, 1) * gauss_band(f, 500 * 3 ** k, 1.0)

    place(buf, nrm(stft_shape(pink(rng, m), gain, 1024)), 0.02, 1.0)
    m = secs(0.5)
    place(buf, nrm(np.sin(2 * np.pi * 34 * tvec(m)) * hump(m, 2)), 0.7, 0.4)
    return reverb(buf, room_ir(rng, 1.0, hf=0.4), wet=0.25)


def _distant_bird(rng):
    """A generic synthetic chirp phrase: FM sweeps, not modelled on any species."""
    out = np.zeros(secs(1.2))
    t = 0.0
    base = rng.uniform(2800, 4200)
    for _ in range(rng.integers(2, 5)):
        m = secs(rng.uniform(0.05, 0.12))
        f = base * glide(m, [(0, 1), (.5, rng.uniform(1.1, 1.4)), (1, rng.uniform(0.8, 1.0))])
        f *= 1 + 0.03 * np.sin(2 * np.pi * rng.uniform(30, 60) * tvec(m))
        place(out, np.sin(2 * np.pi * np.cumsum(f) / SR) * hump(m, 1.5), t, rng.uniform(.5, 1))
        t += m / SR + rng.uniform(0.04, 0.12)
    return out


@sound("SFX_Ending_DoorsOpen_Dawn", stereo=True,
       use="Escape ending (2D): heavy front doors unlatch and swing open onto quiet snow at dawn, birds far off.")
def ending_doors_dawn(rng):
    n = secs(14.0)
    out = np.zeros((2, n))
    for pan, t0 in ((-0.4, 0.3), (0.4, 0.45)):  # two door leaves
        place(out, _latch(rng, 1400), t0, 0.7, pan=pan)
        c = creak(rng, 1.8, glide(secs(1.8), [(0, 20), (.3, 60), (.7, 45), (1, 15)]),
                  [(140, 4, .6), (300, 5, .5), (760, 12, 1), (1500, 14, .5)], jitter=0.25)
        place(out, nrm(c), t0 + 0.2, 0.45, pan=pan)
    m = n - secs(0.8)
    k = glide(m, [(0, 0), (.25, 1), (1, 1)])  # outside opening up
    for ch in range(2):
        g = control(rng, m, 0.2)

        def wind(f, t, g=g):
            fc = 150 + 400 * at(g, t)
            return (0.5 + 0.5 * at(g, t)) / np.sqrt(1 + (f / fc) ** 4) * (f > 25)

        w = rmsn(stft_shape(pink(rng, m), wind))
        snow = rmsn(lp(bp(white(rng, m), 3000, 9000), 6000)) * 0.03
        out[ch, secs(0.8):] += 0.2 * (w + snow) * k
    for _ in range(9):
        b = lp(_distant_bird(rng), 5000)
        place(out, 0.04 * nrm(b), rng.uniform(3.5, 12.5), pan=rng.uniform(-.9, .9))
    out = reverb(out, room_ir(rng, 1.5, hf=0.5, stereo=True), wet=0.2)[:, :n]
    fo = secs(1.5)
    out[:, -fo:] *= np.cos(0.5 * np.pi * np.linspace(0, 1, fo))
    return out


@sound("SFX_UI_Back", target_db=-6.0, use="Menu back / cancel: a soft paper slide.")
def ui_back(rng):
    buf = np.zeros(secs(0.3))
    m = secs(0.13)
    place(buf, nrm(bp(white(rng, m), 1500, 7000) * glide(m, [(0, 0), (.3, 1), (1, 0)])), 0.003, 1.0)
    place(buf, nrm(lp(burst(rng, 0.01, 0.004), 1500)), 0.12, 0.25)
    return buf


# ---------------------------------------------------------------------------
# Finishing, checks, output
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# Batch 7: the guest-room nightmares (seals, portraits, bleeding walls)
# ---------------------------------------------------------------------------

@sound("SFX_Camera_Flash", use="Room 323: an old flashgun firing - capacitor whine rising, a pop, the bulb ticking as it cools.")
def camera_flash(rng):
    n = secs(1.6)
    out = np.zeros(n)
    m = secs(0.55)
    whine = np.sin(2 * np.pi * np.cumsum(glide(m, [(0, 2200), (1, 7400)])) / SR) * glide(m, [(0, 0), (.2, .3), (1, 1)])
    place(out, 0.18 * whine, 0.0)
    pop = nrm(mix(lp(burst(rng, 0.03, 0.012), 5000), 0.6 * nrm(strike(burst(rng, 0.004, 0.001), [(420, 0.08, 1), (1310, 0.05, .5)], 0.2))))
    place(out, pop, 0.55, 1.0)
    for k in range(5):
        place(out, nrm(hp(burst(rng, 0.002, 0.0006), 4000)), 0.75 + k * rng.uniform(0.08, 0.16), 0.12 / (k + 1))
    return reverb(out, room_ir(rng, 0.8, hf=0.5), wet=0.2)


@sound("SFX_Blood_Drip_Loop", loop=True,
       use="A bleeding wall: thick slow drops into a pool, a wet trickle. Spatialised point source, 8 s exact loop.")
def blood_drip(rng):
    L = secs(8)

    def events(buf):
        for _ in range(2):
            period = rng.uniform(1.4, 3.2)
            t = rng.uniform(0, period)
            while t < 8:
                d = lp(_drip(rng), 900)  # heavier than water: darker, lower
                place(buf, nrm(d), t, rng.uniform(.5, 1.0))
                t += period * rng.uniform(0.85, 1.15)

    ev = _events_loop(L, secs(0.5), events)[0]
    ev = wrap_tail(reverb(ev, room_ir(rng, 0.9, hf=0.5), wet=0.3), L)
    trickle = fft_band(white(rng, L), 300, 1800) * (0.5 + 0.5 * control(rng, L, 3))
    t = tvec(L)
    trickle *= 0.6 + 0.4 * np.sin(2 * np.pi * t / 8.0) ** 2  # periodic: keeps the loop exact
    return ev + 0.06 * rmsn(trickle) * np.max(np.abs(ev))


@sound("SFX_Whispers_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Many people whispering just out of hearing, no words. Room-adventure bed. 12 s loop.")
def whispers_loop(rng):
    L, F, W = secs(12), secs(1.0), secs(0.6)
    n = L + F + W
    out = np.zeros((2, n))
    for _ in range(14):
        t = rng.uniform(-0.5, 12)
        while t < n / SR:
            d = rng.uniform(0.25, 0.9)
            m = secs(d)
            syl = fft_gauss(white(rng, m), [(rng.uniform(1800, 2600), 1), (rng.uniform(3800, 5200), .6), (rng.uniform(700, 1100), .3)], 0.35)
            env = glide(m, [(0, 0), (.15, 1), (.5, .5), (.7, .9), (1, 0)]) * (0.6 + 0.4 * control(rng, m, 14))
            if t >= 0:
                place(out, rmsn(syl) * env, t, rng.uniform(0.15, 0.5), pan=rng.uniform(-0.9, 0.9))
            t += d + rng.uniform(0.05, 1.4)
    out = reverb(out, room_ir(rng, 1.1, hf=0.35), wet=0.4)
    return loopify(out[:, W:], L, F)


@sound("SFX_Wall_Breath_Loop", loop=True, target_db=AMBIENCE_DB,
       use="Room 327: the wall breathing - one huge slow lung, wet and close. Spatialised, 8 s exact loop.")
def wall_breath(rng):
    L = secs(8)
    out = np.zeros(L + secs(2))
    place(out, _breath(rng, 3.2, 0.45, inhale=True), 0.2, 1.0)
    place(out, _breath(rng, 3.6, 0.38), 4.0, 0.9)
    t = tvec(L + secs(2))
    out += 0.15 * lp(brown(rng, len(out)), 120) * np.max(np.abs(out))
    return wrap_tail(reverb(out, room_ir(rng, 0.5, hf=0.3), wet=0.2), L)


@sound("SFX_Candle_Light", use="A match struck and a candle wick catching.")
def candle_light(rng):
    n = secs(1.4)
    out = np.zeros(n)
    place(out, nrm(bp(burst(rng, 0.12, 0.05), 1500, 7000)), 0.0, 0.8)  # strike
    flare = bp(white(rng, secs(0.6)), 300, 3000) * glide(secs(0.6), [(0, 0), (.1, 1), (1, 0)])
    place(out, rmsn(flare), 0.1, 0.35)
    place(out, rmsn(lp(white(rng, secs(0.5)), 600)) * glide(secs(0.5), [(0, 0), (.3, .5), (1, 0)]), 0.6, 0.2)
    return reverb(out, room_ir(rng, 0.6, hf=0.5), wet=0.15)


@sound("SFX_Candle_Snuff", use="Every candle in the room going out at once: a breath, a hiss, smoke.")
def candle_snuff(rng):
    n = secs(2.2)
    out = np.zeros(n)
    place(out, _breath(rng, 1.1, 0.7), 0.0, 1.0)
    for k in range(4):
        place(out, rmsn(bp(white(rng, secs(0.25)), 2000, 8000)) * decay_env(secs(0.25), 0.15), 0.5 + 0.07 * k, 0.4)
    return reverb(out, room_ir(rng, 1.3, hf=0.4), wet=0.35)


@sound("SFX_Seal_Break", stereo=True,
       use="A seal on the way out breaks: a deep wooden crack, a bolt drawing back somewhere far off, a sigh through the walls.")
def seal_break(rng):
    n = secs(4.0)
    out = np.zeros((2, n))
    crack = nrm(strike(lp(burst(rng, 0.01, 0.004), 4000), [(f, rng.uniform(0.2, 0.9), 1 / (i + 1)) for i, f in enumerate(np.geomspace(70, 900, 9))], 1.5))
    place(out, crack, 0.0, 1.0, pan=-0.1)
    bolt = nrm(strike(hp(burst(rng, 0.008, 0.003), 800), [(1850, .15, 1), (3100, .1, .6), (5200, .08, .3)], 0.4))
    place(out, bolt, 0.9, 0.35, pan=0.5)
    place(out, bolt, 1.05, 0.25, pan=0.5)
    sigh = _breath(rng, 2.2, 0.35)
    place(out, sigh, 1.3, 0.6, pan=-0.4)
    return reverb(out, room_ir(rng, 2.2, hf=0.35), wet=0.45)


@sound("SFX_Party_Murmur_Loop", loop=True, stereo=True, target_db=AMBIENCE_DB,
       use="Room 314: a party in the next room - crowd murmur, glasses, a laugh that goes on a little too long. 20 s loop.")
def party_murmur(rng):
    L, F, W = secs(20), secs(2.0), secs(1.0)
    n = L + F + W
    out = np.zeros((2, n))
    for ch in range(2):
        murmur = fft_gauss(pink(rng, n), [(300, 1), (900, .8), (2200, .35)], 0.6) * (0.7 + 0.3 * control(rng, n, 2))
        out[ch] = rmsn(lp(murmur, 2500))
    for _ in range(18):  # glasses
        g = nrm(strike(hp(burst(rng, 0.002, 0.0006), 2000), [(f, rng.uniform(.3, .8), 1) for f in rng.uniform(2500, 5200, 3)], 1.0))
        place(out, g, rng.uniform(0, 20), rng.uniform(.05, .15), pan=rng.uniform(-.8, .8))
    for _ in range(3):  # laughs that do not stop when they should
        t0, d = rng.uniform(1, 17), rng.uniform(1.5, 3.0)
        m = secs(d)
        pulses = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * rng.uniform(4, 6) * tvec(m)))
        laugh = fft_gauss(white(rng, m), [(rng.uniform(600, 900), 1), (1800, .5)], 0.3) * lp(pulses, 30) * glide(m, [(0, 0), (.1, 1), (.8, .8), (1, 0)])
        place(out, rmsn(laugh), t0, 0.25, pan=rng.uniform(-.6, .6))
    out = reverb(lp(out, 3000), room_ir(rng, 1.4, hf=0.3), wet=0.4)  # through a wall
    return loopify(out[:, W:], L, F)


@sound("SFX_Portrait_Turn", use="A painted face moving: dry canvas creak and a soft wet click, like an eye opening.")
def portrait_turn(rng):
    n = secs(1.0)
    out = np.zeros(n)
    place(out, 0.6 * nrm(creak(rng, 0.5, 30, [(700, 8, 1.0), (1500, 10, 0.5)])), 0.0)
    click = nrm(lp(strike(burst(rng, 0.003, 0.001), [(900, .03, 1), (2100, .02, .4)], 0.1), 3500))
    place(out, click, 0.55, 0.7)
    return reverb(out, room_ir(rng, 0.6, hf=0.4), wet=0.2)


# ---------------------------------------------------------------------------
# Batch 8: fear, scares and dying
# ---------------------------------------------------------------------------

def _screech(rng, dur, f0, f1, rough=0.6):
    """An inhuman shriek: detuned saw stack gliding up, through moving vocal formants, ring-modulated, with grit."""
    n = secs(dur)
    out = np.zeros(n)
    for k in range(5):
        f = glide(n, [(0, f0 * rng.uniform(0.97, 1.03)), (0.25, f1 * rng.uniform(0.95, 1.05)), (1, f1 * rng.uniform(0.7, 0.85))])
        ph = 2 * np.pi * np.cumsum(f) / SR
        out += ((ph / (2 * np.pi)) % 1.0 * 2 - 1) / (k + 1) ** 0.3
    formants = [(rng.uniform(700, 1100), 1.0), (rng.uniform(1800, 2600), 0.8), (rng.uniform(3000, 4200), 0.5)]
    shaped = sum(g * reson(out, fc, 6) for fc, g in formants)
    ring = np.sin(2 * np.pi * np.cumsum(glide(n, [(0, 90), (1, 140)])) / SR)
    grit = bp(white(rng, n), 2000, 9000) * rough
    env = glide(n, [(0, 0), (0.04, 1), (0.5, 0.85), (1, 0)])
    return (rmsn(shaped) * (0.7 + 0.3 * ring) + 0.4 * rmsn(grit)) * env




@sound("SFX_Shriek_{v:02d}", variants=[1, 2, 3, 4], stereo=True,
       use="Something behind a door, or in the dark: an inhuman shriek. Four different throats.")
def shriek(rng, variant):
    params = {1: (1.6, 380, 1400, 0.6), 2: (2.2, 220, 900, 0.9), 3: (1.2, 600, 2200, 0.4), 4: (2.8, 160, 700, 1.0)}[variant]
    dur, f0, f1, rough = params
    out = np.zeros((2, secs(dur + 1.5)))
    s = _screech(rng, dur, f0, f1, rough)
    place(out, s, 0.0, 1.0, pan=-0.2)
    place(out, _screech(rng, dur * 0.9, f0 * 1.07, f1 * 1.1, rough), 0.03, 0.6, pan=0.3)
    if variant in (2, 4):
        place(out, rmsn(lp(brown(rng, secs(dur)), 120)) * glide(secs(dur), [(0, 0), (.1, 1), (1, 0)]), 0.0, 0.5)  # chest
    return reverb(out, room_ir(rng, 1.6, hf=0.4), wet=0.35)


@sound("SFX_Player_Gasp_{v:02d}", variants=[1, 2, 3], use="You, frightened: a sharp intake of breath, a whimper on the way out.")
def gasp(rng, variant):
    n = secs(1.6)
    out = np.zeros(n)
    inhale = _breath(rng, rng.uniform(0.25, 0.4), rng.uniform(1.2, 1.6), inhale=True)
    place(out, inhale * glide(len(inhale), [(0, 0.3), (0.6, 1), (1, 0.6)]), 0.0, 1.0)
    out_b = _breath(rng, rng.uniform(0.6, 0.9), rng.uniform(0.8, 1.1))
    if variant != 2:
        m = len(out_b)
        f = glide(m, [(0, rng.uniform(260, 330)), (1, rng.uniform(180, 220))])
        whimper = np.sin(2 * np.pi * np.cumsum(f) / SR) * glide(m, [(0, 0), (.2, .5), (1, 0)]) * (0.6 + 0.4 * control(rng, m, 8))
        out_b = out_b + 0.25 * reson(whimper, 700, 4)
    place(out, out_b, 0.45, 0.7)
    return reverb(out, room_ir(rng, 0.5, hf=0.4), wet=0.12)


@sound("SFX_Blood_Gurgle_{v:02d}", variants=[1, 2], use="Dying: a choked, wet gurgle, bubbles in the throat.")
def gurgle(rng, variant):
    n = secs(2.4)
    out = np.zeros(n)
    t = 0.05
    while t < 2.1:
        m = secs(rng.uniform(0.02, 0.06))
        f = rng.uniform(120, 420) * (1 + 0.8 * np.linspace(0, 1, m))
        b = np.sin(2 * np.pi * np.cumsum(f) / SR) * decay_env(m, 0.03)
        place(out, b, t, rng.uniform(0.3, 1.0))
        t += rng.uniform(0.02, 0.12)
    throat = lp(brown(rng, n), 300) * glide(n, [(0, 0), (.1, 1), (.8, .7), (1, 0)])
    rasp = bp(white(rng, n), 300, 1600) * (0.5 + 0.5 * control(rng, n, 12)) * glide(n, [(0, 0), (.2, .6), (1, 0)])
    return lp(out, 1800) + 0.5 * rmsn(throat) + 0.2 * rmsn(rasp)


@sound("SFX_Death_Scream", stereo=True, use="Your last scream, cut off.")
def death_scream(rng):
    n = secs(2.2)
    out = np.zeros((2, n))
    m = secs(1.1)
    f = glide(m, [(0, 240), (0.15, 520), (0.8, 470), (1, 300)])
    ph = 2 * np.pi * np.cumsum(f) / SR
    src = sum(np.sin(k * ph) / k ** 1.1 for k in range(1, 24))
    v = reson(src, 800, 5) + 0.7 * reson(src, 1700, 7) + 0.4 * reson(src, 2900, 9)
    v = rmsn(v + 0.25 * rmsn(bp(white(rng, m), 1500, 6000))) * glide(m, [(0, 0), (.05, 1), (.9, .9), (1, 0)])
    place(out, v, 0.0, 1.0)
    place(out, nrm(lp(burst(rng, 0.05, 0.02), 300)), 1.1, 0.9)  # cut off
    return reverb(out, room_ir(rng, 1.0, hf=0.4), wet=0.25)


@sound("SFX_Blink_Scare", stereo=True, use="The lights go: a dead electrical clunk, a sub hit, a rush of air.")
def blink_scare(rng):
    n = secs(2.6)
    out = np.zeros((2, n))
    clunk = nrm(strike(lp(burst(rng, 0.01, 0.004), 3000), [(110, .2, 1), (330, .15, .6), (2400, .05, .3)], 0.5))
    place(out, clunk, 0.0, 0.8)
    sub = np.sin(2 * np.pi * np.cumsum(glide(secs(1.2), [(0, 60), (1, 32)])) / SR) * decay_env(secs(1.2), 0.9)
    place(out, sub, 0.02, 1.0)
    whoosh = fft_band(white(rng, secs(1.6)), 200, 4000) * glide(secs(1.6), [(0, 0), (.3, 1), (1, 0)])
    place(out, rmsn(whoosh), 0.1, 0.3, pan=0.4)
    return reverb(out, room_ir(rng, 1.8, hf=0.35), wet=0.35)


def finish(x, spec):
    """DC/rumble removal, tail trim and fades (one-shots), peak normalisation,
    TPDF dither to int16. Returns (int16 array shaped (ch, n), clipped count)."""
    x = np.atleast_2d(np.asarray(x, dtype=float))
    if spec.stereo and x.shape[0] == 1:
        x = np.vstack([x, x])
    if not spec.stereo and x.shape[0] == 2:
        x = x.mean(axis=0, keepdims=True)
    if spec.loop:
        x = x - x.mean(axis=1, keepdims=True)
    else:
        x = hp(x, 20)
        env = np.max(np.abs(x), axis=0)
        last = np.flatnonzero(env > env.max() * db(-65))
        end = min(x.shape[1], (last[-1] if len(last) else x.shape[1]) + secs(0.05))
        x = x[:, :end]
        fi, fo = secs(0.001), min(secs(0.04), end // 4)
        x[:, :fi] *= np.linspace(0, 1, fi)
        x[:, -fo:] *= np.cos(0.5 * np.pi * np.linspace(0, 1, fo))
    x *= db(spec.target_db) / np.max(np.abs(x))
    d = rng_for(spec.name + "/dither")
    tpdf = d.random(x.shape) - d.random(x.shape)
    q = np.round(x * 32767 + tpdf)
    clipped = int(np.sum(np.abs(q) > 32767))
    return np.clip(q, -32768, 32767).astype(np.int16), clipped


def seam_check(q):
    """Loop seam: high-passed signal across the wrap point must not spike
    above what the material does elsewhere. Returns worst ratio (<1.2 passes)."""
    x = q.astype(float)
    w = secs(0.25)
    worst = 0.0
    for c in x:
        seg = np.concatenate([c[-w:], c[:w]])
        h = hp(seg, 5000, 4)[secs(0.03):]
        mid = w - secs(0.03)
        r = secs(0.002)
        seam = np.max(np.abs(h[mid - r:mid + r]))
        rest = np.max(np.abs(np.concatenate([h[:mid - r], h[mid + r:]])))
        worst = max(worst, seam / max(rest, 1e-9))
    return worst


def dbfs(v):
    return 20 * np.log10(max(v, 1e-9) / 32768)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT)
    ap.add_argument("--only", nargs="*", default=None)
    ap.add_argument("--no-manifest", action="store_true")
    args = ap.parse_args(argv)
    args.out.mkdir(parents=True, exist_ok=True)

    specs = [s for s in REGISTRY if not args.only or any(o.lower() in s.name.lower() for o in args.only)]
    rows, failed, total = [], [], 0
    print(f"{'file':34} {'ch':>2} {'dur s':>6} {'loop':>4} {'peak':>7} {'rms':>7} {'clip':>4} {'check':>14}  time")
    for spec in specs:
        t0 = time.time()
        q, clipped = finish(spec.fn(rng_for(spec.name), **spec.kwargs), spec)
        path = args.out / f"{spec.name}.wav"
        wavfile.write(path, SR, q.T if q.shape[0] > 1 else q[0])
        total += path.stat().st_size

        peak = dbfs(np.max(np.abs(q.astype(float))))
        rms = dbfs(np.sqrt(np.mean(q.astype(float) ** 2)))
        if spec.loop:
            ratio = seam_check(q)
            ok = ratio < 1.2
            check = f"seam {ratio:4.2f} {'ok' if ok else 'FAIL'}"
        else:
            edge = dbfs(max(abs(int(q[c, i])) for c in range(q.shape[0]) for i in (0, -1)) + 1e-9)
            ok = edge < -60
            check = f"edges {'ok' if ok else 'FAIL'}"
        ok = ok and clipped == 0 and abs(peak - spec.target_db) < 0.5
        if not ok:
            failed.append(spec.name)
        dur = q.shape[1] / SR
        print(f"{spec.name:34} {q.shape[0]:>2} {dur:6.2f} {'yes' if spec.loop else 'no':>4} "
              f"{peak:7.2f} {rms:7.2f} {clipped:4d} {check:>14}  {time.time() - t0:.1f}s")
        rows.append((spec, q.shape[0], dur, peak))

    print(f"\n{len(specs)} files, {total / 1e6:.1f} MB -> {args.out}")
    if not args.only and not args.no_manifest:
        write_manifest(rows, total)
        print(f"manifest -> {MANIFEST.relative_to(ROOT)}")
        page = write_audition_page(rows, args.out)
        print(f"audition page -> {page}")
    if failed:
        print("FAILED checks:", ", ".join(failed))
        return 1
    return 0


AUDITION_GROUPS = [
    ("The Choir", ("Choir",)),
    ("The Drowned", ("Water_", "Drowned", "Flooded")),
    ("The Familiar", ("Familiar",)),
    ("Endings", ("Ending_Doors",)),
    ("The Shear", ("Shear",)),
    ("Hollow Guests & Attendant", ("Hollow", "Attendant")),
    ("Hub", ("Elevator", "EvidenceBoard", "Register", "Key_Handover")),
    ("Expedition ambience", ("Amb_",)),
    ("Music & stingers", ("MUS_", "Evidence_Found", "Expedition_")),
    ("Ambience", ("Blizzard", "Wind_", "RoomTone", "Dread", "Clock")),
    ("Player", ("Footstep", "Heartbeat", "Player_", "Hide_", "Flashlight")),
    ("Doors & props", ("Door_", "Pickup", "Desk_Bell", "Light_", "Bottle", "Glass")),
    ("Room 312", ("Knock", "Wall_", "SecondExit", "MusicBox")),
    ("Stiltwalker", ("Creature",)),
    ("Stings & UI", ("Sting", "UI_", "Typewriter")),
]


def write_audition_page(rows, out_dir):
    """Static listening page next to the WAVs (open it in a browser)."""
    import html
    groups = {g: [] for g, _ in AUDITION_GROUPS}
    groups["Other"] = []
    for spec, ch, dur, peak in rows:
        g = next((g for g, keys in AUDITION_GROUPS if any(k in spec.name for k in keys)), "Other")
        groups[g].append((spec, ch, dur))
    sections = []
    for g, items in groups.items():
        if not items:
            continue
        lis = "".join(
            f'<li><button data-src="{s.name}.wav" data-loop="{int(s.loop)}">▶</button>'
            f'<div><b>{html.escape(s.name)}</b> <span class="meta">{d:.1f} s · '
            f'{"stereo" if c == 2 else "mono"}{" · loop" if s.loop else ""}</span>'
            f'<p>{html.escape(s.use)}</p></div></li>'
            for s, c, d in items)
        sections.append(f"<h2>{g}</h2><ul>{lis}</ul>")
    page = f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>KAMRA Audition</title>
<style>
:root {{ --bg:#f4efe6; --fg:#2a2420; --muted:#7a6e63; --accent:#8a3b2a; --card:#fffaf2; --line:#e2d8c8; }}
@media (prefers-color-scheme: dark) {{ :root {{ --bg:#151210; --fg:#ece4d8; --muted:#9a8e80; --accent:#d9805f; --card:#1f1a17; --line:#332b25; }} }}
body {{ background:var(--bg); color:var(--fg); font:15px/1.45 system-ui, sans-serif; margin:0 auto; max-width:860px; padding:24px 16px 64px; }}
h1 {{ font-size:22px; margin:0 0 4px; }} h2 {{ font-size:16px; color:var(--accent); margin:28px 0 8px; }}
.intro {{ color:var(--muted); margin:0 0 8px; }}
ul {{ list-style:none; padding:0; margin:0; }}
li {{ display:flex; gap:12px; align-items:flex-start; background:var(--card); border:1px solid var(--line); border-radius:8px; padding:10px 12px; margin:6px 0; }}
button {{ flex:none; width:40px; height:40px; border-radius:50%; border:1px solid var(--line); background:var(--bg); color:var(--accent); font-size:16px; cursor:pointer; }}
button.playing {{ background:var(--accent); color:var(--card); }}
b {{ font-weight:600; word-break:break-word; }} .meta {{ color:var(--muted); font-size:13px; }}
p {{ margin:2px 0 0; color:var(--muted); font-size:13px; }}
</style></head><body>
<h1>KAMRA Audition</h1>
<p class="intro">Generated by <code>Tools/Audio/generate_audio.py</code>. Click to play. Loops repeat until stopped, so listen for clicks at the seam.
Use headphones and a moderate volume: one-shots peak at -3 dBFS, ambience at -12 dBFS.</p>
{''.join(sections)}
<script>
const audio = new Audio(); let current = null;
function stop() {{ audio.pause(); if (current) {{ current.classList.remove('playing'); current.textContent = '▶'; }} current = null; }}
audio.addEventListener('ended', stop);
document.querySelectorAll('button[data-src]').forEach(b => b.addEventListener('click', () => {{
  const same = current === b; stop(); if (same) return;
  audio.src = b.dataset.src; audio.loop = b.dataset.loop === '1'; audio.currentTime = 0;
  audio.play(); current = b; b.classList.add('playing'); b.textContent = '■';
}}));
</script></body></html>
"""
    path = Path(out_dir) / "audition.html"
    path.write_text(page, encoding="utf-8")
    return path


def write_manifest(rows, total_bytes):
    lines = [
        "# Audio manifest — procedural sound set",
        "",
        "Generated by `Tools/Audio/generate_audio.py`. **Do not edit by hand**: the table is rewritten "
        "on every full run.",
        "",
        "Regenerate (from the repository root):",
        "",
        "```powershell",
        "uv run --with numpy --with scipy Tools/Audio/generate_audio.py",
        "```",
        "",
        "Output: `SourceAssets/Generated/Audio/`, 48 kHz, 16-bit PCM WAV (TPDF dither). Mono for point "
        "sources, stereo for ambience beds and the 2D scare sting. Deterministic: each file is seeded "
        "from the CRC32 of its name, so a rerun with the same NumPy/SciPy gives the same audio.",
        "",
        "Levels: one-shots peak at -3 dBFS, ambience/drone loops at -12 dBFS, UI hover -9 dBFS and UI "
        "confirm -6 dBFS (deliberately quieter). Loops are seamless (crossfaded tail-to-head or exactly "
        "periodic) and the seam is checked for clicks on every run; set **Looping** on the imported "
        "SoundWave.",
        "",
        "Licence for every row: **original, generated** — synthesised from scratch by the script above "
        "for KAMRA (no samples, no third-party audio, no AI generation services, no soundalikes). "
        "Owned by the project; no attribution required.",
        "",
        f"Total size: {total_bytes / 1e6:.1f} MB across {len(rows)} files.",
        "",
        "| File | Ch | Duration (s) | Loop | Peak (dBFS) | Intended use | Generator | Licence |",
        "|---|---|---|---|---|---|---|---|",
    ]
    for spec, ch, dur, peak in rows:
        lines.append(f"| `{spec.name}.wav` | {'stereo' if ch == 2 else 'mono'} | {dur:.2f} | "
                     f"{'yes' if spec.loop else 'no'} | {peak:.1f} | {spec.use} | {spec.generator} | "
                     f"original, generated |")
    lines += [
        "",
        "## Notes for import (Milestone 4)",
        "",
        "- Import through the editor into `Content/Audio/...`; keep the WAVs here as the source of truth.",
        "- Footstep, knock and creature-step variants are meant for a random container (MetaSound or "
        "Sound Cue) with small pitch (±3%) and volume (±2 dB) randomisation.",
        "- `SFX_Dread_Bed_Loop` is a layer for the horror director to fade in/out, not a constant bed.",
        "- `SFX_Wall_Scratch_Loop` should be a spatialised point source on the Room 312 wall with a "
        "short attenuation radius.",
        "",
    ]
    MANIFEST.parent.mkdir(parents=True, exist_ok=True)
    MANIFEST.write_text("\n".join(lines), encoding="utf-8")


if __name__ == "__main__":
    sys.exit(main())
