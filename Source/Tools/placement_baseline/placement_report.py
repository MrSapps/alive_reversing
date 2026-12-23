#!/usr/bin/env python3
"""THIS IS A MEASUREMENT TOOL FOR ONE ROUND, in Python on purpose. The rules belong in the converter / shared
data_conversion code, so the editor and the converter can share them (REFACTOR_PLAN.md, stage 8); do not grow this
into the placement implementation. It only reports what today's rules do.

Notes: AbeStart makes no object in the spawn dump (Abe exists before a camera loads), which is fine. The AE/AO credits and
menu levels hold only controller TLVs and cannot be started by the harness; the report lists what the dump does not cover.

Findings recorded 2026-11-28 (see also Source/Tools/editor/PLACEMENT_SURVEY.md, the addendum):
 (a) every paramite with no line is a surprise_web / slightly_higher_spawn_surprise_web entrance and every patrol paramite is on a
     floor (AE 48 patrol / 36 web, AO 23 / 20), so the static-vs-game list has them as no_line_either;
 (b) no object in either game is usable from two floor heights, and every brew machine, boom machine, hand stone and work wheel with a
     floor covers exactly one grid position.
A start can also make objects of another path of the level (19 AE rows); a TLV's own path is the first byte of its id, which is what is used.

The interaction table and the conversion report: what today's rules do with every object of the original levels.
Measures only; nothing here changes a rule.

usage: placement_report.py <game data dir (has relive_data)> <ae|ao> <spawn dump dir (run_spawn_dump.sh's)> <out dir>

Writes <out>/<game>_interaction_table.tsv, <game>_interaction_summary.txt (objects Abe uses by standing in them: doors,
wells, hand stones...), <game>_floor_standing.tsv and <game>_floor_standing_summary.txt (where the spawn rule puts what
stands on the floor, from the spawn dump, and what is not on a line).
"""
import collections
import glob
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from placement_rules import *  # noqa

# Abe.cpp:2461-2600 (AE), AliveLibAO/Abe.cpp:3600-3680 (AO): what his "up" looks up at his own position
USED_BY_STANDING = {
    True: ['door', 'well_local', 'well_express', 'hand_stone', 'movie_hand_stone', 'boom_machine', 'work_wheel', 'brew_machine'],
    False: ['door', 'well_local', 'well_express', 'hand_stone', 'movie_hand_stone', 'bell_song_stone', 'demo_playback_stone', 'boom_machine'],
}


def load_paths(data_dir, game):
    paths = {}
    for f in sorted(glob.glob(os.path.join(data_dir, 'relive_data', game, 'levels', '*', '*', 'path.json'))):
        parts = f.split(os.sep)
        level, path_id = parts[-3], parts[-2]
        with open(f) as fh:
            m = json.load(fh)['map']
        paths[(level, int(path_id))] = {
            'lines': m['collisions'],
            'objects': [o for c in m['cameras'] for o in c['map_objects']],
            'camera_of': {o['base']['id']['guid']: c['name'] for c in m['cameras'] for o in c['map_objects']},
        }
    return paths


def load_dump(dump_dir, game):
    """(level, path, tlv id) -> first line of the dump as a dict, and how many were seen with differing results."""
    rows = {}
    differing = set()
    for f in sorted(glob.glob(os.path.join(dump_dir, game + '_*.tsv'))):
        with open(f) as fh:
            header = fh.readline().rstrip('\n').split('\t')
            for line in fh:
                row = dict(zip(header, line.rstrip('\n').split('\t')))
                # A start can also make objects of another path of the level (the path was still the old one while the
                # camera loaded); a TLV's own path is the first byte of its id
                row['start_path'] = row['path']
                row['path'] = str(int(row['tlv_id'][1:3], 16))
                key = (row['level'], int(row['path']), row['tlv_id'], row['object_id'])
                if key in rows:
                    a, b = rows[key], row
                    if any(a[k] != b[k] for k in ('x', 'y', 'on_line', 'frame1_x', 'frame1_y', 'frame1_on_line')):
                        differing.add(key)
                else:
                    rows[key] = row
    return rows, differing


def fmt(v):
    return ('%g' % v) if isinstance(v, float) else str(v)


