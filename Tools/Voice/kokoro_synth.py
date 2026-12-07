"""KAMRA - speech with Kokoro-82M (Apache-2.0, local, no network once the weights are cached).

Called by make_voices.py:  uv run --python 3.12 --with kokoro --with soundfile --with "misaki[en]" python kokoro_synth.py jobs.json
jobs.json: [{"path": ".../x.wav", "voice": "bm_george", "speed": 1.1, "text": "..."}]. Writes 22050 Hz mono 16-bit WAV.
"""
import json, sys
import numpy as np
import soundfile as sf
from kokoro import KPipeline

SR_OUT = 22050


def main():
    jobs = json.load(open(sys.argv[1], encoding='utf-8'))
    pipes = {}
    for j in jobs:
        lang = j['voice'][0]  # 'a' American, 'b' British
        if lang not in pipes:
            pipes[lang] = KPipeline(lang_code=lang)
        chunks = [a for _, _, a in pipes[lang](j['text'], voice=j['voice'], speed=float(j.get('speed', 1.0)))]
        audio = np.concatenate([np.asarray(c, dtype=np.float32) for c in chunks]) if chunks else np.zeros(2400, np.float32)
        # 24 kHz -> 22.05 kHz (the rest of the pipeline works at 22.05)
        n = int(len(audio) * SR_OUT / 24000)
        audio = np.interp(np.linspace(0, len(audio) - 1, n), np.arange(len(audio)), audio).astype(np.float32)
        sf.write(j['path'], audio, SR_OUT, subtype='PCM_16')
        print('ok', j['voice'], round(n / SR_OUT, 1), j['path'].rsplit('\\', 1)[-1], flush=True)


if __name__ == '__main__':
    main()
