#!/usr/bin/env python3
"""Proof that a game-side refactor changed nothing, on chosen cameras: the engine before and after run the same script on the SAME data, the world hashed every frame (hash_log full: the state and
save parts of every object compared; the raw memory parts hold the binary's virtual table addresses and are left out) and screenshots (0 pixels apart).
usage: world_proof.py <ae|ao> <old engine> <new engine> <data dir> <out dir> level:path:cam [...]"""
import os, subprocess, sys
import numpy as np
from PIL import Image
game, old, new, data, out = sys.argv[1], *[os.path.abspath(a) for a in sys.argv[2:6]]
cams = [c.split(':') for c in sys.argv[6:]]
env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
def run(binary, tag, cam):
    d = os.path.join(out, tag, '_'.join(cam)); os.makedirs(d, exist_ok=True)
    lines = ['timeout 250', 'hash_log %s/hash.txt full' % d, 'invincible', 'start %s' % ' '.join(cam), 'wait_frames 30', 'screenshot %s/a.png' % d] + (['hold right 60', 'screenshot %s/b.png' % d, 'hold left+run 90', 'screenshot %s/c.png' % d] if os.environ.get('WORLD_PROOF_WALK') else ['wait_frames 60', 'screenshot %s/b.png' % d, 'wait_frames 120', 'screenshot %s/c.png' % d]) + ['quit']
    open(d + '/script.txt', 'w').write('\n'.join(lines) + '\n')
    args = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', 'timeout', '300', binary] + (['-AO'] if game == 'ao' else []) + ['-automation=' + d + '/script.txt']
    r = subprocess.run(args, cwd=data, env=env, stdout=open(d + '/log.txt', 'w'), stderr=subprocess.STDOUT)
    return d, r.returncode
def comparable(path):
    res, skip = [], False
    for line in open(path).read().split('\n'):
        if line and not line.startswith(' '):
            continue
        if line.startswith('    '):
            if not skip:
                res.append(line)
            continue
        skip = line.rstrip().endswith(' raw')
        if not skip:
            res.append(line)
    return res
bad = 0
for cam in cams:
    do, ro = run(old, 'old', cam); dn, rn = run(new, 'new', cam)
    same = comparable(do + '/hash.txt') == comparable(dn + '/hash.txt')
    diffs = [int((np.abs(np.asarray(Image.open('%s/%s.png' % (do, s)).convert('RGB')).astype(int) - np.asarray(Image.open('%s/%s.png' % (dn, s)).convert('RGB')).astype(int)).sum(2) > 0).sum()) for s in 'abc']
    ok = same and not any(diffs) and ro == 0 and rn == 0
    bad += 0 if ok else 1
    print('OK ' if ok else 'BAD', cam, 'exit', ro, rn, 'hash identical', same, 'lines', len(comparable(dn + '/hash.txt')), 'pixel diffs', diffs, flush=True)
print('cameras', len(cams), 'bad', bad)
