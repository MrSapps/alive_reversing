#!/usr/bin/env python3
"""Runs Abe at AO wells with Up held (AO enters a well running or jumping, not only standing: AliveLibAO/Abe.cpp:1101 RunTryEnterWell) and records what he is doing
at the end, for the placed levels. Measurement only.

usage: well_run_check.py <relive binary> <dir with ae/ and ao/ data copies> <out dir> [wells per kind]
Wells are picked to cover local and express, both scales; Abe starts four grid positions before the well on its floor, on the side that makes him run towards
it, with right+up held. A well entered shows as Abe in one of the well motions (AO Motion_78_InsideWellLocal and its express twin) or the camera/path having changed.
"""
import glob
import json
import os
import subprocess
import sys

BIN, ROOT, OUT = [os.path.abspath(a) for a in sys.argv[1:4]]
PER = int(sys.argv[4]) if len(sys.argv) > 4 else 2
DATA = os.path.join(ROOT, 'ao')
os.makedirs(OUT, exist_ok=True)


def main():
    picks = {}
    for f in sorted(glob.glob(os.path.join(DATA, 'relive_data', 'ao', 'levels', '*', '*', 'path.json'))):
        p = f.split(os.sep)
        level, path = p[-3], int(p[-2])
        m = json.load(open(f))['map']
        for c in m['cameras']:
            for o in c.get('map_objects', []):
                if o['tlv_type'] in ('well_local', 'well_express'):
                    b = o['base']
                    w = b['bottom_right_x'] - b['top_left_x']
                    if w > 26:
                        continue  # a well that kept its rectangle (no floor)
                    key = (o['tlv_type'], o['scale'])
                    if len(picks.setdefault(key, [])) < PER:
                        picks[key].append((level, path, c['name'], o, b))
    rows = []
    for key, lst in sorted(picks.items()):
        for level, path, cam, o, b in lst:
            mid = (b['top_left_x'] + b['bottom_right_x']) // 2
            grid = 13 if o['scale'] == 'half' else 25
            x0 = mid - 4 * grid
            y = b['bottom_right_y']
            name = 'ao_%s_%s_%s' % (level, path, o['base']['id']['guid'][1:9])
            script = os.path.join(OUT, name + '.txt')
            with open(script, 'w') as f:
                f.write('\n'.join(['timeout 120', 'draw 0', 'start %s %s %s %d %d%s' % (level, path, cam, x0, y - 2, ' half' if o['scale'] == 'half' else ''), 'wait_frames 40',
                                   'hold right+up 70', 'dump_objects ' + os.path.join(OUT, name + '_a.json'), 'hold right+up 90', 'wait_frames 30',
                                   'dump_objects ' + os.path.join(OUT, name + '_b.json'), 'dump_state ' + os.path.join(OUT, name + '_state.json'), 'quit']) + '\n')
            env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
            cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', '300', BIN, '-AO', '-automation=' + script]
            with open(script[:-4] + '.log', 'w') as log:
                rc = subprocess.run(cmd, cwd=DATA, env=env, stdout=log, stderr=subprocess.STDOUT).returncode

            def abe(suffix):
                try:
                    for ob in json.load(open(os.path.join(OUT, name + suffix + '.json'))):
                        if ob.get('type') == 'eAbe':
                            return (ob.get('x'), ob.get('y'), ob.get('motion'))
                except (OSError, ValueError):
                    pass
                return None
            try:
                st = json.load(open(os.path.join(OUT, name + '_state.json')))
                where = '%s %s cam %s' % (st.get('level'), st.get('path'), st.get('camera'))
            except (OSError, ValueError):
                where = '?'
            rows.append('%s %s | well x %d, Abe starts %d | rc=%d | after 70 frames %s | after 190 frames %s | %s' % (key, name, mid, x0, rc, abe('_a'), abe('_b'), where))
            print(rows[-1])
    with open(os.path.join(OUT, 'well_run_table.txt'), 'w') as f:
        f.write('\n'.join(rows) + '\n')


main()
