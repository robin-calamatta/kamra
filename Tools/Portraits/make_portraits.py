"""KAMRA - turn the studio photographs (render_portraits.py) into old oil portraits for the hotel's walls.

Each one: brush-smoothed (edge-preserving), the shadows pushed into a brown-black ground, a yellowed varnish, a soft
vignette, canvas weave and fine craquelure, all deterministic per sitter. Output: SourceAssets/Generated/Portraits/
T_Portrait_<Name>.png (768x1024). Kept dark on purpose: these hang in unlit corridors.

  uv run --with pillow --with numpy python Tools/Portraits/make_portraits.py
"""
import os
import random

import numpy as np
from PIL import Image, ImageFilter, ImageOps

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "SourceAssets", "Generated", "Portraits", "raw")
OUT = os.path.join(ROOT, "SourceAssets", "Generated", "Portraits")


def craquelure(w, h, rng):
    """Fine cracks: random walks of short segments, darker lines."""
    img = Image.new("L", (w, h), 0)
    px = img.load()
    for _ in range(260):
        x, y = rng.randrange(w), rng.randrange(h)
        angle = rng.random() * 6.283
        for _ in range(rng.randrange(20, 90)):
            angle += rng.uniform(-0.5, 0.5)
            x += np.cos(angle) * 2.0
            y += np.sin(angle) * 2.0
            if 0 <= int(x) < w and 0 <= int(y) < h:
                px[int(x), int(y)] = 255
    return np.asarray(img.filter(ImageFilter.GaussianBlur(0.6)), dtype=np.float32) / 255.0


def paint(path, name):
    rng = random.Random(name)
    img = Image.open(path).convert("RGB")
    # brushwork: repeated edge-preserving smoothing, then a little posterising of the mid-tones
    for _ in range(3):
        img = img.filter(ImageFilter.ModeFilter(5))
    img = img.filter(ImageFilter.SMOOTH_MORE)
    a = np.asarray(img, dtype=np.float32) / 255.0
    h, w, _ = a.shape
    lum = a.mean(axis=2, keepdims=True)
    # a brown-black ground where the background was (the studio was black)
    ground = np.array([0.075, 0.052, 0.035], dtype=np.float32) * (0.8 + 0.4 * rng.random())
    bg = np.clip(1.0 - lum * 12.0, 0.0, 1.0)
    a = a * (1.0 - bg) + ground * bg
    # varnish: warm and yellowed, a little desaturated, contrast eased
    grey = a.mean(axis=2, keepdims=True)
    a = grey + (a - grey) * 0.78
    a = a * np.array([1.0, 0.9, 0.7], dtype=np.float32)
    a = 0.02 + a * 0.92
    a = np.power(np.clip(a, 0, 1), 1.12)
    # vignette (oval, as if the painter lost interest at the edges)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    d = np.sqrt(((xx - w * 0.5) / (w * 0.55)) ** 2 + ((yy - h * 0.42) / (h * 0.6)) ** 2)
    a = a * np.clip(1.15 - d * 0.75, 0.25, 1.0)[..., None]
    # canvas weave and cracks
    weave = (np.sin(xx * 1.9) * np.sin(yy * 1.9)) * 0.018
    a = a + weave[..., None]
    a = a * (1.0 - craquelure(w, h, rng)[..., None] * 0.45)
    # a little grime, uneven
    grime = np.asarray(Image.effect_noise((w // 8, h // 8), 60).resize((w, h), Image.BICUBIC), dtype=np.float32) / 255.0
    a = a * (0.9 + 0.1 * grime[..., None])
    out = Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255.0))
    out.save(os.path.join(OUT, f"T_Portrait_{name}.png"))


def main():
    names = sorted(f[:-4] for f in os.listdir(SRC) if f.lower().endswith(".png"))
    for n in names:
        paint(os.path.join(SRC, n + ".png"), n)
        print("painted", n)


if __name__ == "__main__":
    main()
