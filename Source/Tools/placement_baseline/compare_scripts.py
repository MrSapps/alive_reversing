#!/usr/bin/env python3
"""Pixel for pixel, like compare_shots.py, but for scripts that DO something (pull a lever, ride a lift): every <name>.txt of a directory is run by the old engine on the original
data and the new on the converted data; its `screenshot {B}_<tag>.png` lines (B = the run's base path) are compared by tag.
usage: compare_scripts.py <old relive> <new relive> <game ae|ao> <original data dir> <converted data dir> <out dir> <script dir>"""
import os, subprocess, sys
import numpy as np
from PIL import Image

old, new, game, orig, conv, out, sdir = sys.argv[1:8]
os.makedirs(out, exist_ok=True)
env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
flag = ['-AO'] if game == 'ao' else []
total = 0
for name in sorted(os.listdir(sdir)):
    if not name.endswith('.txt'):
        continue
    body = open(os.path.join(sdir, name)).read()
    shots = [l.split()[1].split('_')[-1][:-4] for l in body.splitlines() if l.startswith('screenshot ')]
    bases = {}
    for tag, binary, data in (('old', old, orig), ('new', new, conv)):
        base = os.path.join(out, name[:-4] + '_' + tag)
        bases[tag] = base
        open(base + '.txt', 'w').write(body.replace('{B}', base))
        subprocess.run([binary] + flag + ['-automation=' + base + '.txt'], cwd=data, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    row = name[:-4] + ':'
    for s in shots:
        try:
            x = np.array(Image.open('%s_%s.png' % (bases['old'], s)).convert('RGB')).astype(int)
            y = np.array(Image.open('%s_%s.png' % (bases['new'], s)).convert('RGB')).astype(int)
            n = int((np.abs(x - y).sum(axis=2) > 0).sum())
        except Exception as e:
            n = -1
        total += max(n, 0)
        row += ' %s=%d' % (s, n)
    # that the script did something: the new run's first and last picture differ
    try:
        a = np.array(Image.open('%s_%s.png' % (bases['new'], shots[0]))).astype(int)
        z = np.array(Image.open('%s_%s.png' % (bases['new'], shots[-1]))).astype(int)
        row += ' (moved %d px)' % int((np.abs(a - z).sum(axis=2) > 0).sum())
    except Exception:
        pass
    print(row, flush=True)
print('total differing pixels', total)
