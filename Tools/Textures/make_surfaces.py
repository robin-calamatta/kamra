"""KAMRA - procedural surface detail (original, generated; no source images, no AI).

    uv run --with numpy Tools/Textures/make_surfaces.py

For each surface family, two tileable 1K textures:
    T_D_<Family>_1K.png  detail albedo: mostly light grey, multiplied by each material's colour (so one texture serves
                         every wood, every paint...). Variation: grain, stains, weave, veins, grout, scratches.
    T_N_<Family>_1K.png  tangent-space normal map from the same height field.
Everything is built from FFT-filtered noise, so every texture tiles exactly.
"""
import os, struct, zlib
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures')
N = 1024


def write_png(path, rgb):
    rgb = np.clip(rgb, 0, 255).astype(np.uint8)
    h, w, _ = rgb.shape
    raw = b''.join(b'\x00' + rgb[y].tobytes() for y in range(h))

    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def noise(rng, beta=2.0, lo=1, hi=None, aniso=(1.0, 1.0)):
    """Tileable fractal noise in [-1, 1]: white noise shaped by 1/f^beta between frequencies lo..hi (cycles per tile)."""
    fy = np.fft.fftfreq(N)[:, None] * N
    fx = np.fft.rfftfreq(N)[None, :] * N
    f = np.sqrt((fx * aniso[0]) ** 2 + (fy * aniso[1]) ** 2)
    amp = np.where((f >= lo) & ((hi is None) | (f <= (hi or 1e9))), 1.0 / np.maximum(f, 1e-6) ** (beta / 2), 0.0)
    spec = (rng.standard_normal(amp.shape) + 1j * rng.standard_normal(amp.shape)) * amp
    x = np.fft.irfft2(spec, s=(N, N))
    x -= x.mean()
    return x / (np.abs(x).max() + 1e-9)


def normal_from(h, strength):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    nz = 1.0 / np.sqrt(gx * gx + gy * gy + 1.0)
    n = np.stack([-gx * nz, gy * nz, nz], -1)
    return (n * 0.5 + 0.5) * 255


def save(name, albedo, height, strength):
    a = np.clip(albedo, 0, 1)
    write_png(os.path.join(OUT, 'T_D_%s_1K.png' % name), np.stack([a, a, a], -1) ** (1 / 2.2) * 255 if a.ndim == 2 else a ** (1 / 2.2) * 255)
    write_png(os.path.join(OUT, 'T_N_%s_1K.png' % name), normal_from(height, strength))
    print(name, 'albedo %.2f..%.2f' % (a.min(), a.max()))


def grid(n):
    y, x = np.mgrid[0:N, 0:N] / N
    return x, y


def wood(rng):
    x, y = grid(N)
    warp = noise(rng, 3.0, 1, 12) * 0.08
    rings = np.sin((y + warp + 0.02 * noise(rng, 2.5, 2, 30, (0.2, 1))) * 2 * np.pi * 26)
    grain = noise(rng, 1.2, 20, 400, (0.08, 1.0))            # long fibres along X
    late = np.clip(rings * 0.5 + 0.5, 0, 1) ** 3
    alb = 0.78 + 0.14 * grain - 0.22 * late + 0.05 * noise(rng, 2, 1, 8)
    h = -0.6 * late + 0.25 * grain
    return alb, h


def plaster(rng):
    mott = noise(rng, 2.6, 1, 40)
    speck = noise(rng, 0.8, 120, 500)
    stains = np.clip(noise(rng, 3.2, 1, 10), 0.35, 1) - 0.35
    drips = np.clip(noise(rng, 2.0, 2, 60, (1.0, 0.06)), 0.55, 1) - 0.55   # vertical runs
    alb = 0.86 + 0.06 * mott + 0.03 * speck - 0.45 * stains - 0.35 * drips
    h = 0.5 * speck + 0.4 * noise(rng, 1.8, 8, 200)
    return alb, h


def paint(rng):
    alb, h = plaster(rng)
    cracks = np.abs(noise(rng, 2.2, 4, 80))
    crack = np.clip(0.03 - cracks, 0, 0.03) / 0.03
    return alb - 0.35 * crack, h * 0.6 - 0.8 * crack


def fabric(rng):
    x, y = grid(N)
    k = 2 * np.pi * 128
    warp = np.sin(x * k) * 0.5 + 0.5
    weft = np.sin(y * k) * 0.5 + 0.5
    weave = np.where((np.floor(x * 128) + np.floor(y * 128)) % 2 == 0, warp, weft)
    fuzz = noise(rng, 1.0, 60, 500)
    alb = 0.8 + 0.12 * weave + 0.06 * fuzz + 0.06 * noise(rng, 2.5, 1, 12) - 0.15 * (np.clip(noise(rng, 3, 1, 8), 0.5, 1) - 0.5)
    return alb, 0.8 * weave + 0.3 * fuzz


