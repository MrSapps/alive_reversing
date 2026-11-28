#!/usr/bin/env python3
"""Scripts Abe through doors in the game and compares where he comes out with the model (placement_rules.door_exit). Measurement only.

usage: door_exit_check.py <relive binary> <dir with ae/ and ao/ data copies> <spawn dump dir (final)> <out dir> <ae|ao> [<per class>]
Doors are chosen to cover each door type, both scales (of the door) and both exit directions, plus every door whose target has no floor under it
(the ray misses). Abe is started on the floor at the door (at the scale the door asks for: the door does not look at his scale, the target door's
type and scale set his scale on the way out), up is held, and when the target camera is loaded his position and scale are read.
"""
import collections
import glob
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import placement_buckets as pb  # noqa
from placement_rules import door_exit, segment_hit, RAY_HITS, snap_world  # noqa

BIN, ROOT, DUMP, OUT, GAME = sys.argv[1:6]
PER = int(sys.argv[6]) if len(sys.argv) > 6 else 2
# The original (unplaced) data: the model of where Abe comes out is the original game's rule on the original rectangle, to be compared with the placed levels in the game
ORIG = os.path.abspath(sys.argv[7]) if len(sys.argv) > 7 else None
# 'neighbour': Abe is started one grid position beside the door instead of at it, on the same floor: with the door's rectangle one grid position wide he must not be able to use it
NEIGHBOUR = len(sys.argv) > 8 and sys.argv[8] == 'neighbour'
BIN, ROOT, DUMP, OUT = [os.path.abspath(a) for a in (BIN, ROOT, DUMP, OUT)]
IS_AE = GAME == 'ae'
DATA = os.path.join(ROOT, GAME)
os.makedirs(OUT, exist_ok=True)
pb.IS_AE[0] = IS_AE


