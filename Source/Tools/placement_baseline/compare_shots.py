#!/usr/bin/env python3
"""Pixel for pixel: the same script run by the old engine on the original converted data and by the current engine on the current converted data.

usage: compare_shots.py <old relive> <new relive> <game ae|ao> <original data dir> <converted data dir> <out dir> <level:path:cam> ...

For every camera: start, wait, dump_state (the camera shown is checked in both runs), screenshot, a few frames more and another screenshot (things move: both runs
must move the same), then the differing pixel count of each pair is printed. Diff images go to <out dir>/diff_*.png. Headless; run it under a memory cap.
"""
import json
import os
import subprocess
import sys

import numpy as np
from PIL import Image

old, new, game, orig_dir, conv_dir, out = sys.argv[1:7]
cams = sys.argv[7:]
os.makedirs(out, exist_ok=True)
env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
flag = ['-AO'] if game == 'ao' else []


def run(binary, data_dir, tag, level, path, cam):
    base = os.path.join(out, '%s_%s_%s_%s' % (level, path, cam, tag))
    script = base + '.txt'
    with open(script, 'w') as f:
        f.write('start %s %s %s\nwait_frames 40\ndump_state %s_state.json\nscreenshot %s_a.png\nwait_frames 60\nscreenshot %s_b.png\nwait_frames 2\nquit\n' % (level, path, cam, base, base, base))
    subprocess.run([binary] + flag + ['-automation=' + script], cwd=data_dir, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    try:
        state = json.load(open(base + '_state.json'))
        shown = state.get('camera')
    except Exception:
        shown = None
    return base, shown


total = 0
for spec in cams:
    level, path, cam = spec.split(':')
    bo, so = run(old, orig_dir, 'old', level, path, cam)
    bn, sn = run(new, conv_dir, 'new', level, path, cam)
    row = '%s %s cam %s (shown old %s new %s):' % (level, path, cam, so, sn)
    for shot in ('a', 'b'):
        try:
            x = np.array(Image.open('%s_%s.png' % (bo, shot)).convert('RGB')).astype(int)
            y = np.array(Image.open('%s_%s.png' % (bn, shot)).convert('RGB')).astype(int)
        except Exception as e:
            row += ' %s: missing (%s)' % (shot, e)
            continue
        d = np.abs(x - y).sum(axis=2) > 0
        n = int(d.sum())
        total += n
        row += ' %s=%d' % (shot, n)
        if n:
            img = (np.abs(x - y).clip(0, 255) * 4).clip(0, 255).astype('uint8')
            Image.fromarray(img).save(os.path.join(out, 'diff_%s_%s_%s_%s.png' % (level, path, cam, shot)))
    print(row, flush=True)
print('total differing pixels', total)
