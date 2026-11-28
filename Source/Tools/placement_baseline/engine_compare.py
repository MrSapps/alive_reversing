#!/usr/bin/env python3
"""Runs the same camera scripts on two engines with two data dirs and compares the screenshots (640x240) pixel for pixel: the pre-change engine on data it converted, and the
current engine on data it converted, to show that data that was not baked looks as it always did.

usage: engine_compare.py <ao|ae> <old binary> <old data dir> <new binary> <new data dir> <out dir> level:path:cam [level:path:cam ...]
Every screenshot is taken with the camera checked (dump_state before and after) and at the same game frame in both runs; a run that does not is repeated with Abe on another floor."""
import json, os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bake_ao_wells import Runner, shot, state_ok, floor_spots

game = sys.argv[1]
old_bin, old_data, new_bin, new_data, out = [os.path.abspath(a) for a in sys.argv[2:7]]
cams = [c.split(':') for c in sys.argv[7:]]
# Both runs must use the same data directory unless the difference is the point of the comparison: then say why in COMPARE_DIFFERENT_DATA
if old_data != new_data:
    reason = os.environ.get('COMPARE_DIFFERENT_DATA')
    if not reason:
        sys.exit('old and new use different data directories (%s, %s): that is only meant when the data is what is compared; set COMPARE_DIFFERENT_DATA=<why> to run anyway' % (old_data, new_data))
    print('NOTE: different data on purpose: ' + reason)
grid = (1024, 480) if game == 'ao' else (375, 260)
runners = [('o', Runner(old_bin, old_data, os.path.join(out, 'old'), [], game.upper())), ('n', Runner(new_bin, new_data, os.path.join(out, 'new'), [], game.upper()))]
total = 0
bad = 0
for level, path, cam in cams:
    pj = json.load(open(os.path.join(new_data, 'relive_data', game, 'levels', level, path, 'path.json')))
    camera = [c for c in pj['map']['cameras'] if c['name'] == cam][0]
    spots = floor_spots(pj, camera['x'], camera['y']) if game == 'ao' else ['']
    name = '%s_%s_%s' % (level, path, cam)
    done = False
    for spot in [x for x in spots[:3] + [''] for _ in range(2)]:
        res = []
        ok = True
        for tag, r in runners:
            lines = ['start %s %s %s%s' % (level, path, cam, spot), 'wait_frames 3', 'wait_frames 37']
            states, files = [], []
            for i in range(3):
                pre, post, f = [os.path.join(r.work, '%s_%s_%s%d.%s' % (name, tag, k, i, e)) for k, e in (('pre', 'json'), ('post', 'json'), ('s', 'png'))]
                lines += ['dump_state ' + pre, 'screenshot ' + f, 'dump_state ' + post, 'wait_frames 20']
                states += [pre, post]; files.append(f)
            if r.run(lines, name + '_' + tag) != 0:
                ok = False; break
            try:
                ok = ok and all(state_ok(s, path, cam, (camera['x'], camera['y'])) if game == 'ao' else json.load(open(s)).get('camera') == int(cam) for s in states)
            except (OSError, ValueError):
                ok = False
            res.append((files, [json.load(open(s)).get('game_frame') for s in states]))
        if ok and res[0][1] == res[1][1]:
            diffs = [int((np.abs(shot(a) - shot(b)).sum(axis=2) > 0).sum()) for a, b in zip(res[0][0], res[1][0])]
            total += len(diffs); bad += sum(1 for d in diffs if d)
            print('%-50s frames %d differing pixels %s' % (name, len(diffs), diffs), flush=True)
            done = True
            break
    if not done:
        print('%-50s CAMERA/FRAMES NOT ALIGNED' % name, flush=True)
        bad += 1
print('TOTAL screenshots %d, differing %d' % (total, bad))
