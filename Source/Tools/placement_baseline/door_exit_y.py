#!/usr/bin/env python3
"""Documents why the "bottom on the floor" option for doors was rejected (PLACEMENT_REVIEW.md section 1). Abe's y when he comes out of a door is a ray from the door TLV's top to its bottom
(AE Abe.cpp:7127, AO Abe.cpp:9185): a ray whose length is the TLV's height, so moving a door's bottom changes the cut of the hit (up to length/256). This models what Abe's exit y would be with the
bottom on the floor (the converted data of that version) against the original's, and lists the doors where the whole number part differs: 380 of 452 AE and 102 of 137 AO. The data is no longer
rewritten, so run it against the original data twice to see nothing differ. Measurement only.

usage: door_exit_y.py <original data dir (has ae/ and ao/)> <converted data dir (has ae/ and ao/)>
"""
import glob, json, os, sys

orig, placed = sys.argv[1:3]
FLOOR_CEIL_WALLS = {1.0: ('floor', 'ceiling', 'wall_left', 'wall_right'), 0.5: ('background_floor', 'background_ceiling', 'background_wall_left', 'background_wall_right')}


def cast(lines, types, x, y0, y1):
    """Collisions::Raycast's fixed point: 24.8 endpoints, t cut by an integer division, y = start + diff * t / 256."""
    best = None
    for l in lines:
        if l['line_type'] not in types:
            continue
        ax, ay, bx, by = l['x'], l['y'], l['w'], l['h']
        dx, dy = 0, y1 - y0
        ex, ey = bx - ax, by - ay
        den = dx * ey - dy * ex
        if den == 0:
            continue
        t = ((ax - x) * ey - (ay - y0) * ex) / den
        u = ((ax - x) * dy - (ay - y0) * dx) / den
        if 0 <= t <= 1 and 0 <= u <= 1 and (best is None or t < best[0]):
            best = (t, u)
    if best is None:
        return None
    t256 = int(best[0] * 256)
    return y0 + (dy * t256) / 256.0


total = {'ae': 0, 'ao': 0}
differ = {'ae': [], 'ao': []}
for game in ('ae', 'ao'):
    for f in sorted(glob.glob(os.path.join(placed, game, 'relive_data', game, 'levels', '*', '*', 'path.json'))):
        rel = os.path.relpath(f, os.path.join(placed, game, 'relive_data', game))
        g = os.path.join(orig, game, 'relive_data', game, rel)
        if not os.path.exists(g):
            continue
        pm, om = json.load(open(f))['map'], json.load(open(g))['map']
        lines = pm['collisions']
        odoors = {o['base']['id']['guid']: o for c in om['cameras'] for o in c.get('map_objects', []) if o['tlv_type'] == 'door'}
        for c in pm['cameras']:
            for o in c.get('map_objects', []):
                if o['tlv_type'] != 'door':
                    continue
                oo = odoors.get(o['base']['id']['guid'])
                if not oo:
                    continue
                scale = 0.5 if o.get('scale') == 'half' else 1.0
                res = []
                for d in (oo, o):
                    b = d['base']
                    x = b['top_left_x'] + (b['bottom_right_x'] - b['top_left_x']) // 2
                    res.append(cast(lines, FLOOR_CEIL_WALLS[scale], x, b['top_left_y'], b['bottom_right_y']))
                total[game] += 1
                if res[0] is not None and res[1] is not None and int(res[0]) != int(res[1]):
                    differ[game].append((rel.split(os.sep)[0], rel.split(os.sep)[1], o['base']['id']['guid'][:10], res))
for game in ('ae', 'ao'):
    print(game, total[game], 'doors,', len(differ[game]), 'where the whole number part of the exit y differs')
    for d in differ[game][:12]:
        print('  ', d)
