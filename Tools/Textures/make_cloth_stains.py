"""KAMRA - stains for the figures' clothes: blood, old blood, grime and tears (Robin: "add blood and tears").

    uv run --with numpy --with pillow --with scipy Tools/Textures/make_cloth_stains.py

Writes SourceAssets/Generated/Textures (masks, one per channel; the garment material colours them):
  T_Stain_Graphic_01..03.png  1024 single prints for the garment's PrintGraphic slot
      R = fresh blood: a spray or a pour down the front, with runs
      G = old blood: a dried brown smear
      B = tears: ragged dark holes and frayed rips
  T_Stain_Tile_01..02.png     1024 tileable for the Print1 / Print2 slots
      R = blood specks, G = grime and mud blotches, B = small rips
All procedural and original.
"""
import math
import os

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures')
N = 1024


def noise(rng, scale, size=N, wrap=False):
    n = rng.normal(0, 1, (size, size))
    n = ndimage.gaussian_filter(n, scale, mode='wrap' if wrap else 'reflect')
    return (n - n.mean()) / (n.std() + 1e-6)


def blob(rng, cx, cy, r, rough, y, x):
    th = np.arctan2(y - cy, x - cx)
    wob = sum(rng.uniform(0.05, 0.2) * np.sin(k * th + rng.uniform(0, 6.28)) for k in range(2, 8))
    return np.hypot(x - cx, y - cy) < r * (1 + wob * rough)


def runs(rng, mask, count, y, x):
    """Drips running down (+y) from the lower edge of a stain."""
    out = mask.copy()
    ys, xs = np.nonzero(mask)
    if len(xs) == 0:
        return out
    for _ in range(count):
        i = rng.integers(0, len(xs))
        x0, y0 = xs[i], ys[i]
        length = rng.uniform(60, 260)
        w = rng.uniform(3, 9)
        wig = rng.uniform(-0.15, 0.15)
        t = np.clip((y - y0) / length, 0, 1)
        line = (y >= y0) & (y < y0 + length) & (np.abs(x - (x0 + wig * (y - y0))) < w * (1 - 0.6 * t))
        out |= line
        out |= np.hypot(x - (x0 + wig * length), y - (y0 + length)) < w * 1.3   # the bead at the end
    return out


def tears(rng, count, y, x, size=N):
    """Ragged holes and slit rips."""
    m = np.zeros((size, size), bool)
    for _ in range(count):
        cx, cy = rng.uniform(0.1, 0.9) * size, rng.uniform(0.1, 0.9) * size
        if rng.random() < 0.5:
            m |= blob(rng, cx, cy, rng.uniform(12, 40), 1.6, y, x)
        else:
            a = rng.uniform(0, math.pi)
            L = rng.uniform(40, 140)
            u = (x - cx) * math.cos(a) + (y - cy) * math.sin(a)
            v = -(x - cx) * math.sin(a) + (y - cy) * math.cos(a)
            m |= (np.abs(u) < L) & (np.abs(v) < 3 + 6 * (1 - np.abs(u) / L) + rng.uniform(0, 2))
    edge = ndimage.binary_dilation(m, iterations=4) & ~m      # frayed edge, softer
    return m.astype(float) * 1.0 + edge * 0.45 * (np.random.default_rng(1).random(m.shape) > 0.4)


def save(name, r, g, b):
    img = np.stack([np.clip(c, 0, 1) for c in (r, g, b)], -1)
    Image.fromarray((img * 255).astype(np.uint8), 'RGB').save(os.path.join(OUT, name + '.png'))
    print(name)


def graphic(idx, rng):
    y, x = np.mgrid[0:N, 0:N].astype(float)
    # fresh blood: a big irregular stain somewhere on the chest/front, with spray and runs
    cx, cy = rng.uniform(0.35, 0.65) * N, rng.uniform(0.25, 0.5) * N
    fresh = blob(rng, cx, cy, rng.uniform(90, 170), 1.2, y, x)
    for _ in range(rng.integers(40, 90)):                      # spray
        a = rng.uniform(0, 2 * math.pi)
        d = rng.uniform(80, 360)
        fresh |= np.hypot(x - (cx + math.cos(a) * d), y - (cy + math.sin(a) * d * 0.8)) < rng.uniform(2, 9)
    fresh = runs(rng, fresh, rng.integers(6, 14), y, x)
    fresh = ndimage.gaussian_filter(fresh.astype(float), 1.2) * (0.85 + 0.15 * noise(rng, 6))
    # old blood: a wide brown smear lower down
    ox, oy = rng.uniform(0.2, 0.8) * N, rng.uniform(0.55, 0.85) * N
    old = blob(rng, ox, oy, rng.uniform(120, 220), 1.5, y, x).astype(float)
    old = ndimage.gaussian_filter(old, 10) * np.clip(0.6 + 0.4 * noise(rng, 18), 0, 1)
    rip = tears(rng, rng.integers(4, 9), y, x)
    save(f'T_Stain_Graphic_{idx:02d}', fresh, old, rip)


def tile(idx, rng):
    y, x = np.mgrid[0:N, 0:N].astype(float)
    specks = np.zeros((N, N), bool)
    for _ in range(260):
        cx, cy = rng.uniform(0, N), rng.uniform(0, N)
        r = rng.uniform(1.5, 7) if rng.random() < 0.9 else rng.uniform(10, 22)
        for ox in (-N, 0, N):                                   # wrap so it tiles
            for oy in (-N, 0, N):
                specks |= np.hypot(x - cx - ox, y - cy - oy) < r
    specks = ndimage.gaussian_filter(specks.astype(float), 0.8)
    grime = np.clip(noise(rng, 40, wrap=True) * 0.6 + noise(rng, 8, wrap=True) * 0.25 - 0.2, 0, 1)
    rip = tears(rng, 6, y, x)
    save(f'T_Stain_Tile_{idx:02d}', specks, grime, rip)


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    rng = np.random.default_rng(1955)
    for k in range(1, 4):
        graphic(k, rng)
    for k in range(1, 3):
        tile(k, rng)
