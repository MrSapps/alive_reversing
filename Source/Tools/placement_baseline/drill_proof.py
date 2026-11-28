#!/usr/bin/env python3
"""Proof that the drill's motion component changed nothing: for a camera of every kind of drill (behaviour, direction, start state, start end, speeds, scale) the engine before the change
and after run the same script on the SAME data, with the world hashed every frame (hash_log), the switch turned on and off, and screenshots; the hash logs must be identical and the
screenshots 0 pixels apart.   usage: drill_proof.py <old engine> <new engine> <AE data dir> <out dir> <ae path json root: <data>/relive_data/ae/levels>"""
import glob, json, os, subprocess, sys, collections
import numpy as np
from PIL import Image
old, new, data, out = [os.path.abspath(a) for a in sys.argv[1:5]]
groups = collections.OrderedDict()
for f in sorted(glob.glob(data + '/relive_data/ae/levels/*/*/path.json')):
    d = json.load(open(f)); lvl = f.split('/')[-3]; p = f.split('/')[-2]
    for c in d['map']['cameras']:
        for o in c.get('map_objects', []):
            if o['tlv_type'] == 'drill':
                k = (o['drill_behavior'], o['drill_direction'], o['start_state_on'], o['start_position_bottom'], o['on_speed'] == 250, o['off_speed'] > 0, o['scale'])
                groups.setdefault(k, (lvl, p, c['name'], o['switch_id']))
env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
def run(binary, tag, cam):
    lvl, p, c, sw = cam
    d = os.path.join(out, tag, '%s_%s_%s' % (lvl, p, c)); os.makedirs(d, exist_ok=True)
    lines = ['timeout 200', 'hash_log %s/hash.txt full' % d, 'invincible', 'start %s %s %s' % (lvl, p, c), 'wait_frames 40', 'screenshot %s/a.png' % d]
    if sw:
        lines += ['switch %d 1' % sw]
    lines += ['wait_frames 100', 'screenshot %s/b.png' % d, 'wait_frames 60', 'screenshot %s/c.png' % d]
    if sw:
        lines += ['switch %d 0' % sw]
    lines += ['wait_frames 100', 'screenshot %s/d.png' % d, 'wait_frames 100', 'screenshot %s/e.png' % d, 'quit']
    open(d + '/script.txt', 'w').write('\n'.join(lines) + '\n')
    r = subprocess.run(['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', 'timeout', '300', binary, '-automation=' + d + '/script.txt'], cwd=data, env=env, stdout=open(d + '/log.txt', 'w'), stderr=subprocess.STDOUT)
    return d, r.returncode
def comparable(path):
    # The raw parts are the objects' memory, with the virtual table addresses of the binary in it: two binaries differ there. The state and save parts (the Drill's save state is one) must match per frame.
    out, skip = [], False
    for line in open(path).read().split('\n'):
        if line and not line.startswith(' '):
            continue  # a frame's total (it contains the raw parts)
        if line.startswith('    '):
            if not skip:
                out.append(line)
            continue
        skip = line.rstrip().endswith(' raw')
        if not skip:
            out.append(line)
    return out
bad = 0
every = int(os.environ.get('DRILL_PROOF_EVERY', '1'))
for n, (k, cam) in enumerate(groups.items()):
    if n % every:
        continue
    do, ro = run(old, 'old', cam); dn, rn = run(new, 'new', cam)
    same_hash = comparable(do + '/hash.txt') == comparable(dn + '/hash.txt') if os.path.exists(do + '/hash.txt') and os.path.exists(dn + '/hash.txt') else None
    diffs = []
    for s in 'abcde':
        a = np.asarray(Image.open('%s/%s.png' % (do, s)).convert('RGB')).astype(int); b = np.asarray(Image.open('%s/%s.png' % (dn, s)).convert('RGB')).astype(int)
        diffs.append(int((np.abs(a - b).sum(2) > 0).sum()))
    lines = len(open(dn + '/hash.txt').read().splitlines()) if os.path.exists(dn + '/hash.txt') else 0
    ok = same_hash and not any(diffs) and ro == 0 and rn == 0
    bad += 0 if ok else 1
    print('OK ' if ok else 'BAD', cam[:3], k, 'exit', ro, rn, 'hash identical', same_hash, 'hash lines', lines, 'pixel diffs', diffs, flush=True)
print('cameras', len(groups), 'bad', bad)
