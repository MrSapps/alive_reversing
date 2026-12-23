#!/usr/bin/env python3
"""Puts every (TLV type, object class) of the spawn dump into one bucket, by fitting a rule to what the game did. Measurement only.

usage: placement_buckets.py <game data dir> <ae|ao> <spawn dump dir> <out dir>

Buckets, per type and class (the class matters: a TLV makes children too):
  no_position   the object has no position of its own (a controller, a spawner, a well/hoist TLV that makes no object...)
  fixed_offset  x and y are the rectangle's left/middle/right and top/bottom plus a constant (per sprite scale): the rule, and how many
                rows follow it. Rows that don't are listed.
  floor         y comes from a raycast at spawn. Every candidate (anchor x, ray down n or along the diagonal, floor / wall masks)
                is fitted against the static lines of the path json; the best rule and its counts are given: agree (the game's y is the hit's),
                needs_dynamic (the game stood it on a line the static lines miss), no_line_either, other (y differs), and the rows of each.
  unmodelled    nothing fits well enough (< 90 % of rows): listed as "rule not yet modelled".
The "Why" of an unmodelled type is what the fit and the survey show (some file:line from reading the constructor, the rest not re-read): a lead, not a rule.
Tolerance for 'agree': |game y - hit y| <= 0.13 (one row is 0.125 off, on a slope) (the game keeps y in 16.16 fixed point: a hit's y is cut to 1/32: 459.9688 for 460).
"""
import collections
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from placement_rules import segment_hit, snap_world  # noqa

IS_AE = [True]

TOL = 0.13
FG = ('floor', 'dynamic_collision')
BG = ('background_floor', 'background_dynamic_collision')
FG_W = ('floor', 'dynamic_collision', 'wall_left', 'wall_right')
BG_W = ('background_floor', 'background_dynamic_collision', 'background_wall_left', 'background_wall_right')
FG_ALL = ('floor', 'ceiling', 'wall_left', 'wall_right')
BG_ALL = ('background_floor', 'background_ceiling', 'background_wall_left', 'background_wall_right')
MASKS = {'floor (fg for full scale, bg for half)': (FG, BG), 'floor+walls (by scale)': (FG_W, BG_W), 'floor+ceiling+walls (by scale)': (FG_ALL, BG_ALL),
         'fg floor whatever the scale': (FG, FG), 'fg or bg floor': (FG + BG, FG + BG)}


# Why a type stays 'rule not yet modelled' (what is known, not a rule). Keyed by (tlv type, class without the AO:: prefix).
REASONS = {
    ('boom_machine', 'BoomMachinePipe'): 'child of the BoomMachine, at its x -17.5/+42.5 and y -30 (BoomMachine.cpp:55-58), not of the rectangle',
    ('door_flame', 'FlameSparks'): 'child of the DoorFlame, made at the flame (DoorFlame.cpp:346)',
    ('greeter', 'MotionDetector'): 'child of the Greeter (Greeter.cpp), at the Greeter',
    ('motion_detector', 'MotionDetector'): 'its position comes from the TLV, which stores a sweep; the laser follows it',
    ('motion_detector', 'MotionDetectorLaser'): 'child of the MotionDetector, its y 24 under it',
    ('door', 'Door'): 'modelled by placement_doors.py (Door::SetDoorPosition, Door.cpp:261-360): mid x snapped, ray down, -12 * scale, level hacks',
    ('slig_bound_left', 'Slig'): 'the Slig is made from the matching Slig TLV (same slig bound id; Factory.cpp:2228-2234 AE), so it follows the Slig rule applied to that TLV, not to the bound',
    ('slig_bound_right', 'Slig'): 'same as slig_bound_left',
    ('flying_slig', 'FlyingSlig'): 'flies: placed at the first end of the track line its diagonal hits (FlyingSlig.cpp:209-222), not on the floor',
    ('bat', 'Bat'): 'flies along a track line: at the hit line\'s first end (Bat.cpp:42-57)',
    ('moving_bomb', 'MovingBomb'): 'hangs on a track line / flies: at the TLV and the line the game finds on a diagonal',
    ('sling_mudokon', 'SlingMudokon'): 'on a track line, like MovingBomb',
    ('paramite_web_line', 'ParamiteWebLine'): 'a web line: its length and place come from the TLV fields, not the rectangle alone',
    ('lift_point', 'LiftPoint'): 'a lift: its place comes from the TLV fields (the platform and its rope length), not the rectangle alone',
    ('lift_point', 'Rope'): 'the lift\'s rope, from the lift',
    ('pull_ring_rope', 'PullRingRope'): 'rope length comes from the TLV fields',
    ('pull_ring_rope', 'Rope'): 'the pull ring rope\'s rope, from the ring',
    ('drill', 'Drill'): 'a drill: its place depends on the TLV\'s fields and direction (121 of 181 are left + 12, top)',
    ('falling_item', 'FallingItem'): 'a falling item: the TLV gives where it hangs (y -10, -1, 0 by scale)',
    ('fleech', 'Fleech'): 'a ray down 40 explains 117 of 189 (the awake ones); the asleep, hanging and wall ones follow other code (Fleech.cpp:100-143)',
    ('glukkon', 'Glukkon'): 'Glukkon ctor placement not modelled (14 instances, 10 at left + 12, top + 19.8)',
    ('glukkon_switch', 'GlukkonSwitch'): 'a switch the Glukkon uses: place from TLV fields',
    ('security_door', 'SecurityDoor'): 'place from TLV fields',
    ('status_light', 'StatusLight'): 'place is left+12, top+12 (198 of 319); the others are offset by the link to a door or switch (StatusLight.cpp)',
    ('trap_door', 'TrapDoor'): 'AE: x mid, y top + 83 (full) / + 41 (half) (a drawing offset, TrapDoor.cpp); AO: the same family with other offsets',
    ('dove', 'Dove'): 'a flock: place from TLV fields',
    ('meat_saw', 'MeatSaw'): 'hangs from its track: place from TLV fields',
    ('mudokon', 'Particle'): 'a particle made by the Mudokon TLV, not placed',
    ('main_menu_controller', 'Menu'): 'the menu, not placed from the level data',
}


