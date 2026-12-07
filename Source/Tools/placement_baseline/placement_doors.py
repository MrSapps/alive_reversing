#!/usr/bin/env python3
"""Door object placement: the model of Door::SetDoorPosition (relive_lib/GameObjects/Door.cpp:261-360) against what the game made.
Measurement only.

usage: placement_doors.py <game data dir> <ae|ao> <spawn dump dir> <out dir>

The model: the ray goes down from (TLV middle x, TLV top) to the camera's bottom (not modelled: a long ray) against the floor, ceiling and
wall lines of the door's scale (fg for full, bg for half; AO tries the other scale if that misses); x = the hit's x snapped to the grid
(AE SnapToXGrid_AE; AO camera relative), y = hit y - 12 * scale + the level hack (Barracks and Barracks_Ender 14 * scale unless overlay 108,
Bonewerkz and Bonewerkz_Ender 10 * scale) + the TLV's door offsets. y is compared to within 1 (see TOLD).
"""
import collections
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import placement_buckets as pb  # noqa
from placement_rules import segment_hit, snap_world, RAY_HITS  # noqa


TOLD = 1.1


def main():
    data_dir, game, dump_dir, out_dir = sys.argv[1:5]
    is_ae = game == 'ae'
    pb.IS_AE[0] = is_ae
    os.makedirs(out_dir, exist_ok=True)
    lines, rows = pb.load(data_dir, game, dump_dir)
    doors = {}
    for f in glob.glob(os.path.join(data_dir, 'relive_data', game, 'levels', '*', '*', 'path.json')):
        parts = f.split(os.sep)
        for c in json.load(open(f))['map']['cameras']:
            for o in c['map_objects']:
                if o['tlv_type'] == 'door':
                    doors[(parts[-3], int(parts[-2]), o['base']['id']['guid'])] = (o, c['name'], c['y'])
    out = []
    table = []
    stats = collections.Counter()
    diffs = collections.Counter()
    below = []
    by_level_hack = collections.defaultdict(collections.Counter)
    for (level, path, tid, oid), r in sorted(rows.items()):
        if r['tlv_type'] != 'door' or not r['class'].endswith('Door') or r['x'] == '-':
            continue
        o, camname, cell_y = doors[(level, path, tid)]
        b = o['base']
        l, t, rr, bb = b['top_left_x'], b['top_left_y'], b['bottom_right_x'], b['bottom_right_y']
        scale = 0.5 if float(r['scale']) == 0.5 else 1.0
        midx = l + (rr - l) // 2
        gx, gy = float(r['x']), float(r['y'])
        hit = None
        used = scale
        for sc in ([scale] if is_ae else [scale, 1.5 - scale]):
            hit = segment_hit(lines[(level, path)], RAY_HITS[sc], midx, t, midx, t + 4000)
            if hit:
                used = sc
                break
        if not hit:
            table.append((level, path, camname, tid, 'static ray misses (needs a dynamic line, or ends below the camera)', gx, gy, '', ''))
            stats['no_static_hit'] += 1
            continue
        if is_ae:
            mx = snap_world(True, scale, int(hit[0]))
        else:
            mx = snap_world(False, scale, int(hit[0]))
        gh = 260 if is_ae else 480
        if hit[1] > (cell_y + 1) * gh:
            below.append((level, path, camname, tid, hit[1], (cell_y + 1) * gh))
        base_y = hit[1] - 12 * scale
        hack_applies = 0
        if level in ('barracks', 'barracks_ender'):
            hack_applies = 14 * scale
        elif level in ('bonewerkz', 'bonewerkz_ender'):
            hack_applies = 10 * scale
        offx, offy = o.get('door_offset_x', 0), o.get('door_offset_y', 0)
        my = base_y + hack_applies + offy
        my0 = base_y + offy
        mx += offx
        okx = abs(mx - gx) <= 0.1
        # y: the game's hit on a sloping floor is not exactly at the middle x (the hit is made before the x is snapped, in fixed point), so
        # up to a pixel is allowed; the distribution of the differences is reported
        oky = abs(my - gy) <= TOLD
        oky0 = abs(my0 - gy) <= TOLD
        if okx and (oky or oky0):
            diffs[round(min(abs(my - gy), abs(my0 - gy)) * 8) / 8] += 1
        if okx and oky:
            stats['agree'] += 1
            by_level_hack[level]['with hack' if hack_applies else 'no hack in this level'] += 1
        elif okx and oky0 and hack_applies:
            stats['agree_without_the_level_hack'] += 1
            by_level_hack[level]['hack NOT applied (overlay 108?)'] += 1
            table.append((level, path, camname, tid, 'agrees without the level hack (overlay 108)', gx, gy, mx, my))
        else:
            stats['mismatch'] += 1
            table.append((level, path, camname, tid, 'MISMATCH', gx, gy, mx, my))
    with open(os.path.join(out_dir, game + '_doors_vs_model.tsv'), 'w') as f:
        f.write('level\tpath\tcamera\ttlv_id\tverdict\tgame_x\tgame_y\tmodel_x\tmodel_y\n')
        for row in table:
            f.write('\t'.join(str(v) for v in row) + '\n')
    out.append('%s doors: %s' % (game, dict(stats)))
    out.append('|game y - model y| (to 1/8), rows within tolerance %.1f: %s' % (TOLD, dict(sorted(diffs.items()))))
    out.append('per level, rows by hack: %s' % {k: dict(v) for k, v in by_level_hack.items() if any('hack' in kk for kk in v)})
    out.append('doors whose floor is below their own camera cell (ray ends at the camera bottom: AE Door.cpp:278-282, +120 in AO): %d (the dump shows them placed, so the floor is inside what the ray covers or the camera cell is taller than the model says): %s' % (len(below), below[:10]))
    for row in table:
        if row[4].startswith('MISMATCH') or row[4].startswith('static'):
            out.append('  %s %s path %s cam %s %s game (%s,%s) model (%s,%s)' % ((row[4].split(' ')[0],) + row[:3] + row[3:4] + row[5:]))
    with open(os.path.join(out_dir, game + '_doors_summary.txt'), 'w') as f:
        f.write(__doc__ + '\n' + '\n'.join(out) + '\n')
    print('\n'.join(out[:60]))


main()