def carpet(rng):
    fib = noise(rng, 0.6, 150, 512)
    wear = noise(rng, 2.8, 1, 10)
    alb = 0.78 + 0.12 * fib + 0.12 * wear
    return alb, 0.9 * fib


def stone(rng):
    pts = rng.random((60, 2))
    y, x = np.mgrid[0:N, 0:N] / N
    d1 = np.full((N, N), 9.0); d2 = np.full((N, N), 9.0)
    for px, py in pts:
        dx = np.abs(x - px); dx = np.minimum(dx, 1 - dx)
        dy = np.abs(y - py); dy = np.minimum(dy, 1 - dy)
        d = np.sqrt(dx * dx + dy * dy)
        d2 = np.where(d < d1, d1, np.minimum(d2, d)); d1 = np.minimum(d1, d)
    edge = np.clip((d2 - d1) * 40, 0, 1)
    n = noise(rng, 1.6, 4, 300)
    alb = 0.62 + 0.25 * edge + 0.12 * n + 0.08 * noise(rng, 2.5, 1, 10)
    return alb, 0.8 * edge + 0.5 * n


def marble(rng):
    x, y = grid(N)
    t = noise(rng, 2.4, 1, 30)
    veins = np.abs(np.sin((x * 3 + y * 2 + t * 1.6) * np.pi * 2))
    vein = np.clip(0.12 - veins, 0, 0.12) / 0.12
    alb = 0.9 - 0.4 * vein + 0.04 * noise(rng, 2, 2, 60)
    return alb, -0.15 * vein + 0.05 * noise(rng, 1, 50, 300)


def tile(rng):
    x, y = grid(N)
    t = 8
    gx = np.abs((x * t) % 1 - 0.5); gy = np.abs((y * t) % 1 - 0.5)
    grout = np.clip((np.maximum(gx, gy) - 0.47) / 0.03, 0, 1)
    per = noise(rng, 2.0, 6, 40)
    cid = (np.floor(x * t) * 13 + np.floor(y * t) * 7) % 5 / 5.0
    dirt = np.clip(noise(rng, 2.6, 1, 16), 0.3, 1) - 0.3
    alb = 0.9 - 0.45 * grout + 0.05 * (cid - 0.5) + 0.03 * per - 0.3 * dirt * (0.4 + grout)
    return alb, -1.0 * grout + 0.05 * per


def metal(rng):
    brush = noise(rng, 0.8, 30, 500, (0.03, 1.0))
    scr = np.zeros((N, N))
    for _ in range(140):
        x0, y0 = rng.random(2) * N; a = rng.uniform(0, np.pi); L = rng.uniform(20, 160)
        for t in np.linspace(0, 1, int(L)):
            xi = int(x0 + np.cos(a) * L * t) % N; yi = int(y0 + np.sin(a) * L * t) % N
            scr[yi, xi] = 1
    alb = 0.82 + 0.08 * brush + 0.15 * scr - 0.2 * (np.clip(noise(rng, 3, 1, 10), 0.4, 1) - 0.4)
    return alb, 0.3 * brush - 0.6 * scr


def leather(rng):
    a, h = stone(rng)
    wr = noise(rng, 1.5, 20, 200)
    return 0.8 + 0.1 * (a - a.mean()) + 0.06 * wr, 0.6 * h + 0.4 * wr


def skin(rng):
    pores = np.clip(noise(rng, 0.5, 200, 512), 0.6, 1) - 0.6
    blot = noise(rng, 2.8, 1, 14)
    alb = 0.9 + 0.05 * blot - 0.25 * pores
    return alb, -0.8 * pores + 0.15 * noise(rng, 1.5, 20, 150)


def paper(rng):
    fib = noise(rng, 1.0, 40, 400, (0.4, 1.0))
    alb = 0.88 + 0.06 * fib - 0.25 * (np.clip(noise(rng, 3, 1, 8), 0.4, 1) - 0.4)
    return alb, 0.3 * fib


def snow(rng):
    soft = noise(rng, 2.6, 1, 60)
    sparkle = (noise(rng, 0.2, 300, 512) > 0.85) * 0.1
    return 0.92 + 0.05 * soft + sparkle, 0.6 * soft


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    for i, (name, fn, k) in enumerate([('Wood', wood, 6), ('Plaster', plaster, 4), ('Paint', paint, 4), ('Fabric', fabric, 3),
                                       ('Carpet', carpet, 5), ('Stone', stone, 8), ('Marble', marble, 2), ('Tile', tile, 10),
                                       ('Metal', metal, 3), ('Leather', leather, 5), ('Skin', skin, 3), ('Paper', paper, 2),
                                       ('Snow', snow, 4)]):
        rng = np.random.default_rng(1955 + i * 31)
        a, h = fn(rng)
        save(name, a, h, k)