def load(data_dir, game, dump_dir):
    lines = {}
    for f in glob.glob(os.path.join(data_dir, 'relive_data', game, 'levels', '*', '*', 'path.json')):
        parts = f.split(os.sep)
        with open(f) as fh:
            lines[(parts[-3], int(parts[-2]))] = json.load(fh)['map']['collisions']
    rows = {}
    for f in sorted(glob.glob(os.path.join(dump_dir, game + '_*.tsv'))):
        with open(f) as fh:
            header = fh.readline().rstrip('\n').split('\t')
            for line in fh:
                r = dict(zip(header, line.rstrip('\n').split('\t')))
                path = int(r['tlv_id'][1:3], 16)
                key = (r['level'], path, r['tlv_id'], r['object_id'])
                rows.setdefault(key, r)
    return lines, rows


def anchors(r):
    x, y, w, h = [int(v) for v in r['tlv_rect_xywh'].split(',')]
    sc = 0.5 if float(r['scale']) == 0.5 else 1.0
    xs = {'left': x, 'mid': x + w // 2, 'right': x + w}
    # many constructors end with MapFollowMe(true), which snaps x to the grid (BaseAliveGameObject.cpp:1094-1100, AO 882)
    for k in list(xs):
        xs['snap(' + k + ')'] = snap_world(IS_AE[0], sc, xs[k])
    return xs, {'top': y, 'bottom': y + h, 'mid': y + h // 2}, (x, y, w, h)


def fit_fixed(items):
    """items: (row, gx, gy). Returns (xrule, yrule, nfit) for the best anchors with a constant residual per scale, or None."""
    best = None
    for xa in ('left', 'mid', 'right', 'snap(left)', 'snap(mid)', 'snap(right)'):
        for ya in ('top', 'bottom', 'mid'):
            by_scale = collections.defaultdict(collections.Counter)
            for r, gx, gy in items:
                ax, ay, _ = anchors(r)
                by_scale[r['scale']][(round(gx - ax[xa], 3), round(gy - ay[ya], 3))] += 1
            fit = sum(c.most_common(1)[0][1] for c in by_scale.values())
            rule = {s: c.most_common(1)[0][0] for s, c in by_scale.items()}
            if best is None or fit > best[3]:
                best = (xa, ya, rule, fit)
    return best


def fit_floor(is_ae, items, lines, extra_lines=None):
    """Best ray rule against the static lines. Returns (description, verdict counts, rows by verdict)."""
    best = None
    for xa, xo, snap in (('left', 0, False), ('left', 12, False), ('mid', 0, False), ('left', 0, True), ('left', 12, True), ('mid', 0, True), ('right', 0, False)):
        for ray in [('down', n) for n in (1, 10, 24, 30, 37, 40, 48, 50, 60, 75, 100, 200)] + [('diagonal', 0)]:
            for mname, masks in MASKS.items():
                counts = collections.Counter()
                rows = collections.defaultdict(list)
                for r, gx, gy in items:
                    ax, ay, (x, y, w, h) = anchors(r)
                    scale = 0.5 if float(r['scale']) == 0.5 else 1.0
                    mask = masks[1] if scale == 0.5 else masks[0]
                    lns = lines.get((r['level'], int(r['tlv_id'][1:3], 16)), [])
                    if extra_lines:
                        lns = lns + extra_lines(r)
                    px = ax[xa] + xo
                    expect_x = snap_world(IS_AE[0], scale, px) if snap else px
                    if ray[0] == 'down':
                        hit = segment_hit(lns, mask, px, y, px, y + ray[1])
                    else:
                        hit = segment_hit(lns, mask, x, y, x + w, y + h)
                    on = r['on_line'] == '1'
                    if hit is not None and abs(hit[1] - gy) <= TOL and abs(expect_x - gx) <= TOL:
                        v = 'agree'
                    elif hit is None and on:
                        v = 'needs_dynamic'
                    elif hit is None and not on:
                        v = 'no_line_either'
                    else:
                        v = 'other'
                    counts[v] += 1
                    rows[v].append((r, gx, gy, hit))
                score = counts['agree'] + 0.3 * counts['no_line_either']
                if best is None or score > best[0]:
                    best = (score, '%s%+d%s x, ray %s %s, mask %s' % (xa, xo, ' (snapped to the grid)' if snap else '', ray[0], ray[1] or '', mname), counts, rows)
    return best


def main():
    data_dir, game, dump_dir, out_dir = sys.argv[1:5]
    is_ae = game == 'ae'
    IS_AE[0] = is_ae
    os.makedirs(out_dir, exist_ok=True)
    lines, rows = load(data_dir, game, dump_dir)
    groups = collections.defaultdict(list)
    for key, r in rows.items():
        groups[(r['tlv_type'], r['class'])].append(r)
    out = []
    tsv = []
    for (t, cl), rs in sorted(groups.items()):
        if all(r['x'] == '-' for r in rs):
            out.append('%-26s %-26s n=%-4d no_position' % (t, cl, len(rs)))
            tsv.append((t, cl, len(rs), 'no_position', '', '', ''))
            continue
        items = [(r, float(r['x']), float(r['y'])) for r in rs if r['x'] != '-']
        xa, ya, rule, fit = fit_fixed(items)
        floorish = any(r['on_line'] != '-1' for r, _, _ in items)
        score, desc, counts, byv = fit_floor(is_ae, items, lines)
        floor_ok = counts['agree'] + counts['no_line_either'] + counts['needs_dynamic'] >= 0.9 * len(items) and counts['agree'] >= 0.5 * len(items)
        # a floor type is reported by its ray even if its rows happen to share one offset
        if floor_ok and (floorish or fit < 0.9 * len(items)):
            out.append('%-26s %-26s n=%-4d floor: %s; %s' % (t, cl, len(rs), desc, ', '.join('%s %d' % kv for kv in sorted(counts.items()))))
            for v in ('other', 'needs_dynamic'):
                for r, gx, gy, hit in byv.get(v, [])[:200]:
                    out.append('      %s: %s path %d cam %s %s rect %s game (%s,%s) static %s' % (v, r['level'], int(r['tlv_id'][1:3], 16), r['camera'], r['tlv_id'], r['tlv_rect_xywh'], gx, gy, hit))
            tsv.append((t, cl, len(rs), 'floor', desc, dict(counts), ''))
        elif fit >= 0.9 * len(items):
            d = 'x = %s, y = %s, offsets %s' % (xa, ya, ', '.join('scale %s: (%s, %s)' % (s_, v[0], v[1]) for s_, v in sorted(rule.items())))
            bad = [r for r, gx, gy in items if (round(gx - anchors(r)[0][xa], 3), round(gy - anchors(r)[1][ya], 3)) != rule[r['scale']]]
            out.append('%-26s %-26s n=%-4d fixed_offset: %s; %d rows follow it, %d do not' % (t, cl, len(rs), d, len(items) - len(bad), len(bad)))
            for r in bad[:25]:
                out.append('      mismatch: %s path %d cam %s %s rect %s game (%s,%s)' % (r['level'], int(r['tlv_id'][1:3], 16), r['camera'], r['tlv_id'], r['tlv_rect_xywh'], r['x'], r['y']))
            tsv.append((t, cl, len(rs), 'fixed_offset', d, len(items) - len(bad), len(bad)))
        else:
            why = REASONS.get((t, cl.replace('AO::', '')), 'no reason recorded yet')
            out.append('%-26s %-26s n=%-4d unmodelled (best fixed fit %d of %d; best floor fit: %s, %s): rule not yet modelled. Why: %s' % (t, cl, len(rs), fit, len(items), desc, ', '.join('%s %d' % kv for kv in sorted(counts.items())), why))
            tsv.append((t, cl, len(rs), 'unmodelled', '', fit, len(items)))
    with open(os.path.join(out_dir, game + '_buckets.txt'), 'w') as f:
        f.write(__doc__ + '\n' + '\n'.join(out) + '\n')
    print('\n'.join(l for l in out if not l.startswith('      ')))


if __name__ == "__main__":
    main()