def interaction_table(paths, dump, is_ae):
    doors_by_id = {}
    for (level, path_id), p in paths.items():
        for o in p['objects']:
            if o['tlv_type'] == 'door':
                doors_by_id[(level, path_id, o['door_id'])] = o
    dump_door = {}
    for (level, path_id, tlv_id, _), row in dump.items():
        if row['tlv_type'] == 'door' and row['class'].endswith('Door'):
            dump_door[(level, path_id, tlv_id)] = row

    rows = []
    for (level, path_id), p in sorted(paths.items()):
        for o in p['objects']:
            if o['tlv_type'] not in USED_BY_STANDING[is_ae]:
                continue
            l, t, r, b = tlv_rect(o)
            scale = scale_of(o)
            grid = grid_size(scale)
            xs = grid_xs_in(is_ae, scale, l, r)
            # Which of Abe's scales can use it: a well wants his scale to be the TLV's (Abe.cpp:2490, 2866-2895); the others do not look at
            # it, so he can stand on the foreground floor (full scale) or the background floor (half scale) inside the rectangle
            # (AO trial and hub doors and hand stones on a background floor are like that)
            abe_scales = [scale] if o['tlv_type'] in ('well_local', 'well_express') else [1.0, 0.5]
            positions = []
            for sc in abe_scales:
                for x in grid_xs_in(is_ae, sc, l, r):
                    for y in floors_at(p['lines'], sc, x, t, b):
                        positions.append((x, y, sc))
            row = {'level': level, 'path': path_id, 'type': o['tlv_type'], 'id': o['base']['id']['guid'],
                   'rect': '%d,%d,%d,%d' % (l, t, r, b), 'w': r - l, 'h': b - t, 'scale': scale, 'grid_xs': xs,
                   'floor_positions': positions}
            # One cell: one grid x in it, grid-1 wide (inclusive: a full cell), and 24 tall (half scale rectangles are 24 tall too)
            row['one_cell'] = len(xs) == 1 and r - l == grid - 1 and b - t == 24
            row['usable_xs'] = sorted({(x, sc) for x, _, sc in positions})
            row['camera'] = p['camera_of'].get(o['base']['id']['guid'], '?')
            if o['tlv_type'] == 'door':
                d = dump_door.get((level, path_id, o['base']['id']['guid']))
                if d:
                    dx, dy = float(d['frame1_x']) if d['frame1_x'] != '-' else float(d['x']), float(d['frame1_y']) if d['frame1_y'] != '-' else float(d['y'])
                    row['door_object'] = (dx, dy)
                    # NearDoorIsOpen (AE Abe.cpp:7789): |dx| < 15, |dy| < 20 of the door object
                    row['uses_from'] = [(x, y, sc) for (x, y, sc) in positions if abs(x - dx) < 15 and abs(y - dy) < 20]
                    row['lines_up_on_x'] = sorted({x for x, _, _ in row['uses_from']})
                target = doors_by_id.get((o['next_level'], o['next_path'], o['target_door_id']))
                if target:
                    ex, ey, hit = door_exit(is_ae, target, paths[(o["next_level"], o["next_path"])]["lines"], o["next_level"])
                    row['exit'] = (ex, ey, hit)
                    row['exit_scale'] = scale_of(target)
                else:
                    row['exit'] = None
            rows.append(row)
    return rows


def write_interaction(rows, out_prefix):
    cols = ['level', 'path', 'camera', 'type', 'id', 'rect', 'w', 'h', 'scale', 'one_cell', 'grid_xs', 'usable_xs', 'floor_positions', 'door_object', 'uses_from', 'lines_up_on_x', 'exit']
    with open(out_prefix + '_interaction_table.tsv', 'w') as f:
        f.write('\t'.join(cols) + '\n')
        for r in rows:
            f.write('\t'.join(json.dumps(r.get(c, '-')) if isinstance(r.get(c, '-'), (list, tuple)) else fmt(r.get(c, '-')) for c in cols) + '\n')
    by_type = collections.defaultdict(list)
    for r in rows:
        by_type[r['type']].append(r)
    with open(out_prefix + '_interaction_summary.txt', 'w') as f:
        f.write('Objects Abe uses by standing in them, with today\'s rules (see placement_rules.py).\n')
        f.write('one cell = exactly one grid x in the rectangle, grid-1 wide (24 at full scale, 12 at half) and 24 tall (rectangles are 24 tall at half scale too).\nAlso counted: rectangles that hold exactly one grid x whatever their size.\n\n')
        for t, rs in sorted(by_type.items()):
            one = [r for r in rs if r['one_cell']]
            f.write('%s: %d instances, %d exactly one cell, %d not (%d hold exactly one grid x, %d exactly one grid x with a floor under it)\n' % (t, len(rs), len(one), len(rs) - len(one), sum(1 for r in rs if len(r['grid_xs']) == 1), sum(1 for r in rs if len(r['usable_xs']) == 1)))
            f.write('  sizes (w x h): %s\n' % ', '.join('%dx%d:%d' % (w, h, n) for (w, h), n in collections.Counter((r['w'], r['h']) for r in rs).most_common()))
            f.write('  grid positions in the rectangle: %s\n' % ', '.join('%d:%d' % (k, v) for k, v in sorted(collections.Counter(len(r['grid_xs']) for r in rs).items())))
            f.write('  with no floor to stand on inside it: %d\n' % sum(1 for r in rs if not r['floor_positions']))
            if t == 'door':
                f.write('  door object not in the dump: %d; no position Abe can use it from (|dx|<15,|dy|<20): %d; more than one: %d\n' % (
                    sum(1 for r in rs if 'door_object' not in r), sum(1 for r in rs if 'door_object' in r and not r['uses_from']),
                    sum(1 for r in rs if len(r.get('lines_up_on_x', [])) > 1)))
                f.write('  target door not found: %d\n' % sum(1 for r in rs if r.get('exit') is None))
                f.write('  exit has no floor under it (stays at the top of the rectangle): %d\n' % sum(1 for r in rs if r.get('exit') and not r['exit'][2]))
            for r in rs:
                if not r['one_cell']:
                    f.write('    exception: %s path %s camera %s %s rect %s (%dx%d, scale %s, %d grid x, usable x with a floor: %s)\n' % (r['level'], r['path'], r['camera'], r['id'], r['rect'], r['w'], r['h'], fmt(r['scale']), len(r['grid_xs']), r['usable_xs']))
            f.write('\n')


