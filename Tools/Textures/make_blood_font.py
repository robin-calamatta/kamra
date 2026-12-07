"""KAMRA - the blood alphabet: an original, hand-painted-looking font written in blood (generated; no font files used).

    uv run --with numpy Tools/Textures/make_blood_font.py

Writes SourceAssets/Generated/Textures/T_BloodFont_2K.png: an 8 x 8 atlas of 256 px cells, in the order of CHARS.
RGB = the blood (darker where thin, brighter and redder where it pooled), A = coverage (the opacity mask).
Each letter is a set of finger-painted strokes (single-line skeletons below) drawn with an uneven brush, then it drips:
runs fall from the low points of the strokes and gather into drops; a little spatter around.
"""
import os, struct, zlib
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures', 'T_BloodFont_2K.png')
CHARS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789'.,-?!:"
CELL, COLS = 256, 8

# Skeletons in a unit box (x right, y up). Letters sit between y=0.12 and y=0.92, leaving room for drips below.
B, T, M = 0.12, 0.92, 0.52
G = {
    'A': [[(0.1, B), (0.5, T), (0.9, B)], [(0.27, 0.42), (0.73, 0.42)]],
    'B': [[(0.18, B), (0.18, T), (0.62, T), (0.78, 0.82), (0.62, M), (0.18, M)], [(0.62, M), (0.84, 0.4), (0.84, 0.24), (0.66, B), (0.18, B)]],
    'C': [[(0.84, 0.82), (0.62, T), (0.32, 0.88), (0.14, 0.62), (0.14, 0.4), (0.32, 0.16), (0.62, B), (0.84, 0.22)]],
    'D': [[(0.18, B), (0.18, T), (0.55, T), (0.82, 0.72), (0.84, 0.36), (0.58, B), (0.18, B)]],
    'E': [[(0.82, T), (0.18, T), (0.18, B), (0.82, B)], [(0.18, M), (0.66, M)]],
    'F': [[(0.82, T), (0.18, T), (0.18, B)], [(0.18, M), (0.64, M)]],
    'G': [[(0.84, 0.82), (0.6, T), (0.3, 0.86), (0.14, 0.6), (0.16, 0.34), (0.38, B), (0.68, 0.16), (0.84, 0.32), (0.84, 0.46), (0.54, 0.46)]],
    'H': [[(0.18, B), (0.18, T)], [(0.82, B), (0.82, T)], [(0.18, M), (0.82, M)]],
    'I': [[(0.5, B), (0.5, T)], [(0.3, T), (0.7, T)], [(0.3, B), (0.7, B)]],
    'J': [[(0.78, T), (0.78, 0.3), (0.6, B), (0.34, B), (0.2, 0.28)]],
    'K': [[(0.18, B), (0.18, T)], [(0.82, T), (0.2, 0.46)], [(0.36, 0.56), (0.84, B)]],
    'L': [[(0.2, T), (0.2, B), (0.82, B)]],
    'M': [[(0.12, B), (0.16, T), (0.5, 0.42), (0.84, T), (0.88, B)]],
    'N': [[(0.18, B), (0.18, T), (0.82, B), (0.82, T)]],
    'O': [[(0.5, T), (0.2, 0.8), (0.12, M), (0.2, 0.24), (0.5, B), (0.8, 0.24), (0.88, M), (0.8, 0.8), (0.5, T)]],
    'P': [[(0.2, B), (0.2, T), (0.64, T), (0.82, 0.8), (0.82, 0.62), (0.64, 0.5), (0.2, 0.5)]],
    'Q': [[(0.5, T), (0.2, 0.8), (0.12, M), (0.2, 0.24), (0.5, B), (0.8, 0.24), (0.88, M), (0.8, 0.8), (0.5, T)], [(0.56, 0.3), (0.9, 0.04)]],
    'R': [[(0.2, B), (0.2, T), (0.64, T), (0.82, 0.8), (0.82, 0.62), (0.64, 0.5), (0.2, 0.5)], [(0.5, 0.5), (0.86, B)]],
    'S': [[(0.82, 0.8), (0.6, T), (0.32, 0.88), (0.18, 0.72), (0.3, 0.56), (0.7, 0.46), (0.84, 0.3), (0.7, 0.14), (0.4, B), (0.16, 0.22)]],
    'T': [[(0.1, T), (0.9, T)], [(0.5, T), (0.5, B)]],
    'U': [[(0.18, T), (0.18, 0.3), (0.34, B), (0.66, B), (0.82, 0.3), (0.82, T)]],
    'V': [[(0.1, T), (0.5, B), (0.9, T)]],
    'W': [[(0.06, T), (0.26, B), (0.5, 0.62), (0.74, B), (0.94, T)]],
    'X': [[(0.14, T), (0.86, B)], [(0.86, T), (0.14, B)]],
    'Y': [[(0.12, T), (0.5, M)], [(0.88, T), (0.5, M), (0.5, B)]],
    'Z': [[(0.16, T), (0.84, T), (0.16, B), (0.84, B)]],
    '0': [[(0.5, T), (0.22, 0.8), (0.16, M), (0.22, 0.24), (0.5, B), (0.78, 0.24), (0.84, M), (0.78, 0.8), (0.5, T)], [(0.7, 0.78), (0.3, 0.26)]],
    '1': [[(0.28, 0.76), (0.54, T), (0.54, B)], [(0.3, B), (0.76, B)]],
    '2': [[(0.18, 0.78), (0.4, T), (0.66, T), (0.82, 0.76), (0.78, 0.56), (0.18, B), (0.84, B)]],
    '3': [[(0.18, 0.84), (0.44, T), (0.72, 0.86), (0.74, 0.64), (0.44, M)], [(0.44, M), (0.8, 0.38), (0.74, 0.18), (0.44, B), (0.16, 0.2)]],
    '4': [[(0.66, B), (0.66, T), (0.14, 0.34), (0.86, 0.34)]],
    '5': [[(0.8, T), (0.24, T), (0.2, 0.56), (0.56, 0.6), (0.8, 0.42), (0.76, 0.2), (0.48, B), (0.18, 0.2)]],
    '6': [[(0.76, 0.86), (0.5, T), (0.24, 0.72), (0.18, 0.36), (0.36, B), (0.66, B), (0.82, 0.3), (0.7, 0.54), (0.4, 0.56), (0.2, 0.4)]],
    '7': [[(0.16, T), (0.84, T), (0.4, B)], [(0.32, M), (0.7, M)]],
    '8': [[(0.5, M), (0.24, 0.7), (0.32, 0.88), (0.5, T), (0.68, 0.88), (0.76, 0.7), (0.5, M), (0.2, 0.36), (0.3, 0.16), (0.5, B), (0.7, 0.16), (0.8, 0.36), (0.5, M)]],
    '9': [[(0.8, 0.6), (0.6, 0.48), (0.32, 0.5), (0.2, 0.7), (0.34, 0.88), (0.6, T), (0.8, 0.76), (0.78, 0.34), (0.6, B), (0.3, B)]],
    "'": [[(0.5, T), (0.46, 0.72)]],
    '.': [[(0.48, 0.16), (0.52, 0.14)]],
    ',': [[(0.52, 0.2), (0.44, 0.02)]],
    '-': [[(0.24, M), (0.76, M)]],
    '?': [[(0.2, 0.76), (0.4, T), (0.68, T), (0.8, 0.74), (0.5, 0.5), (0.5, 0.32)], [(0.48, 0.15), (0.52, 0.13)]],
    '!': [[(0.5, T), (0.5, 0.34)], [(0.48, 0.15), (0.52, 0.13)]],
    ':': [[(0.48, 0.66), (0.52, 0.64)], [(0.48, 0.18), (0.52, 0.16)]],
}