def main():
    paths = {}
    for f in glob.glob(os.path.join(DATA, 'relive_data', GAME, 'levels', '*', '*', 'path.json')):
        p = f.split(os.sep)
        paths[(p[-3], int(p[-2]))] = json.load(open(f))['map']
    orig_paths = {}
    if ORIG:
        for f in glob.glob(os.path.join(ORIG, GAME, 'relive_data', GAME, 'levels', '*', '*', 'path.json')):
            p = f.split(os.sep)
            orig_paths[(p[-3], int(p[-2]))] = json.load(open(f))['map']
    doors = {}
    orig_doors = {}
    for (lv, p), m in orig_paths.items():
        for c in m['cameras']:
            for o in c['map_objects']:
                if o['tlv_type'] == 'door':
                    orig_doors[(lv, p, str(c['name']), o['door_id'])] = o
    for (lv, p), m in paths.items():
        for c in m['cameras']:
            for o in c['map_objects']:
                if o['tlv_type'] == 'door':
                    doors[(lv, p, str(c['name']), o['door_id'])] = o
    lines, rows = pb.load(DATA, GAME, DUMP)
    door_obj = {}
    for (lv, p, tid, oid), r in rows.items():
        if r['tlv_type'] == 'door' and r['class'].endswith('Door') and r['x'] != '-':
            door_obj[tid] = (float(r['x']), float(r['y']), r['camera'])
    cands = collections.defaultdict(list)
    for (lv, p, cam, did), o in sorted(doors.items()):
        tid = o['base']['id']['guid']
        tgt = doors.get((o['next_level'], o['next_path'], str(o['next_camera']), o['target_door_id']))
        if tgt is None or tid not in door_obj or o.get('start_state', 'open') != 'open':
            continue
        mtgt = orig_doors.get((o['next_level'], o['next_path'], str(o['next_camera']), o['target_door_id']), tgt)
        ex, ey, hit = door_exit(IS_AE, mtgt, (orig_paths or paths)[(o['next_level'], o['next_path'])]['collisions'], o['next_level'])
        key = ('RAY MISS' if not hit else '', o['door_type'], o['scale'], o['exit_direction'], tgt['door_type'], tgt['scale'])
        cands[key].append((lv, p, cam, did, o, tgt, (ex, ey, hit)))
    chosen = []
    for key, lst in sorted(cands.items()):
        seen_levels = set()
        for c in lst:
            if c[0] not in seen_levels and len([1 for x in chosen if x[0] == key]) < PER:
                chosen.append((key, c))
                seen_levels.add(c[0])
    only = os.environ.get('DOOR_ONLY')
    if only:
        # lv/path/door id,...: exactly these doors (to run again the ones a movie hid the exit of, with a longer wait)
        wanted = set(only.split(','))
        chosen = [(key, c) for key, lst in sorted(cands.items()) for c in lst if '%s/%s/%s' % (c[0], c[1], c[3]) in wanted or '%s/%s/%s/%s' % (c[0], c[1], c[2], c[3]) in wanted]
    after_wait = int(os.environ.get('DOOR_AFTER_WAIT', '200'))
    table = []
    for key, (lv, p, cam, did, o, tgt, model) in chosen:
        tid = o['base']['id']['guid']
        dx, dy, _ = door_obj[tid]
        scale = 0.5 if o['scale'] == 'half' else 1.0
        # the floor at the door: the door object is 12 * scale above it (plus a level hack): use the ray's hit
        l, t, rr, bb = o['base']['top_left_x'], o['base']['top_left_y'], o['base']['bottom_right_x'], o['base']['bottom_right_y']
        floor = segment_hit(lines[(lv, p)], RAY_HITS[scale] + (RAY_HITS[1.5 - scale] if not IS_AE else ()), dx, t, dx, t + 4000)
        if not floor:
            table.append((key, lv, p, cam, did, 'no floor under the door at x=%s' % dx, '', ''))
            continue
        name = '%s_%s_%s_c%s_d%s%s' % (GAME, lv, p, cam, did, '_beside' if NEIGHBOUR else '')
        if NEIGHBOUR:
            dx = dx + (13 if scale == 0.5 else 25)
        before = os.path.join(OUT, name + '_before.json')
        after = os.path.join(OUT, name + '_after.json')
        state = os.path.join(OUT, name + '_state.json')
        script = os.path.join(OUT, name + '.txt')
        half = ' half' if scale == 0.5 else ''
        with open(script, 'w') as f:
            f.write('\n'.join(['timeout %s' % os.environ.get('DOOR_TIMEOUT', '120'), 'draw %s' % os.environ.get('DOOR_DRAW', '0'), 'start %s %s %s %d %d%s' % (lv, p, cam, int(dx), int(floor[1]) - 2, half), 'wait_frames 40',
                               'dump_objects ' + before, 'hold up 4',
                               # the door takes a while (enter animation, wipe, the camera loading, the exit animation)
                               ] + (['wait_frames 300'] if NEIGHBOUR else ['wait_until camera %s %s %s' % (o['next_level'], o['next_path'], o['next_camera']), 'wait_frames %s' % os.environ.get('DOOR_PRE_WAIT', '150'), 'wait_until in_game', 'wait_frames %d' % after_wait]) + [ 'dump_objects ' + after, 'dump_state ' + state, 'quit']) + '\n')
        env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
        cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', str(int(os.environ.get('DOOR_TIMEOUT', '120')) + 180), BIN] + (['-AO'] if not IS_AE else []) + ['-automation=' + script]
        with open(script[:-4] + '.log', 'w') as log:
            rc = subprocess.run(cmd, cwd=DATA, env=env, stdout=log, stderr=subprocess.STDOUT).returncode

        def abe(p_):
            try:
                for ob in json.load(open(p_)):
                    if ob.get('type') == 'eAbe':
                        return ob
            except (OSError, ValueError):
                pass
            return None
        a0, a1 = abe(before), abe(after)
        table.append((key, lv, p, cam, did, 'rc=%d' % rc, 'before (%s,%s) motion %s' % ((a0 or {}).get('x'), (a0 or {}).get('y'), (a0 or {}).get('motion')),
                      'after (%s,%s) scale %s | model (%s,%s) hit=%s | target %s' % ((a1 or {}).get('x'), (a1 or {}).get('y'), (a1 or {}).get('sprite_scale'), model[0], model[1], model[2], tgt['door_type'] + '/' + tgt['scale'])))
    with open(os.path.join(OUT, GAME + '_door_exit_table.txt'), 'w') as f:
        for row in table:
            f.write(' | '.join(str(v) for v in row) + '\n')
            print(' | '.join(str(v) for v in row))


main()
