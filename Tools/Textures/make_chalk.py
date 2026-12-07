"""KAMRA - chalk outlines for the floors: where the bodies were. Original, generated.

    uv run --with numpy --with pillow Tools/Textures/make_chalk.py

Writes SourceAssets/Generated/Textures/T_ChalkOutline_0N.png (1024 x 1024, RGBA): a sprawled figure drawn round in
chalk, seen from above, the line broken where the chalk skipped, dusty, smudged where someone knelt in it.
RGB is the chalk, A its coverage (the material's opacity mask).
"""
import os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'SourceAssets', 'Generated', 'Textures')
N = 1024

# Poses: limb segments ((x0, y0), (x1, y1), radius) in a unit body about 1.7 long, head at -y.
POSES = [
    [((0, -0.62), (0, -0.62), 0.12), ((0, -0.48), (0, 0.05), 0.17), ((0.15, -0.38), (0.55, -0.62), 0.06), ((0.55, -0.62), (0.7, -0.82), 0.05),
     ((-0.15, -0.38), (-0.48, -0.12), 0.06), ((-0.48, -0.12), (-0.5, 0.18), 0.05), ((0.08, 0.05), (0.3, 0.48), 0.08), ((0.3, 0.48), (0.22, 0.88), 0.065),
     ((-0.08, 0.05), (-0.12, 0.5), 0.08), ((-0.12, 0.5), (-0.4, 0.78), 0.065)],
    [((0.1, -0.6), (0.1, -0.6), 0.12), ((0.05, -0.47), (0, 0.04), 0.17), ((0.16, -0.36), (0.42, -0.05), 0.06), ((0.42, -0.05), (0.62, 0.2), 0.05),
     ((-0.14, -0.38), (-0.5, -0.5), 0.06), ((-0.5, -0.5), (-0.78, -0.42), 0.05), ((0.08, 0.04), (0.1, 0.5), 0.08), ((0.1, 0.5), (0.1, 0.92), 0.065),
     ((-0.08, 0.04), (-0.36, 0.38), 0.08), ((-0.36, 0.38), (-0.28, 0.78), 0.065)],
    [((-0.05, -0.64), (-0.05, -0.64), 0.12), ((0, -0.5), (0.02, 0.02), 0.17), ((0.15, -0.4), (0.3, -0.05), 0.06), ((0.3, -0.05), (0.25, 0.25), 0.05),
     ((-0.15, -0.4), (-0.25, -0.75), 0.06), ((-0.25, -0.75), (-0.2, -1.0), 0.05), ((0.08, 0.02), (0.42, 0.32), 0.08), ((0.42, 0.32), (0.6, 0.7), 0.065),
     ((-0.08, 0.02), (-0.2, 0.48), 0.08), ((-0.2, 0.48), (-0.1, 0.88), 0.065)],
]


def silhouette(pose, scale):
    img = Image.new('L', (N, N), 0)
    d = ImageDraw.Draw(img)
    c = N / 2
    for (x0, y0), (x1, y1), r in pose:
        steps = 24
        for i in range(steps + 1):
            t = i / steps
            x = c + (x0 + (x1 - x0) * t) * scale
            y = c + (y0 + (y1 - y0) * t) * scale
            rr = r * scale
            d.ellipse((x - rr, y - rr, x + rr, y + rr), fill=255)
    return img.filter(ImageFilter.GaussianBlur(3)).point(lambda v: 255 if v > 128 else 0)


def chalk(pose, rng):
    sil = np.asarray(silhouette(pose, N * 0.42)).astype(float) / 255
    # the outline: the silhouette's edge, a few pixels wide, broken and rough
    grow = np.asarray(Image.fromarray((sil * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(15))).astype(float) / 255
    edge = np.clip(grow - sil, 0, 1)
    noise = rng.random((N, N))
    skips = np.asarray(Image.fromarray((rng.random((N // 16, N // 16)) * 255).astype(np.uint8)).resize((N, N), Image.BILINEAR)).astype(float) / 255
    line = edge * (noise > 0.22) * (skips > 0.18)
    line = np.asarray(Image.fromarray((line * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.8))).astype(float) / 255
    # dust along the line and a smudge where someone knelt
    dust = np.asarray(Image.fromarray((edge * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(10))).astype(float) / 255 * 0.25 * (noise > 0.5)
    cx, cy = rng.uniform(0.3, 0.7) * N, rng.uniform(0.3, 0.7) * N
    y, x = np.mgrid[0:N, 0:N]
    smudge = np.exp(-(((x - cx) / 90) ** 2 + ((y - cy) / 60) ** 2)) * 0.12 * (noise > 0.4)
    a = np.clip(line + dust + smudge, 0, 1)
    rgb = np.stack([a * 0 + 235, a * 0 + 232, a * 0 + 222], -1)
    return np.concatenate([rgb, (a * 255)[..., None]], -1).astype(np.uint8)


if __name__ == '__main__':
    rng = np.random.default_rng(1214)
    for i, pose in enumerate(POSES):
        Image.fromarray(chalk(pose, rng), 'RGBA').save(os.path.join(OUT, 'T_ChalkOutline_%02d.png' % (i + 1)))
    print('chalk outlines:', len(POSES))
