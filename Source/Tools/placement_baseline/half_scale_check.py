#!/usr/bin/env python3
"""Tests in the real game where Abe can use a half scale door or well from: stands him (half scale, on the background floor) at each grid
position in and one cell either side of its rectangle, holds up, and records his motion (needs `start ... half`, see Automation.hpp).

usage: half_scale_check.py <relive binary> <dir with the COPIES of the games' data, as <dir>/ae and <dir>/ao> <out dir> <spec json>
spec: [{"name":..., "game":"ae|ao", "level":..., "path":N, "rect":[l,t,r,b], "kind":"door|well", "extra":[x,...] }]
Writes <out>/<name>_x<x>_{standing,after_up}.png, the dumps, and prints a table.
"""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from placement_rules import grid_xs_in, floors_at  # noqa

BIN, DATA, OUT, SPEC = sys.argv[1:5]
BIN, DATA_ROOT, OUT = os.path.abspath(BIN), os.path.abspath(DATA), os.path.abspath(OUT)
os.makedirs(OUT, exist_ok=True)
SUCCESS = {'ae': {114: 'door', 78: 'well local', 81: 'well express'}, 'ao': {156: 'door', 77: 'well local', 80: 'well express'}}


def find_camera(game, level, path, rect):
    j = json.load(open(os.path.join(DATA_ROOT, game, 'relive_data', game, 'levels', level, str(path), 'path.json')))['map']
    for c in j['cameras']:
        for o in c['map_objects']:
            b = o['base']
            if [b['top_left_x'], b['top_left_y'], b['bottom_right_x'], b['bottom_right_y']] == rect:
                return c['name'], j['collisions']
    raise SystemExit('no object at %s' % rect)


def run_one(game, level, path, cam, x, y, name, walk_from=None):
    shot1 = os.path.join(OUT, '%s_x%d_standing.png' % (name, x))
    shot2 = os.path.join(OUT, '%s_x%d_after_up.png' % (name, x))
    before = os.path.join(OUT, '%s_x%d_before.json' % (name, x))
    after = os.path.join(OUT, '%s_x%d_after.json' % (name, x))
    script = os.path.join(OUT, '%s_x%d.txt' % (name, x))
    with open(script, 'w') as f:
        # A well takes Abe if he is in the air inside it, so he is started on the floor outside it and walks in (the bot's pilot walks him
        # cell by cell, which also shows the position can be reached by walking)
        start_x = walk_from if walk_from is not None else x
        walk = ['bot_do move %d walk' % x, 'wait_frames 10'] if walk_from is not None else []
        f.write('\n'.join(['timeout 120', 'start %s %s %s %d %d half' % (level, path, cam, start_x, y), 'wait_frames 40'] + walk + [
                           'dump_objects ' + before, 'screenshot ' + shot1, 'hold up 4', 'wait_frames 12',
                           'dump_objects ' + after, 'screenshot ' + shot2, 'quit']) + '\n')
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
    cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', '300', BIN]
    if game == 'ao':
        cmd.append('-AO')
    cmd.append('-automation=' + script)
    with open(script[:-4] + '.log', 'w') as log:
        rc = subprocess.run(cmd, cwd=os.path.join(DATA_ROOT, game), env=env, stdout=log, stderr=subprocess.STDOUT).returncode

    def abe(path_):
        try:
            for o in json.load(open(path_)):
                if o.get('type') == 'eAbe':
                    return o
        except (OSError, ValueError):
            pass
        return None
    return rc, abe(before), abe(after), shot1


def main():
    rows = []
    for spec in json.load(open(SPEC)):
        game, level, path, rect = spec['game'], spec['level'], spec['path'], spec['rect']
        cam, lines = find_camera(game, level, path, rect)
        cam = spec.get('camera', cam)
        l, t, r, b = rect
        is_ae = game == 'ae'
        xs = sorted(set(grid_xs_in(is_ae, 0.5, l - 26, r + 26)) | set(spec.get('extra', [])))
        inside = set(grid_xs_in(is_ae, 0.5, l, r))
        for x in xs:
            # the floor inside the rectangle (Abe's position is what the lookup tests), else the nearest one above or below
            floors = floors_at(lines, 0.5, x, t, b) or floors_at(lines, 0.5, x, t - 40, b + 40)
            if not floors:
                rows.append((spec['name'], x, 'no background floor at this x in the path json', '', '', '', ''))
                continue
            # a well takes him as soon as he is falling inside it, so he starts on the floor itself; the rest start 2 above it and land
            y = int(round(floors[0])) - 2
            edge = max(xs) if spec.get('walk_from') == 'right' else min(xs)
            walk_from = (edge if x != edge else None) if spec['kind'] == 'well' else None
            rc, ab, af, shot = run_one(game, level, path, cam, x, y, spec['name'], walk_from)
            mot = SUCCESS[game].get(af['motion'] if af else None)
            rows.append((spec['name'], x, 'in' if l <= x <= r else 'out', 'on grid' if x in set(grid_xs_in(is_ae, 0.5, x, x)) else 'OFF grid',
                         'rc=%d' % rc, 'before: x=%s y=%s scale=%s motion=%s vel_y=%s' % ((ab or {}).get('x'), (ab or {}).get('y'), (ab or {}).get('sprite_scale'), (ab or {}).get('motion'), (ab or {}).get('vel_y')),
                         'after up: motion=%s (%s) floor y=%s shot=%s' % ((af or {}).get('motion'), mot or 'not used', floors[0], os.path.basename(shot))))
    for row in rows:
        print(' | '.join(str(v) for v in row))


main()
