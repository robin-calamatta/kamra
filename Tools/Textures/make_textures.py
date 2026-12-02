"""KAMRA - procedural textures (original, generated; no source images).

    uv run --with numpy Tools/Textures/make_textures.py

T_Hedge_Leaves_1K: clipped yew/privet hedge face - thousands of small overlapping leaves, dark gaps, frost on the tips.
Tileable (all features wrap around the edges).
"""
import os, struct, zlib
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures')


def write_png(path, rgb):
    h, w, _ = rgb.shape
    raw = b''.join(b'\x00' + rgb[y].astype(np.uint8).tobytes() for y in range(h))
    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
    open(path, 'wb').write(png)


def hedge(n=1024, seed=1955):
    rng = np.random.default_rng(seed)
    depth = np.full((n, n), -1.0)
    col = np.zeros((n, n, 3))
    base = np.zeros((n, n, 3)) + np.array([0.02, 0.035, 0.02])  # the dark inside of the hedge
    col[:] = base
    yy, xx = np.mgrid[-14:15, -14:15]
    for _ in range(26000):
        cx, cy = rng.integers(0, n, 2)
        L = rng.uniform(6, 13); W = L * rng.uniform(0.35, 0.55)
        a = rng.uniform(0, np.pi)
        ca, sa = np.cos(a), np.sin(a)
        u = (xx * ca + yy * sa) / L
        v = (-xx * sa + yy * ca) / W
        m = (u * u + v * v) <= 1.0
        d = rng.uniform(0, 1)
        shade = 0.55 + 0.45 * (1 - (u * u + v * v)) * d + 0.15 * u  # rounded leaf, lit from one edge
        g = rng.uniform(0.75, 1.15)
        leaf = np.stack([0.07 * g, 0.16 * g, 0.07 * g], -1)
        frost = rng.random() < 0.12
        ys = (cy + yy) % n; xs = (cx + xx) % n
        cur = depth[ys, xs]
        put = m & (d > cur)
        c = leaf[None, None, :] * shade[..., None]
        if frost:
            c = c * 0.6 + np.array([0.55, 0.6, 0.62]) * 0.4 * (u[..., None] > 0.4)
        depth[ys[put], xs[put]] = d
        col[ys[put], xs[put]] = c[put]
    col *= (0.6 + 0.4 * np.clip(depth, 0, 1))[..., None]  # deeper leaves sit in shadow
    return np.clip(col ** (1 / 2.2) * 255, 0, 255)


def gravel(n=1024, seed=1976):
    rng = np.random.default_rng(seed)
    img = np.zeros((n, n)) + 0.18
    yy, xx = np.mgrid[-6:7, -6:7]
    for _ in range(60000):
        cx, cy = rng.integers(0, n, 2); r = rng.uniform(2, 6)
        m = xx * xx + yy * yy <= r * r
        ys = (cy + yy) % n; xs = (cx + xx) % n
        img[ys[m], xs[m]] = rng.uniform(0.2, 0.5) * (1 - 0.4 * (yy[m] + xx[m]) / (2 * r))
    rgb = np.stack([img, img * 0.97, img * 0.93], -1)
    return np.clip(rgb ** (1 / 2.2) * 255, 0, 255)


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    write_png(os.path.join(OUT, 'T_Hedge_Leaves_1K.png'), hedge())
    write_png(os.path.join(OUT, 'T_Gravel_1K.png'), gravel())
    print('ok')
