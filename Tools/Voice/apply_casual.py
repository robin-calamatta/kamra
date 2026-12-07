"""Applies Tools/Voice/casual_lines.py to the voice script's LINES and (with --source) to the captions in the C++.

    python Tools/Voice/apply_casual.py            # the voice script only
    python Tools/Voice/apply_casual.py --source   # and the captions (KamraStory.cpp and friends), so subtitles match
"""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
from casual_lines import CASUAL


def voice_script():
    p = os.path.join(HERE, 'make_voices.py')
    s = open(p, encoding='utf-8').read()
    n = 0
    for key, text in CASUAL.items():
        pat = re.compile(r"(\((?:S|K|'[A-Za-z]+'), '%s', '[a-z_]+', )\"(.*?)\"(\),)" % re.escape(key))
        s, c = pat.subn(lambda m: m.group(1) + '"' + text.replace('"', '\\"') + '"' + m.group(3), s)
        n += c
    open(p, 'w', encoding='utf-8').write(s)
    print('voice script: %d lines' % n)


def captions():
    n = 0
    for root, _, files in os.walk(os.path.join(REPO, 'Source', 'Kamra')):
        for f in files:
            if not f.endswith('.cpp'):
                continue
            p = os.path.join(root, f)
            s = open(p, encoding='utf-8').read()
            orig = s
            for key, text in CASUAL.items():
                pat = re.compile(r'LOCTEXT\("%s",\s*"((?:[^"\\]|\\.)*)"\)' % re.escape(key))
                def repl(m):
                    old = m.group(1)
                    quoted = old.startswith('\\"')
                    body = text.replace('"', '\\"').replace('...', '-')
                    return 'LOCTEXT("%s", "%s")' % (key, ('\\"' + body + '\\"') if quoted else body)
                s, c = pat.subn(repl, s)
                n += c
            if s != orig:
                open(p, 'w', encoding='utf-8').write(s)
                print('captions:', os.path.relpath(p, REPO))
    print('captions: %d lines' % n)


if __name__ == '__main__':
    voice_script()
    if '--source' in sys.argv:
        captions()