PLACED_CLASS = {'slig': 'Slig', 'paramite': 'Paramite', 'greeter': 'Greeter', 'crawling_slig': 'CrawlingSlig', 'mine': 'Mine',
                'mudokon': 'Mudokon', 'scrab': 'Scrab'}  # (AO's are AO::Slig and so on, except Mine, which both games share)
FLOOR_STANDING_CLASS_NOTE = 'objects with a collision line (BaseAliveGameObject): the spawn dump says on_line'


def floor_standing(dump, out_prefix):
    entries = [(k, r) for k, r in dump.items() if r['on_line'] != '-1' and r['x'] != '-']
    with open(out_prefix + '_floor_standing.tsv', 'w') as f:
        f.write('level\tpath\ttlv_id\ttlv_type\tclass\trect_xywh\tx\ty\ton_line\tframe1\tframe1_x\tframe1_y\tframe1_on_line\tdy_from_rect_top\tdy_from_rect_bottom\n')
        for (level, path_id, tlv_id, _), r in sorted(entries):
            x, y, w, h = r['tlv_rect_xywh'].split(',')[0:4]
            fy = float(r['frame1_y']) if r['frame1_y'] != '-' else float(r['y'])
            top, bottom = int(y), int(y) + int(h)
            f.write('\t'.join([level, str(path_id), tlv_id, r['tlv_type'], r['class'], r['tlv_rect_xywh'], r['x'], r['y'], r['on_line'], r['frame1'], r['frame1_x'], r['frame1_y'], r['frame1_on_line'], fmt(fy - top), fmt(fy - bottom)]) + '\n')
    per_type = collections.defaultdict(list)
    for _, r in entries:
        per_type[r['tlv_type']].append(r)
    with open(out_prefix + '_floor_standing_summary.txt', 'w') as f:
        f.write('Objects that can stand on a collision line (from the spawn dump: the constructor, then a frame later).\n')
        f.write('Static lines only is not exact: lines of lifts and trap doors made earlier in the same camera load count too.\n')
        f.write('"off a line" = alive a frame later and standing on no line: needs a lift or trap door, falls, or is flying/hanging by design.\n\n')
        for t, rs in sorted(per_type.items()):
            alive = [r for r in rs if r['frame1'] == 'alive']
            on0 = sum(1 for r in rs if r['on_line'] == '1')
            on1 = sum(1 for r in alive if r['frame1_on_line'] == '1')
            off = [r for r in alive if r['frame1_on_line'] != '1']
            f.write('%s (%s): %d, on a line at construction %d, a frame later: %d on a line, %d off a line, %d gone\n' % (
                t, rs[0]['class'], len(rs), on0, on1, len(off), len(rs) - len(alive)))
            for r in off[:40]:
                f.write('    off a line: %s path %s %s rect %s at (%s,%s)\n' % (r['level'], r['path'], r['tlv_id'], r['tlv_rect_xywh'], r['frame1_x'], r['frame1_y']))
            if len(off) > 40:
                f.write('    ... %d more in the tsv\n' % (len(off) - 40))
        f.write('\n')


