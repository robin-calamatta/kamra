"""KAMRA - noir loading screens (Robin: chalk outlines only here, black and white, coloured blood while you wait).

    uv run --with numpy --with pillow --with scipy Tools/Textures/make_loading_noir.py [--splats-only]

Writes SourceAssets/Generated/Textures:
  T_Loading_01..12.png   1920x1080 black-and-white police plates of the Bellwether: hard noir grade (crushed blacks,
                         venetian-blind light, grain, vignette, halation) with a typed case label. Plates 1-5 are graded
                         in-game renders of the old chalk scenes (HUD cropped away); 6-12 are drawn top-down crime-scene
                         plates (parquet, chalk outline, evidence tents, what was dropped).
  T_BloodSplat_01..06.png 1024x1024 RGBA red splatters; the loading screen throws them across the plate while it loads.
All procedural and original. No third-party images.
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy import ndimage

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures')
SHOTS = os.path.join(ROOT, 'Saved', 'Screenshots', 'R21', 'Hotel')
RENDERS = ['59_Chalk_2', '60_Chalk_3']
W, H = 1920, 1080


def font(size):
    for name in ('courbd.ttf', 'cour.ttf', 'Courier New Bold.ttf'):
        try:
            return ImageFont.truetype(name, size)
        except Exception:
            pass
    return ImageFont.load_default()


# ---------------------------------------------------------------- the grade

def blinds(rng, h, w):
    """Light through a venetian blind falling across the scene: a soft slanted window of stripes with penumbra."""
    y, x = np.mgrid[0:h, 0:w].astype(float)
    ang = rng.uniform(-0.6, -0.2)
    u = x * math.cos(ang) + y * math.sin(ang)
    v = -x * math.sin(ang) + y * math.cos(ang)
    period = rng.uniform(52, 84) * (1 + 0.35 * (u / w))      # a little perspective: wider further along
    stripes = 0.5 + 0.5 * np.sin(2 * math.pi * v / period)
    stripes = ndimage.gaussian_filter(np.clip((stripes - 0.3) * 2.2, 0, 1), 2.5)
    cu, cv = rng.uniform(0.3, 0.7) * w, rng.uniform(0.3, 0.6) * h
    env = np.exp(-(((u - cu) / (w * 0.5)) ** 2 + ((v - cv) / (h * 0.42)) ** 2) * 1.6)
    env = ndimage.gaussian_filter(env, 20)
    return 0.22 + 1.0 * env * (0.45 + 0.55 * stripes)


def grade(a, rng, light=True):
    """Black-and-white noir: normalised, hard S-curve, crushed blacks, window light, halation, grain, vignette."""
    a = a / max(np.percentile(a, 99.5), 1e-3)
    a = np.clip(a, 0, 1)
    if light:
        a = a * blinds(rng, *a.shape)
    a = np.clip((a - 0.07) / 0.93, 0, 1)
    a = 1 / (1 + np.exp(-(a - 0.45) * 7.5))            # hard S-curve
    a = (a - a.min()) / max(a.max() - a.min(), 1e-3)
    glow = ndimage.gaussian_filter(np.clip(a - 0.75, 0, 1), 14) * 1.2
    a = np.clip(a + glow, 0, 1)
    h, w = a.shape
    y, x = np.mgrid[0:h, 0:w]
    vig = 1 - 0.85 * (((x - w / 2) / (w / 2)) ** 2 + ((y - h / 2) / (h / 2)) ** 2) ** 1.2
    a = np.clip(a * np.clip(vig, 0, 1), 0, 1)
    grain = ndimage.gaussian_filter(rng.normal(0, 1, (h, w)), 0.7) * 0.07
    a = np.clip(a + grain, 0, 1)
    for _ in range(25):                                  # a little dust, only where there is light to catch it
        cy, cx = rng.integers(0, h), rng.integers(0, w)
        a[cy:cy + 2, cx:cx + 2] = np.maximum(a[cy:cy + 2, cx:cx + 2], a[cy, cx] * 0.6 + rng.uniform(0.1, 0.3))
    for _ in range(4):                                   # film scratches
        xx = rng.integers(0, w)
        a[:, xx:xx + 1] = np.clip(a[:, xx:xx + 1] * 1.15 + 0.04, 0, 1)
    return a


def label(img, idx, title):
    """A typed evidence label, bottom left, and the plate number top right."""
    d = ImageDraw.Draw(img)
    f, s = font(30), font(22)
    x0, y0 = 70, H - 150
    d.rectangle((x0, y0, x0 + 640, y0 + 88), fill=(214, 210, 198))
    d.rectangle((x0 + 4, y0 + 4, x0 + 636, y0 + 84), outline=(40, 38, 34), width=2)
    d.text((x0 + 18, y0 + 12), 'BELLWETHER HOTEL  CASE 55-1214', fill=(20, 18, 16), font=f)
    d.text((x0 + 18, y0 + 50), f'EXHIBIT {idx:02d}  -  {title}', fill=(35, 32, 28), font=s)
    d.text((W - 190, 60), f'No. {idx:02d}', fill=(190, 188, 180), font=f)


def save(a, idx, title):
    img = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)).convert('RGB')
    label(img, idx, title)
    img.save(os.path.join(OUT, f'T_Loading_{idx:02d}.png'))
    print('plate', idx, title)


# ---------------------------------------------------------------- graded renders

def from_render(name, idx, title, rng):
    im = Image.open(os.path.join(SHOTS, name + '.png')).convert('L')
    w, h = im.size
    # The old renders have HUD text top and bottom: keep the middle band, at 16:9.
    top, bottom = int(h * 0.07), int(h * 0.9)
    cw = int((bottom - top) * 16 / 9)
    left = (w - cw) // 2
    im = im.crop((left, top, left + cw, bottom)).resize((W, H), Image.LANCZOS)
    save(grade(np.asarray(im).astype(float) / 255.0, rng), idx, title)


# ---------------------------------------------------------------- drawn plates

def body_outline(rng, cx, cy, s):
    """A sprawled figure as a closed outline (head, arms flung, legs bent), turned any way."""
    a = rng.uniform(0, 2 * math.pi)
    arm = rng.uniform(-0.3, 0.3)
    arm2 = rng.uniform(-0.35, 0.35)
    leg = rng.uniform(-0.15, 0.2)
    limbs = [((0, -0.5), (0, -0.5), 0.13),                                    # head
             ((0, -0.36), (0, -0.33), 0.06),                                  # neck
             ((-0.13, -0.28), (0.13, -0.28), 0.09), ((-0.11, -0.25), (-0.1, 0.22), 0.11), ((0.11, -0.25), (0.1, 0.22), 0.11),
             ((0, -0.2), (0, 0.2), 0.12),                                     # torso
             ((0.2, -0.27), (0.48, -0.42 + arm), 0.07), ((0.48, -0.42 + arm), (0.72, -0.62 + arm + arm2), 0.06),
             ((0.72, -0.62 + arm + arm2), (0.78, -0.68 + arm + arm2), 0.07),   # right arm, hand
             ((-0.2, -0.27), (-0.42, -0.02 - arm), 0.07), ((-0.42, -0.02 - arm), (-0.5, 0.26 - arm), 0.06),
             ((-0.5, 0.26 - arm), (-0.52, 0.33 - arm), 0.07),                  # left arm, hand
             ((0.08, 0.24), (0.2 + leg, 0.62), 0.09), ((0.2 + leg, 0.62), (0.3 + leg, 0.98), 0.075), ((0.3 + leg, 0.98), (0.38 + leg, 1.04), 0.06),
             ((-0.08, 0.24), (-0.3, 0.58), 0.09), ((-0.3, 0.58), (-0.24, 0.95), 0.075), ((-0.24, 0.95), (-0.3, 1.02), 0.06)]
    pts = []
    for (x0, y0), (x1, y1), r in limbs:
        for t in np.linspace(0, 1, 40):
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            for k in range(28):
                th = 2 * math.pi * k / 28
                pts.append((x + r * math.cos(th), y + r * math.sin(th)))
    # rasterise the union, take its edge: a clean outline whatever the pose
    m = np.zeros((700, 700), bool)
    for x, y in pts:
        xi, yi = int(350 + x * 250), int(330 + y * 250)
        if 0 <= xi < 700 and 0 <= yi < 700:
            m[yi, xi] = True
    m = ndimage.binary_dilation(ndimage.binary_closing(m, iterations=6), iterations=2)
    m = ndimage.binary_fill_holes(m)
    edge = m & ~ndimage.binary_erosion(m, iterations=2)
    ys, xs = np.nonzero(edge)
    xs, ys = (xs - 350) / 250.0, (ys - 330) / 250.0
    xr = xs * math.cos(a) - ys * math.sin(a)
    yr = xs * math.sin(a) + ys * math.cos(a)
    return cx + xr * s, cy + yr * s


def parquet(rng):
    """Dark herringbone-ish parquet: planks with grain, seen from above."""
    y, x = np.mgrid[0:H, 0:W].astype(float)
    pw, pl = 46.0, 230.0
    row = np.floor(y / pw)
    off = (row % 2) * pl * 0.5 + rng.uniform(0, pl)
    plank = np.floor((x + off) / pl)
    seed = (row * 7919 + plank * 104729) % 997
    tone = 0.35 + 0.25 * ((seed * 0.6180339) % 1.0)
    grain = ndimage.gaussian_filter(rng.normal(0, 1, (H // 2, W // 8)), (0.6, 3))
    grain = np.kron(grain, np.ones((2, 8)))[:H, :W]
    seams = (np.abs(((y % pw) - 1)) < 1.5) | (np.abs((((x + off) % pl) - 1)) < 1.5)
    a = tone + grain * 0.06
    a[seams] *= 0.35
    return a


def checker(rng):
    """Old kitchen / bathroom tiles, seen from above: black and white, grimy grout."""
    y, x = np.mgrid[0:H, 0:W].astype(float)
    t = 96.0
    a = np.where(((np.floor(x / t) + np.floor(y / t)) % 2) == 0, 0.78, 0.12)
    grout = (np.abs((x % t) - 1) < 2) | (np.abs((y % t) - 1) < 2)
    a[grout] = 0.3
    dirt = ndimage.gaussian_filter(rng.normal(0, 1, (H // 8, W // 8)), 2)
    dirt = np.kron(dirt, np.ones((8, 8)))[:H, :W]
    return np.clip(a * (0.85 + 0.25 * dirt), 0, 1)


def carpet(rng):
    """Hotel corridor carpet: a repeating damask-ish diamond pattern."""
    y, x = np.mgrid[0:H, 0:W].astype(float)
    p = 120.0
    u, v = (x + y) / p, (x - y) / p
    d = np.abs(np.sin(u * math.pi)) * np.abs(np.sin(v * math.pi))
    motif = np.clip((d - 0.55) * 4, 0, 1)
    nap = ndimage.gaussian_filter(rng.normal(0, 1, (H, W)), 1.2) * 0.05
    return 0.22 + 0.22 * motif + nap


def tent(d, x, y, n, s, f):
    d.polygon([(x - s, y + s * 0.5), (x + s, y + s * 0.5), (x + s * 0.8, y - s * 0.6), (x - s * 0.8, y - s * 0.6)], fill=235, outline=30)
    d.text((x - s * 0.3, y - s * 0.55), str(n), fill=10, font=f)


def drawn_plate(idx, title, rng, props):
    a = checker(rng) if 'tiles' in props else carpet(rng) if 'carpet' in props else parquet(rng)
    img = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))
    d = ImageDraw.Draw(img)
    cx, cy = rng.uniform(0.38, 0.6) * W, rng.uniform(0.4, 0.58) * H
    if 'rug' in props:
        rx, ry = cx + rng.uniform(-300, 300), cy + rng.uniform(-200, 200)
        d.ellipse((rx - 520, ry - 300, rx + 520, ry + 300), fill=60, outline=150, width=10)
    xs, ys = body_outline(rng, cx, cy, rng.uniform(300, 360))
    for x, y in zip(xs, ys):
        if rng.random() < 0.06:
            continue                      # the chalk skips
        r = rng.uniform(3.2, 5.2)
        g = int(rng.uniform(220, 252))
        d.ellipse((x - r, y - r, x + r, y + r), fill=g)
    f = font(26)
    for n in range(1, rng.integers(3, 6)):
        ang = rng.uniform(0, 2 * math.pi)
        rr = rng.uniform(240, 420)
        tent(d, cx + math.cos(ang) * rr, cy + math.sin(ang) * rr * 0.8, n, 26, f)
    if 'hat' in props:
        hx, hy = cx + rng.uniform(-420, 420), cy + rng.uniform(-260, 260)
        d.ellipse((hx - 95, hy - 70, hx + 95, hy + 70), fill=25, outline=70, width=4)
        d.ellipse((hx - 55, hy - 40, hx + 55, hy + 40), fill=15, outline=55, width=3)
    if 'glass' in props:
        gx, gy = cx + rng.uniform(-380, 380), cy + rng.uniform(-240, 240)
        for _ in range(14):
            sx, sy = gx + rng.normal(0, 60), gy + rng.normal(0, 40)
            k = rng.uniform(6, 22)
            d.polygon([(sx, sy - k), (sx + k * 0.7, sy + k * 0.4), (sx - k * 0.5, sy + k * 0.6)], fill=int(rng.uniform(170, 235)))
    if 'key' in props:
        kx, ky = cx + rng.uniform(-400, 400), cy + rng.uniform(-260, 260)
        d.ellipse((kx - 18, ky - 18, kx + 18, ky + 18), outline=200, width=5)
        d.line((kx + 16, ky, kx + 90, ky), fill=200, width=6)
        d.rectangle((kx + 96, ky - 22, kx + 176, ky + 22), fill=205, outline=40)
        d.text((kx + 108, ky - 14), '312', fill=20, font=font(24))
    if 'photo' in props:
        px, py = cx + rng.uniform(-420, 420), cy + rng.uniform(-260, 260)
        ph = Image.new('L', (220, 170), 225)
        pd = ImageDraw.Draw(ph)
        pd.rectangle((14, 14, 206, 140), fill=70)
        pd.ellipse((80, 40, 140, 100), fill=120)
        ph = ph.rotate(rng.uniform(-40, 40), expand=True, fillcolor=0)
        mask = ph.point(lambda v: 255 if v > 0 else 0)
        img.paste(ph, (int(px), int(py)), mask)
    if 'cards' in props:
        for _ in range(6):
            qx, qy = cx + rng.uniform(-450, 450), cy + rng.uniform(-280, 280)
            card = Image.new('L', (70, 100), 230)
            ImageDraw.Draw(card).text((8, 6), rng.choice(['A', 'K', 'Q', '7', '3']), fill=20, font=font(28))
            card = card.rotate(rng.uniform(0, 360), expand=True, fillcolor=0)
            img.paste(card, (int(qx), int(qy)), card.point(lambda v: 255 if v > 0 else 0))
    if 'shadow' in props:
        # Someone standing just out of frame: his long shadow across the floor (hat brim, shoulders, coat).
        sh = Image.new('L', (W, H), 0)
        sd = ImageDraw.Draw(sh)
        edge_x = rng.choice([-60, W + 60])
        sx = edge_x
        sy = rng.uniform(0.6, 0.9) * H
        dirx = 1 if edge_x < 0 else -1
        L = rng.uniform(900, 1150)
        tip = (sx + dirx * L, sy - rng.uniform(150, 320))
        body = [(sx, sy - 95), (sx, sy + 95), (tip[0] - dirx * 260, tip[1] + 75), (tip[0] - dirx * 200, tip[1] + 95),
                (tip[0] - dirx * 200, tip[1] - 95), (tip[0] - dirx * 260, tip[1] - 75)]
        sd.polygon(body, fill=255)
        sd.ellipse((tip[0] - 120 - dirx * 140, tip[1] - 60, tip[0] + 120 - dirx * 140, tip[1] + 60), fill=255)   # head
        sd.ellipse((tip[0] - 170 - dirx * 150, tip[1] - 130, tip[0] + 170 - dirx * 150, tip[1] + 130), fill=255) # hat brim
        sh = sh.filter(ImageFilter.GaussianBlur(9))
        arr = np.asarray(img).astype(float) * (1 - 0.82 * np.asarray(sh).astype(float) / 255.0)
        img = Image.fromarray(arr.astype(np.uint8))
    img = img.filter(ImageFilter.GaussianBlur(0.6))
    save(grade(np.asarray(img).astype(float) / 255.0, rng), idx, title)


# ---------------------------------------------------------------- blood

def fbm(rng, size, octaves=5, base=6):
    """Smooth value noise, 0..1, for ragged edges and uneven thickness."""
    out = np.zeros((size, size))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        n = base * 2 ** o
        g = rng.random((n + 1, n + 1))
        out += amp * ndimage.zoom(g, size / (n + 1), order=3)[:size, :size]
        total += amp
        amp *= 0.5
    out /= total
    return (out - out.min()) / (np.ptp(out) + 1e-6)


def splat(seed, size=1024):
    """A blood spatter with alpha, built like the real thing: a ragged thick pool, spines and teardrop satellites flung
    outward (tails point back at the impact), a couple of drips running down, and fine mist. Thick blood is nearly
    black-maroon with a wet highlight, thin blood bright crimson, and the edges dry darker (the rim of a drying drop)."""
    rng = np.random.default_rng(seed)
    y, x = np.mgrid[0:size, 0:size].astype(float)
    c = size / 2
    th = np.arctan2(y - c, x - c)
    r = np.hypot(x - c, y - c)
    noise = fbm(rng, size)
    # thickness field (0 = dry paper, 1+ = pooled)
    base = size * rng.uniform(0.09, 0.14)
    wob = sum(rng.uniform(0.05, 0.18) / k ** 0.3 * np.sin(k * th + rng.uniform(0, 6.28)) for k in range(2, 14))
    edge = base * (1 + wob) * (0.85 + 0.3 * noise)
    thick = np.clip((1.0 - r / edge) * 3.0, 0, 1) * (0.7 + 0.7 * np.clip(1.0 - r / edge, 0, 1)) * (0.75 + 0.5 * noise)
    for _ in range(rng.integers(8, 15)):                  # spines flung from the pool, thinning out
        a0 = rng.uniform(0, 2 * math.pi)
        L = size * rng.uniform(0.14, 0.38)
        width = size * rng.uniform(0.006, 0.02)
        along = (x - c) * math.cos(a0) + (y - c) * math.sin(a0)
        across = -(x - c) * math.sin(a0) + (y - c) * math.cos(a0)
        taper = np.clip(1 - along / L, 0, 1) ** 0.8
        breaks = (np.sin(along / size * rng.uniform(60, 140) + rng.uniform(0, 6)) + noise * 1.2) > rng.uniform(-0.2, 0.6)
        spine = np.where((along > 0) & (along < L) & (breaks | (along < L * 0.35)), np.clip(1.0 - np.abs(across) / (width * taper * (0.6 + 0.8 * noise) + 1e-3), 0, 1) * 0.55, 0)
        thick = np.maximum(thick, spine)
        dx, dy = c + math.cos(a0) * L * 1.04, c + math.sin(a0) * L * 1.04
        al2 = (x - dx) * math.cos(a0) + (y - dy) * math.sin(a0)
        ac2 = -(x - dx) * math.sin(a0) + (y - dy) * math.cos(a0)
        thick = np.maximum(thick, 0.5 * np.clip((1.0 - np.hypot(al2 / 1.8, ac2) / (width * rng.uniform(0.8, 1.5))) * 4, 0, 1))
    for _ in range(rng.integers(35, 70)):                 # teardrop satellites: round head outward, tail pointing back in
        a0 = rng.uniform(0, 2 * math.pi)
        dist = size * rng.uniform(0.14, 0.46) ** 1.0
        dx, dy = c + math.cos(a0) * dist, c + math.sin(a0) * dist
        dr = size * rng.uniform(0.003, 0.013) * (1.2 - dist / size)
        stretch = 1.0 + 2.5 * dist / size
        along = (x - dx) * math.cos(a0) + (y - dy) * math.sin(a0)
        across = -(x - dx) * math.sin(a0) + (y - dy) * math.cos(a0)
        tail = np.where(along < 0, along / stretch, along)
        thick = np.maximum(thick, rng.uniform(0.3, 0.6) * np.clip((1.0 - np.hypot(tail, across * (1 + np.clip(-along / (dr * 4), 0, 2))) / dr) * 4, 0, 1))
    for _ in range(rng.integers(1, 4)):                   # drips: run down from the pool's lower edge, beading at the end
        dx = c + rng.uniform(-0.6, 0.6) * base
        top = c + base * 0.5
        L = size * rng.uniform(0.12, 0.36)
        w = size * rng.uniform(0.006, 0.011)
        wav = dx + np.sin((y - top) / size * rng.uniform(6, 14)) * size * 0.004
        t = np.clip((y - top) / L, 0, 1)
        run = np.where((y > top) & (y < top + L), np.clip(1.0 - np.abs(x - wav) / (w * (1 - 0.35 * t)), 0, 1) * 0.9, 0)
        bead = 1.0 - np.hypot(x - dx, y - (top + L)) / (w * 1.9)
        thick = np.maximum(thick, np.maximum(run * 0.7, np.clip(bead * 3, 0, 1) * 0.75))
    mist = ((rng.random((size, size)) > 0.998) * rng.uniform(0.5, 1.0, (size, size))).astype(float)    # fine mist around the impact
    mist = ndimage.grey_dilation(mist, size=3) * (rng.random((size, size)) > 0.3) * np.clip(1.0 - r / (size * 0.42), 0, 1) * (r > base * 1.1)
    thick = np.maximum(thick, mist * 0.45)
    thick *= 0.6 + 0.8 * fbm(rng, size, 5, 10)          # uneven film thickness, clotted patches          # uneven film thickness
    alpha = np.clip(thick * 14.0, 0, 1)
    alpha = ndimage.gaussian_filter(alpha, 0.6)
    t = np.clip(thick, 0, 1.4) / 1.4
    # colour: thin film bright crimson, thick pool near-black maroon
    red = np.interp(t, [0, 0.15, 0.5, 1.0], [0.62, 0.48, 0.24, 0.1])
    green = np.interp(t, [0, 0.15, 0.5, 1.0], [0.03, 0.012, 0.006, 0.004])
    blue = np.interp(t, [0, 0.15, 0.5, 1.0], [0.04, 0.02, 0.012, 0.008])
    # drying rim: a darker line just inside every edge
    rim = np.clip(alpha - ndimage.gaussian_filter(alpha, 3.0), 0, 1) * 1.6
    red *= 1 - 0.55 * rim
    # wet sheen: a highlight where the thick surface faces an upper-left light
    hgt = ndimage.gaussian_filter(thick, 5)
    gy, gx = np.gradient(hgt)
    spec = np.clip(-(gx + gy) * 30.0, 0, 1) ** 4 * np.clip((t - 0.45) * 3, 0, 1) * 0.22
    rgb = np.stack([red + spec * 0.8, green + spec * 0.55, blue + spec * 0.55], -1)
    rgba = np.concatenate([np.clip(rgb, 0, 1), alpha[..., None]], -1)
    return Image.fromarray((rgba * 255).astype(np.uint8), 'RGBA')


if __name__ == '__main__':
    import sys
    os.makedirs(OUT, exist_ok=True)
    if '--splats-only' in sys.argv:
        for k in range(1, 7):
            splat(1214 + k * 17).save(os.path.join(OUT, f'T_BloodSplat_{k:02d}.png'))
            print('splat', k)
        sys.exit(0)
    rng = np.random.default_rng(551214)
    titles = ['THE DINING ROOM', 'THE BALLROOM']
    idx = 1
    for name, title in zip(RENDERS, titles):
        if os.path.exists(os.path.join(SHOTS, name + '.png')):
            from_render(name, idx, title, rng)
            idx += 1
    drawn = [('ROOM 312', {'key', 'photo', 'shadow'}), ('THE KITCHEN', {'tiles', 'glass'}), ('THIRD FLOOR CORRIDOR', {'carpet', 'hat', 'shadow'}),
             ('THE LIBRARY', {'photo', 'glass'}), ('ROOM 319', {'carpet', 'key'}), ('THE BAR', {'glass', 'cards', 'shadow'}),
             ('THE BATHROOMS', {'tiles', 'photo'}), ('THE CARD ROOM', {'cards', 'hat'}), ('THE LINEN ROOM', {'carpet', 'glass', 'shadow'}),
             ('THE NURSERY', {'rug', 'photo'})]
    for title, props in drawn:
        if idx > 12:
            break
        drawn_plate(idx, title, rng, props)
        idx += 1
    for k in range(1, 7):
        splat(1214 + k * 17).save(os.path.join(OUT, f'T_BloodSplat_{k:02d}.png'))
        print('splat', k)
