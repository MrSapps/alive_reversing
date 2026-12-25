#!/usr/bin/env python3
"""bake_moves.py <dir of bot_moves files> <levels dir of the converted data> <out>: one table of what the game did with each hop, step off a floor and running jump
of every path (the script command bot_moves, Bot/World/MoveProbe.hpp), for bot_moves_from. Left out: what ends on the same floor with nothing on it to be
jumped over (he walks there), and what does not end on his feet. A line: <h|o|r><l|r> <from x> <from y> <f|b> <to x> <to y> <f|b> <s: lands standing, p: pulls
himself up> <where a running jump takes off> <turns>."""
import glob, json, os, re, sys

JUMPED = ('mine', 'uxb', 'moving_bomb', 'timed_mine', 'rolling_ball', 'death_drop', 'meat_saw', 'electric_wall', 'trap_door', 'lift_point', 'foot_switch', 'invisible_switch', 'bee_nest', 'slam_door')
src, levels, out = sys.argv[1:4]
rows_all = kept_all = 0
with open(out, 'w') as o:
    for f in sorted(glob.glob(os.path.join(src, '*.txt'))):
        level, path = re.match(r'(.*)_(\d+)\.txt$', os.path.basename(f)).groups()
        floors = [tuple(map(int, m)) for m in re.findall(r'^floor\d+ [fb]g x (-?\d+)\.\.(-?\d+) y (-?\d+)', open(f[:-4] + '.nav').read(), re.M)]
        things = [c['base'] for cam in json.load(open(os.path.join(levels, level, path, 'path.json')))['map']['cameras'] for c in cam.get('map_objects', []) if c['tlv_type'] in JUMPED]
        def same_floor(x1, y1, x2, y2):
            for a, b, y in floors:
                if a <= min(x1, x2) and max(x1, x2) <= b and abs(y - y1) <= 4 and abs(y - y2) <= 4:
                    return not any(t['bottom_right_x'] >= min(x1, x2) and t['top_left_x'] <= max(x1, x2) and abs((t['top_left_y'] + t['bottom_right_y']) / 2 - y) < 60 for t in things)
            return False
        rows = []
        for l in open(f):
            m = re.match(r'(hop|off|runjump) (left|right) (-?\d+),(-?\d+) (half|full) -> (stands|pulls up) (-?\d+),(-?\d+) (half|full) turns (\d+) takes off (-?\d+)', l)
            rows_all += 1
            if m and not same_floor(int(m[3]), int(m[4]), int(m[7]), int(m[8])):
                scale = {'half': 'b', 'full': 'f'}
                rows.append(' '.join([m[1][0] + m[2][0], m[3], m[4], scale[m[5]], m[7], m[8], scale[m[9]], m[6][0], m[11], m[10]]))
        kept_all += len(rows)
        o.write('path %s/%s\n' % (level, path) + ''.join(r + '\n' for r in rows))
print('%d moves made, %d kept' % (rows_all, kept_all))