def static_vs_game(paths, dump, is_ae, out_prefix):
    """For each type that casts its own ray at spawn: that ray against the path json's static lines, and what the game did."""
    rows = []
    for (level, path_id, tlv_id, _), r in sorted(dump.items()):
        if r['x'] == '-' or r['tlv_type'] not in SPAWN_RAYS[is_ae]:
            continue
        # the objects a TLV makes besides its own (a motion detector and its laser, a particle) have another class
        if r['class'] != PLACED_CLASS[r['tlv_type']] and r['class'] != 'AO::' + PLACED_CLASS[r['tlv_type']]:
            continue
        x, y, w, h = [int(v) for v in r['tlv_rect_xywh'].split(',')]
        scale = 0.5 if float(r['scale']) == 0.5 else 1.0
        lines = paths[(level, path_id)]['lines']
        res = static_spawn(is_ae, r['tlv_type'], (x, y, x + w, y + h), scale, lines)
        if res is None:
            continue
        sx, sy = res
        game_on = r['on_line'] == '1'
        gy = float(r['y'])
        if sy is not None and game_on and abs(sy - gy) <= 1:
            verdict = 'agree'
        elif sy is None and game_on:
            verdict = 'NEEDED_DYNAMIC_LINE'
        elif sy is not None and not game_on:
            verdict = 'static_hit_game_missed'
        elif sy is not None and game_on:
            verdict = 'different_y'
        else:
            verdict = 'no_line_either'
        rows.append((level, path_id, r['camera'], tlv_id, r['tlv_type'], r['class'], '%d,%d,%d,%d' % (x, y, w, h), r['x'], r['y'], r['on_line'], fmt(sx), 'none' if sy is None else fmt(float(sy)), verdict))
    with open(out_prefix + '_static_vs_game.tsv', 'w') as f:
        f.write('level\tpath\tstart_camera\ttlv_id\ttlv_type\tclass\trect_xywh\tgame_x\tgame_y\tgame_on_line\tstatic_x\tstatic_y\tverdict\n')
        for row in rows:
            f.write('\t'.join(str(v) for v in row) + '\n')
    # one line per object (a neighbour load repeats it)
    seen = {}
    for row in rows:
        seen.setdefault(row[:4] + (row[5],), row)
    by_type = collections.defaultdict(lambda: collections.defaultdict(list))
    for row in seen.values():
        by_type[row[4]][row[12]].append(row)
    with open(out_prefix + '_static_vs_game_summary.txt', 'w') as f:
        f.write('Each floor-standing type\'s own spawn ray (placement_rules.SPAWN_RAYS: the constructor\'s call) against the STATIC lines of the\n')
        f.write('path json, compared with what the game did (dump, as constructed). NEEDED_DYNAMIC_LINE: the game put it on a line and the\n')
        f.write('static lines miss: a lift, trap door or other made-at-run-time line was there. Flying and hanging things are not listed.\n\n')
        for t, verdicts in sorted(by_type.items()):
            f.write('%s: %s\n' % (t, ', '.join('%s %d' % (k, len(v)) for k, v in sorted(verdicts.items()))))
            for k in ('NEEDED_DYNAMIC_LINE', 'static_hit_game_missed', 'different_y'):
                for row in verdicts.get(k, []):
                    f.write('    %s: %s path %s cam %s %s rect %s game (%s,%s) static y %s\n' % (k, row[0], row[1], row[2], row[3], row[6], row[7], row[8], row[11]))
            for row in verdicts.get('no_line_either', [])[:60]:
                f.write('    no_line_either: %s path %s cam %s %s rect %s game (%s,%s)\n' % (row[0], row[1], row[2], row[3], row[6], row[7], row[8]))
        f.write('\n')


def main():
    data_dir, game, dump_dir, out_dir = sys.argv[1:5]
    is_ae = game == 'ae'
    os.makedirs(out_dir, exist_ok=True)
    paths = load_paths(data_dir, game)
    dump, differing = load_dump(dump_dir, game)
    prefix = os.path.join(out_dir, game)
    write_interaction(interaction_table(paths, dump, is_ae), prefix)
    floor_standing(dump, prefix)
    static_vs_game(paths, dump, is_ae, prefix)
    with open(prefix + '_floor_standing_summary.txt', 'a') as f:
        f.write('Objects whose lines differ between the cameras that loaded them (neighbour loads): %d of %d\n' % (len(differing), len(dump)))
    print('%s: %d paths, %d dump objects, %d differ between loads' % (game, len(paths), len(dump), len(differing)))


main()
