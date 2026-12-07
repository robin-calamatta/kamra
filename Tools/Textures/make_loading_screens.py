"""KAMRA - loading screens: the hotel as police photographs. Black and white, grain, chalk outlines where the bodies were.

    uv run --with numpy --with pillow Tools/Textures/make_loading_screens.py Saved/Screenshots/R17/Hotel

Takes in-game screenshots (the photo tour), and makes SourceAssets/Generated/Textures/T_Loading_0N.png (1920 x 1080):
greyscale, pushed contrast, film grain, dust and scratches, a vignette, and a case number in the corner. The chalk outlines
and evidence markers are real things on the hotel floors (AKamraChalkOutline), so they are photographed in place. All original.
"""
import os, sys, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures')
SHOTS = ['02_Lobby_FromEntrance', '14_GrandHall', '15_Ballroom', '22_GuestCorridor_Long', '20_Library', '17_DiningRoom', '05_Corridor', '18_Kitchen', '47_Grounds_Facade']


def body_outline(rng, cx, cy, s, persp):
    """A sprawled figure, as a list of (x, y) points around it (head, arms flung, legs bent)."""
    a = rng.uniform(0, 2 * math.pi)
    parts = [(0.0, 0.0, 0.22, 0.32),  # torso
             (0.0, -0.42, 0.11, 0.11),  # head
             ]
    pts = []
    # Build a silhouette by sampling around a set of ellipses/limbs and taking an outline via polar max.
    limbs = [((0, 0), (0, -0.42), 0.12), ((0.18, -0.2), (0.62, -0.5), 0.07), ((-0.18, -0.2), (-0.5, 0.05), 0.07),
             ((0.1, 0.3), (0.32, 0.85), 0.09), ((-0.1, 0.3), (-0.42, 0.72), 0.09), ((0, -0.05), (0, 0.32), 0.22)]
    samples = []
    for (x0, y0), (x1, y1), r in limbs:
        for t in np.linspace(0, 1, 30):
            x = x0 + (x1 - x0) * t; y = y0 + (y1 - y0) * t
            for k in range(16):
                th = 2 * math.pi * k / 16
                samples.append((x + r * math.cos(th), y + r * math.sin(th)))
    samples = np.array(samples)
    # polar outline around the centre
    out = []
    for k in range(180):
        th = 2 * math.pi * k / 180
        d = samples - 0
        ang = np.arctan2(d[:, 1], d[:, 0])
        sel = np.abs(((ang - th + math.pi) % (2 * math.pi)) - math.pi) < 0.06
        if sel.any():
            rr = np.max(np.hypot(d[sel, 0], d[sel, 1]))
            out.append((rr * math.cos(th), rr * math.sin(th)))
    res = []
    for x, y in out:
        xr = x * math.cos(a) - y * math.sin(a)
        yr = x * math.sin(a) + y * math.cos(a)
        res.append((cx + xr * s, cy + yr * s * persp))
    return res


def chalk_line(draw, pts, rng, width=5):
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        L = max(1, int(math.hypot(x1 - x0, y1 - y0) / 2))
        for i in range(L):
            if rng.random() < 0.08:
                continue  # the chalk skips
            t = i / L
            x = x0 + (x1 - x0) * t + rng.normal(0, 0.8)
            y = y0 + (y1 - y0) * t + rng.normal(0, 0.8)
            w = width * rng.uniform(0.6, 1.2)
            g = int(rng.uniform(190, 245))
            draw.ellipse((x - w / 2, y - w / 2, x + w / 2, y + w / 2), fill=(g, g, g))


def marker(draw, x, y, n, s, font):
    # a little folded evidence tent, white, with a number
    draw.polygon([(x - s, y), (x + s, y), (x + s * 0.7, y - s * 1.3), (x - s * 0.7, y - s * 1.3)], fill=(232, 232, 228), outline=(40, 40, 40))
    draw.text((x - s * 0.35, y - s * 1.25), str(n), fill=(15, 15, 15), font=font)


def make(src, idx, rng):
    im = Image.open(src).convert('L').resize((1920, 1080))
    a = np.asarray(im).astype(float) / 255.0
    # the game is dark; a flash photograph is not
    a = np.clip((a / max(a.mean(), 0.02)) * 0.42, 0, 1) ** 0.85
    a = np.clip((a - 0.5) * 1.35 + 0.5, 0, 1)
    img = Image.fromarray((a * 255).astype(np.uint8)).convert('RGB')
    draw = ImageDraw.Draw(img)
    try:
        font = ImageFont.truetype('cour.ttf', 34)
        small = ImageFont.truetype('cour.ttf', 26)
    except Exception:
        font = small = ImageFont.load_default()
    # case number
    draw.text((60, 1000), 'BELLWETHER HOTEL  -  CASE 55-1214  -  PLATE %d' % (idx + 1), fill=(200, 200, 195), font=small)
    a = np.asarray(img).astype(float) / 255.0
    h, w, _ = a.shape
    y, x = np.mgrid[0:h, 0:w]
    vig = 1 - 0.75 * (((x - w / 2) / (w / 2)) ** 2 + ((y - h / 2) / (h / 2)) ** 2) ** 1.3
    grain = rng.normal(0, 0.06, (h, w))[..., None]
    a = np.clip(a * vig[..., None] + grain, 0, 1)
    # dust and scratches
    for _ in range(140):
        a[rng.integers(0, h), rng.integers(0, w)] = rng.uniform(0.8, 1.0)
    for _ in range(6):
        xx = rng.integers(0, w)
        a[:, xx:xx + 1] = np.clip(a[:, xx:xx + 1] + rng.uniform(0.05, 0.15), 0, 1)
    # a faint sepia age
    a = a * np.array([1.0, 0.97, 0.9])
    Image.fromarray((a * 255).astype(np.uint8)).save(os.path.join(OUT, 'T_Loading_%02d.png' % (idx + 1)))


if __name__ == '__main__':
    src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'Saved', 'Screenshots', 'R17', 'Hotel')
    rng = np.random.default_rng(1214)
    n = 0
    chalk = sorted(f[:-4] for f in os.listdir(src) if '_Chalk_' in f and f.endswith('.png'))
    for shot in chalk + SHOTS:
        p = os.path.join(src, shot + '.png')
        if os.path.exists(p) and n < 12:
            make(p, n, rng)
            n += 1
    print('loading screens:', n)
