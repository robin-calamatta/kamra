# Tools/Audio — procedural sound set

`generate_audio.py` synthesises KAMRA's vertical-slice sounds from scratch: no samples, no
third-party audio and no AI generation. It uses filtered noise, modal (resonant-body)
synthesis, stick-slip friction creaks, additive tones and convolution with synthetic room
impulse responses.

## Run

From the repository root (uv fetches numpy/scipy into a throwaway environment, so nothing is
installed globally):

```powershell
uv run --with numpy --with scipy Tools/Audio/generate_audio.py
```

- Output goes to `SourceAssets/Generated/Audio/*.wav` (48 kHz, 16-bit, about 40 MB, about 30 s to build).
- A full run also rewrites `Docs/assets/AUDIO_MANIFEST.md` and `SourceAssets/Generated/Audio/audition.html`.
  The audition page is for listening: open it from disk in any browser, click a sound to play it, and let the loops
  repeat to check their seams.
- `--only Door Knock` rebuilds only the sounds whose names contain those words, and leaves the manifest alone.
- `--out DIR` writes somewhere else.

The script prints a table (peak, RMS, clipping and seam/edge check) and exits non-zero if any check fails.

## Adding or changing a sound

1. Write one function per sound and decorate it with `@sound("SFX_Name", loop=..., stereo=..., use="...")`.
   Use `variants=[1, 2, 3]` and `{v:02d}` in the name for numbered variants.
2. The function receives a seeded `rng` and returns a mono array or a `(2, n)` stereo array.
   - One-shots are trimmed, faded and normalised automatically.
   - Loops must return exactly the loop length. Use `loopify()` (tail crossfaded into the head) or build the
     loop exactly periodic, like `dread_bed()` does.
3. Seeds come from the CRC32 of the file name, so renaming a sound changes its audio.
