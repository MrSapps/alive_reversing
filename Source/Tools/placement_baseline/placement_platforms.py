#!/usr/bin/env python3
"""For every floor-standing row the static lines miss but the game stood on a line (needs_dynamic), finds which moving thing it stands on,
and checks every 'agree' row's numbers. Measurement only.

usage: placement_platforms.py <game data dir> <ae|ao> <spawn dump dir> <out dir>

Platforms looked for (a path's dynamic lines are made by these objects, not stored in the path json):
  trap_door  TLV rectangle l,t,r,b: the line is at the rectangle's top (the dump's TrapDoor object y is 83 lower: its sprite), so the object
             stands on it if its x is in l..r and its y is the top (within 1).
  lift_point the platform line is either 2 below the LiftPoint object's y (AO: object 338 -> line 340) or at the TLV rectangle's top (AE:
             rect top 120, slog y 119.97); the object's x must be inside the TLV rectangle either way.
  slam_door  (AE) a slammed door's line: its TLV rectangle's top.
Rows that match nothing are listed as UNEXPLAINED.
'agree' is checked to a tolerance of TOL; the distribution of (game y - hit y) is printed: the game keeps positions in 16.16 fixed point and a
raycast's hit y is cut to a multiple of 1/32, so 459.9688 (= 460 - 1/32) is the same hit.
"""
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import placement_buckets as pb  # noqa


TLVS = {}


def load_tlvs(data_dir, game):
    import glob, json
    for f in glob.glob(os.path.join(data_dir, 'relive_data', game, 'levels', '*', '*', 'path.json')):
        parts = f.split(os.sep)
        with open(f) as fh:
            m = json.load(fh)['map']
        TLVS[(parts[-3], int(parts[-2]))] = [(o['tlv_type'], o['base']['id']['guid'], (o['base']['top_left_x'], o['base']['top_left_y'], o['base']['bottom_right_x'] - o['base']['top_left_x'], o['base']['bottom_right_y'] - o['base']['top_left_y'])) for c in m['cameras'] for o in c['map_objects'] if o['tlv_type'] in ('lift_point', 'trap_door', 'slam_door')]


def platforms_for(rows, level, path):
    result = []
    # from the path json too: a lift or door whose object was not made by the camera loads of the dump is still there to stand on in the game
    for kind, tid, (x, y, w, h) in TLVS.get((level, path), []):
        result.append((kind + ' TLV (line at its top)', tid, (x, y, w, h), x, x + w, y))
    for (lv, p, tid, oid), r in rows.items():
        if lv != level or p != path or r['x'] == '-':
            continue
        x, y, w, h = [int(v) for v in r['tlv_rect_xywh'].split(',')]
        if r['tlv_type'] == 'trap_door' and r['class'] == 'TrapDoor':
            result.append(('trap_door', tid, (x, y, w, h), x, x + w, y))
        elif r['tlv_type'] == 'lift_point' and r['class'].endswith('LiftPoint'):
            # AO: the platform is 2 below the LiftPoint object (its y is where the lift's own position is); AE: at the TLV rectangle's top
            result.append(('lift_point (line 2 below the object y)', tid, (x, y, w, h), x, x + w, float(r['y']) + 2))
            result.append(('lift_point (line at the TLV top)', tid, (x, y, w, h), x, x + w, y))
        elif r['tlv_type'] == 'slam_door':
            result.append(('slam_door', tid, (x, y, w, h), x, x + w, y))
    return result