def write_png(path, rgb):
    rgb = np.clip(rgb, 0, 255).astype(np.uint8)
    h, w, ch = rgb.shape  # the channel count decides the PNG colour type (RGBA = 6, RGB = 2)
    raw = b''.join(b'\x00' + rgb[y].tobytes() for y in range(h))

    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6 if ch == 4 else 2, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def stamp(cov, wet, x, y, r, w=1.0):
    """A soft round dab of blood at pixel (x, y), radius r."""
    n = cov.shape[0]
    x0, x1 = int(max(0, x - r - 2)), int(min(n, x + r + 3))
    y0, y1 = int(max(0, y - r - 2)), int(min(n, y + r + 3))
    if x0 >= x1 or y0 >= y1:
        return
    yy, xx = np.mgrid[y0:y1, x0:x1]
    d = np.sqrt((xx - x) ** 2 + (yy - y) ** 2)
    a = np.clip((r + 1.0 - d) / 2.0, 0, 1) * w
    cov[y0:y1, x0:x1] = np.maximum(cov[y0:y1, x0:x1], a)
    wet[y0:y1, x0:x1] = np.maximum(wet[y0:y1, x0:x1], a * np.clip(1 - d / (r + 1e-3), 0, 1) ** 2)


def glyph(ch, rng):
    S = CELL
    cov = np.zeros((S, S)); wet = np.zeros((S, S))
    px = lambda p: (p[0] * S * 0.78 + S * 0.11, (1 - p[1]) * S * 0.8 + S * 0.02)
    lows = []
    for stroke in G[ch]:
        pts = [px(p) for p in stroke]
        r0 = rng.uniform(9.0, 12.5)
        for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
            L = max(1, int(np.hypot(bx - ax, by - ay) / 1.5))
            for i in range(L + 1):
                t = i / L
                x = ax + (bx - ax) * t + rng.normal(0, 0.6)
                y = ay + (by - ay) * t + rng.normal(0, 0.6)
                r = r0 * (0.75 + 0.35 * np.sin(t * 3.1 + rng.uniform(0, 6))) * rng.uniform(0.9, 1.1)
                stamp(cov, wet, x, y, r)
                if rng.random() < 0.015:   # the finger lifts, leaves a blob
                    stamp(cov, wet, x + rng.normal(0, 3), y + rng.normal(0, 3), r * 1.35)
            if abs(by - ay) < 0.3 * abs(bx - ax) + 1:  # horizontal strokes drip along their length
                for _ in range(rng.integers(0, 3)):
                    t = rng.uniform(0.15, 0.85)
                    lows.append((ax + (bx - ax) * t, ay + (by - ay) * t + r0 * 0.6))
        # the lowest point of the stroke drips
        lx, ly = max(pts, key=lambda q: q[1])
        lows.append((lx, ly + r0 * 0.6))
    # runs: thin, tapering, ending in a drop
    for x, y in lows:
        if rng.random() < 0.25:
            continue
        L = rng.uniform(12, 52)
        w = rng.uniform(3.5, 6.5)
        for i in range(int(L)):
            t = i / L
            stamp(cov, wet, x + rng.normal(0, 0.25) + np.sin(t * 2) * 1.5, y + i, w * (1 - 0.55 * t))
        stamp(cov, wet, x + np.sin(2) * 1.5, y + L + 2, w * 0.95)
    # spatter
    for _ in range(rng.integers(3, 9)):
        stamp(cov, wet, rng.uniform(10, S - 10), rng.uniform(10, S - 30), rng.uniform(1.0, 3.0), rng.uniform(0.6, 1.0))
    return cov, wet


if __name__ == '__main__':
    rng = np.random.default_rng(1955)
    rows = int(np.ceil(len(CHARS) / COLS))
    atlas = np.zeros((COLS * CELL, COLS * CELL, 4))
    for i, ch in enumerate(CHARS):
        c, w = glyph(ch, rng)
        r, k = divmod(i, COLS)
        cell = atlas[r * CELL:(r + 1) * CELL, k * CELL:(k + 1) * CELL]
        cell[..., 0] = (70 + 120 * w) * np.minimum(1, c * 1.5)   # dried edges dark, pooled middles wet and red
        cell[..., 1] = (4 + 14 * w) * np.minimum(1, c * 1.5)
        cell[..., 2] = (6 + 10 * w) * np.minimum(1, c * 1.5)
        cell[..., 3] = c * 255
    write_png(OUT, atlas)
    print('wrote', OUT, len(CHARS), 'glyphs')
