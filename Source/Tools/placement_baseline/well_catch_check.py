#!/usr/bin/env python3
"""Does a well's rectangle act as a catch area wider than one grid position? Drops Abe into it from above at x positions across (and just
outside) the rectangle and records whether he goes into the well. Wells with no floor inside their rectangle are entered like this (Abe.cpp:2866-2895
AE, AliveLibAO/Abe.cpp the same: "falling into a well" is tested every frame he falls).

usage: well_catch_check.py <relive binary> <dir with ae/ and ao/ data copies> <out dir> <spec json: [{name, game, level, path, rect, scale}]>
"""
import json
import os
import subprocess
import sys

BIN, ROOT, OUT, SPEC = [os.path.abspath(a) for a in sys.argv[1:5]]
os.makedirs(OUT, exist_ok=True)
SUCCESS = {'ae': {75: 'jump into well', 79: 'inside local well', 82: 'inside express well', 78: 'well begin', 81: 'well begin express'}, 'ao': {74: 'jump into well', 75: 'inside local well', 76: 'well shot out', 77: 'well begin', 78: 'inside well', 79: 'well shot out', 80: 'well begin express'}}


def camera_of(data, game, level, path, rect):
    j = json.load(open(os.path.join(data, 'relive_data', game, 'levels', level, str(path), 'path.json')))['map']
    for c in j['cameras']:
        for o in c['map_objects']:
            b = o['base']
            if [b['top_left_x'], b['top_left_y'], b['bottom_right_x'], b['bottom_right_y']] == rect:
                return c['name']
    raise SystemExit('no object at %s' % rect)


for spec in json.load(open(SPEC)):
    game, level, path, rect = spec['game'], spec['level'], spec['path'], spec['rect']
    data = os.path.join(ROOT, game)
    cam = spec.get('camera', camera_of(data, game, level, path, rect))
    l, t, r, b = rect
    xs = sorted({l - 6, l - 1, l, l + (r - l) // 4, (l + r) // 2, r - (r - l) // 4, r, r + 1, r + 6})
    for x in xs:
        name = '%s_x%d' % (spec['name'], x)
        after = os.path.join(OUT, name + '_after.json')
        script = os.path.join(OUT, name + '.txt')
        half = ' half' if spec.get('scale') == 'half' else ''
        with open(script, 'w') as f:
            f.write('\n'.join(['timeout 120', 'draw 0', 'start %s %s %s %d %d%s' % (level, path, cam, x, t - 40, half), 'wait_frames 60', 'dump_objects ' + after, 'quit']) + '\n')
        env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
        cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', '300', BIN] + (['-AO'] if game == 'ao' else []) + ['-automation=' + script]
        with open(script[:-4] + '.log', 'w') as log:
            rc = subprocess.run(cmd, cwd=data, env=env, stdout=log, stderr=subprocess.STDOUT).returncode
        abe = None
        try:
            abe = [o for o in json.load(open(after)) if o.get('type') == 'eAbe'][0]
        except (OSError, ValueError, IndexError):
            pass
        m = (abe or {}).get('motion')
        print('%s | x=%d | %s | rc=%d | Abe after 60 frames: (%s,%s) motion %s (%s)' % (spec['name'], x, 'in' if l <= x <= r else 'out', rc, (abe or {}).get('x'), (abe or {}).get('y'), m, SUCCESS[game].get(m, 'not in the well')), flush=True)