def main():
    data_dir, game, dump_dir, out_dir = sys.argv[1:5]
    is_ae = game == 'ae'
    pb.IS_AE[0] = is_ae
    os.makedirs(out_dir, exist_ok=True)
    lines, rows = pb.load(data_dir, game, dump_dir)
    load_tlvs(data_dir, game)
    groups = collections.defaultdict(list)
    for key, r in rows.items():
        groups[(r['tlv_type'], r['class'])].append(r)
    out = []
    table = []
    unexplained = []
    diffs = collections.Counter()
    xdiffs = collections.Counter()
    outside = []
    agree_total = 0
    for (t, cl), rs in sorted(groups.items()):
        items = [(r, float(r['x']), float(r['y'])) for r in rs if r['x'] != '-']
        if not items or not any(r['on_line'] != '-1' for r, _, _ in items):
            continue
        score, desc, counts, byv = pb.fit_floor(is_ae, items, lines)
        if not (counts['agree'] >= 0.5 * len(items)):
            continue
        for r, gx, gy, hit in byv.get('agree', []):
            agree_total += 1
            diffs[round(gy - hit[1], 4)] += 1
            if abs(gy - hit[1]) > pb.TOL:
                outside.append((t, r['level'], r['tlv_id']))
        for r, gx, gy, hit in byv.get('needs_dynamic', []):
            path = int(r['tlv_id'][1:3], 16)
            found = []
            for kind, tid, rect, left, right, ytop in platforms_for(rows, r['level'], path):
                if left <= gx <= right and abs(gy - ytop) <= 1.0:
                    found.append((kind, tid, rect, round(gy - ytop, 3)))
            table.append((t, cl, r['level'], path, r['camera'], r['tlv_id'], r['tlv_rect_xywh'], gx, gy, found))
            if not found:
                unexplained.append(table[-1])
    with open(os.path.join(out_dir, game + '_needs_dynamic_platforms.tsv'), 'w') as f:
        f.write('type\tclass\tlevel\tpath\tcamera\ttlv_id\trect_xywh\tgame_x\tgame_y\tplatform_kind\tplatform_tlv_id\tplatform_rect_xywh\tgame_y_minus_platform_line_y\n')
        for t, cl, lv, p, cam, tid, rect, gx, gy, found in table:
            if found:
                for kind, ptid, prect, d in found:
                    f.write('\t'.join(str(v) for v in (t, cl, lv, p, cam, tid, rect, gx, gy, kind, ptid, '%d,%d,%d,%d' % prect, d)) + '\n')
            else:
                f.write('\t'.join(str(v) for v in (t, cl, lv, p, cam, tid, rect, gx, gy, 'UNEXPLAINED', '', '', '')) + '\n')
    by = collections.Counter()
    for t, cl, lv, p, cam, tid, rect, gx, gy, found in table:
        by[(t, found[0][0] if found else 'UNEXPLAINED')] += 1
    out.append('%s: needs_dynamic rows by type and the platform found: %s' % (game, dict(by)))
    out.append('rows with more than one candidate platform: %d' % sum(1 for r in table if len(r[-1]) > 1))
    out.append('UNEXPLAINED rows: %d' % len(unexplained))
    for t, cl, lv, p, cam, tid, rect, gx, gy, found in unexplained:
        out.append('  UNEXPLAINED %s %s path %s cam %s %s rect %s game (%s,%s)' % (t, lv, p, cam, tid, rect, gx, gy))
    out.append('agree rows over all floor types: %d; game y minus the hit y, distribution: %s; outside tolerance %.2f: %d' % (agree_total, dict(sorted(diffs.items())), pb.TOL, len(outside)))
    for o in outside:
        out.append('  outside tolerance: %s %s %s' % o)
    with open(os.path.join(out_dir, game + '_platforms_summary.txt'), 'w') as f:
        f.write(__doc__ + '\n' + '\n'.join(out) + '\n')
    print('\n'.join(out))


main()


# ---- the creation order check -----------------------------------------------------------------------------------------------------------
# A floor ray hits a trap door's or a lift's line only if that thing was made before the object, i.e. its TLV id is lower (same path). With every
# trap door and lift counted as a platform line at the top of its rectangle, only the lower ids, the prediction of every floor row's y is checked.
def order_check(data_dir, game, dump_dir):
    import json
    is_ae = game == 'ae'
    pb.IS_AE[0] = is_ae
    lines, rows = pb.load(data_dir, game, dump_dir)
    load_tlvs(data_dir, game)

    def extra(row):
        path = int(row['tlv_id'][1:3], 16)
        extra_lines = []
        for kind, tid, (x, y, w, h) in TLVS.get((row['level'], path), []):
            if kind not in ('trap_door', 'lift_point') or tid >= row['tlv_id']:
                continue
            extra_lines.append({'x': x, 'y': y, 'w': x + w, 'h': y, 'line_type': 'dynamic_collision'})
            extra_lines.append({'x': x, 'y': y, 'w': x + w, 'h': y, 'line_type': 'background_dynamic_collision'})
        return extra_lines

    pb_lines = {k: [dict(l) for l in v] for k, v in lines.items()}
    groups = collections.defaultdict(list)
    for key, r in rows.items():
        groups[(r['tlv_type'], r['class'])].append(r)
    report = []
    for (t, cl), rs in sorted(groups.items()):
        items = [(r, float(r['x']), float(r['y'])) for r in rs if r['x'] != '-']
        if not items or not any(r['on_line'] != '-1' for r, _, _ in items):
            continue
        score0, desc0, counts0, _ = pb.fit_floor(is_ae, items, pb_lines)
        score1, desc1, counts1, byv1 = pb.fit_floor(is_ae, items, pb_lines, extra)
        if counts1['agree'] < 0.5 * len(items):
            continue
        report.append('%-14s %-26s static only: %s | with the lower-id platforms: %s  (%s)' % (t, cl, dict(counts0), dict(counts1), desc1))
    return report
