#!/usr/bin/env python3
"""Pixel for pixel: the same script run by the old engine on the original converted data and by the current engine on the current converted data.

usage: compare_shots.py <old relive> <new relive> <game ae|ao> <original data dir> <converted data dir> <out dir> <level:path:cam[:switch id]> ...
With a switch id, that switch is thrown after the first picture (things that move: trap doors, slam doors).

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
# The frames after the start a screenshot is taken at (COMPARE_FRAMES=40,100,... in the environment); the first is also when the camera shown is read
FRAMES = [int(x) for x in os.environ.get('COMPARE_FRAMES', '40,100').split(',')]
env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
flag = ['-AO'] if game == 'ao' else []


def run(binary, data_dir, tag, level, path, cam, sw=None):
    base = os.path.join(out, '%s_%s_%s%s_%s' % (level, path, cam, '' if sw is None else '_sw' + sw, tag))
    script = base + '.txt'
    with open(script, 'w') as f:
        f.write('start %s %s %s\n' % (level, path, cam))
        done = 0
        for i, frame in enumerate(FRAMES):
            f.write('wait_frames %d\n' % (frame - done))
            done = frame
            if i == 0:
                f.write('dump_state %s_state.json\n' % base)
            f.write('screenshot %s_%s.png\n' % (base, chr(ord('a') + i)))
            if i == 0 and sw is not None:
                # something moving: the switch of the object is thrown after the first picture (a trap door opens, a slam door ...)
                f.write('switch %s 1\n' % sw)
        f.write('wait_frames 2\nquit\n')
    subprocess.run([binary] + flag + ['-automation=' + script], cwd=data_dir, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
    try:
        state = json.load(open(base + '_state.json'))
        shown = state.get('camera')
    except Exception:
        shown = None
    return base, shown


total = 0
for spec in cams:
    parts = spec.split(':')
    level, path, cam = parts[:3]
    sw = parts[3] if len(parts) > 3 else None
    bo, so = run(old, orig_dir, 'old', level, path, cam, sw)
    bn, sn = run(new, conv_dir, 'new', level, path, cam, sw)
    row = '%s %s cam %s (shown old %s new %s):' % (level, path, cam, so, sn)
    for shot in [chr(ord('a') + i) for i in range(len(FRAMES))]:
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
            Image.fromarray(img).save(os.path.join(out, 'diff_%s_%s_%s_%s.png' % (level, path, cam if sw is None else cam + '_sw' + sw, shot)))
    print(row, flush=True)
print('total differing pixels', total)
