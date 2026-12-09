"""KAMRA - the water's ripple normal map (original, generated; no source images, no AI).

    uv run --with numpy Tools/Textures/make_water.py

Writes SourceAssets/Generated/Textures/T_N_Water_1K.png: soft, tileable, slightly wind-stretched ripples.
M_Water (KamraImportAssets) pans two copies of it across each other at different sizes and speeds.
"""
import os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_surfaces import OUT, noise, normal_from, write_png  # noqa: E402

if __name__ == '__main__':
    rng = np.random.default_rng(1978)
    swell = noise(rng, 3.2, 3, 40, aniso=(1.0, 1.6))   # long, low swells, stretched across the wind
    chop = noise(rng, 3.0, 10, 60)                    # small chop on top
    h = swell + 0.12 * chop
    h /= np.abs(h).max()
    n = normal_from(h, 9.0)
    write_png(os.path.join(OUT, 'T_N_Water_1K.png'), n)
    z = n[..., 2] / 255 * 2 - 1
    print('T_N_Water_1K: normal z %.3f..%.3f (mean %.3f)' % (z.min(), z.max(), z.mean()))
