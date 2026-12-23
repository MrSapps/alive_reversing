#!/usr/bin/env python3
"""Objects placed in the editor end up in the game where the editor says. Opt-in tool (needs the converted game data and the editor and engine binaries; nothing here is in ctest).

usage: placed_objects_in_game.py <relive-editor> <relive-editor-automation-cli> <relive binary> <converted data dir (has ae/ and ao/)> <ae|ao> <work dir> [<only these types, comma separated>]

For each level that holds the placed types, a real converted path of it gets a few lines of its own added (a slope, and a stretch with no floor), is opened in the editor (offscreen,
through the automation socket) and every placed type is added at full and at half scale (from a real object of the type as the template) at a few positions: over a flat floor, a
background floor, a slope, a trap door, a lift, the start of a floor line and where there is no floor. Each is added a little off and then moved to the position, as a drag does. The editor's
answer for each (rectangle, Placement::StandingOf, flag) is recorded, the path is saved, put in a symlinked copy of the data and run in the game with spawn_record on every camera that has
one of the objects. The table says, per type, how many agree: x and y the same (y to the game's fixed point), a floor found by the editor where the game put the thing on a line, and no floor in
the editor where it did not. Doors: the level's adjustments and the TLV's offsets are added to the editor's number.
"""
import collections
import glob
import json
import os
import subprocess
import sys
import time

EDITOR, CLI, GAME_BIN, DATA, GAME, WORK = sys.argv[1:7]
ONLY = sys.argv[7].split(',') if len(sys.argv) > 7 else None
EDITOR, CLI, GAME_BIN, DATA, WORK = [os.path.abspath(a) for a in (EDITOR, CLI, GAME_BIN, DATA, WORK)]
IS_AE = GAME == 'ae'
GRID = (375, 260) if IS_AE else (1024, 480)
PLACED = ['slig', 'slog', 'scrab', 'paramite', 'mudokon', 'mine', 'uxb', 'slurg', 'lever', 'crawling_slig', 'greeter', 'work_wheel', 'mine_car', 'slam_door', 'fleech', 'glukkon', 'status_light', 'door']
LEVELS_DIR = os.path.join(DATA, GAME, 'relive_data', GAME, 'levels')
os.makedirs(WORK, exist_ok=True)
ENV = dict(os.environ, QT_QPA_PLATFORM='offscreen', ASAN_OPTIONS='detect_leaks=0', QT_FORCE_STDERR_LOGGING='1')


def load_paths():
    paths = {}
    for f in glob.glob(os.path.join(LEVELS_DIR, '*', '*', 'path.json')):
        p = f.split(os.sep)
        paths[(p[-3], int(p[-2]))] = json.load(open(f))
    return paths


def objects_of(path):
    return [(c, o) for c in path['map']['cameras'] for o in c.get('map_objects', [])]


def plan(paths):
    """The levels to use: those that cover the most types, with a template for each type and the best path of each level."""
    holds = collections.defaultdict(lambda: collections.defaultdict(list))
    for (level, pid), path in paths.items():
        for _, o in objects_of(path):
            if o['tlv_type'] in PLACED:
                holds[level][o['tlv_type']].append(o)
    need = set(t for L in holds.values() for t in L)
    if ONLY:
        need &= set(ONLY)
    chosen = []
    while need:
        best = max(holds, key=lambda L: len(need & set(holds[L])))
        types = sorted(need & set(holds[best]))
        chosen.append((best, types, {t: holds[best][t][0] for t in types}))
        need -= set(types)
    return chosen


def best_path(paths, level):
    def score(item):
        (lv, pid), path = item
        lines = path['map']['collisions']
        objs = [o['tlv_type'] for _, o in objects_of(path)]
        return ('trap_door' in objs) + ('lift_point' in objs) + any(l['line_type'] == 'background_floor' for l in lines) + 0.001 * len(lines)
    return max(((k, v) for k, v in paths.items() if k[0] == level), key=score)


def named(path, x, y):
    """Whether the camera that holds the point has a name (an image: only those can be started)."""
    for c in path['map']['cameras']:
        if c['x'] == x // GRID[0] and c['y'] == y // GRID[1]:
            return bool(str(c.get('name', '')).strip())
    return False


def floors(path, kind):
    return [l for l in path['map']['collisions'] if l['line_type'] == kind and l['y'] == l['h'] and l['w'] - l['x'] >= 80 and named(path, (l['x'] + l['w']) // 2, l['y'] - 12) and named(path, l['x'] + 2, l['y'] - 12)]


SYNTHETIC = [  # (kind, dy of the left end, dy of the right end, label), x from the cell's left + 30 to + 230
    ('floor', 60, 90, 'slope'),
    ('background_floor', 120, 150, 'slope'),
    ('floor', 190, 190, 'synthetic flat floor'),
    ('background_floor', 235, 235, 'synthetic flat floor'),
]


def synthetic_lines(cell, dy):
    cx, cy = cell['x'] * GRID[0], cell['y'] * GRID[1]
    return [{'x': cx + 30, 'y': cy + dy + a, 'w': cx + 230, 'h': cy + dy + b, 'line_type': kind, 'previous': -1, 'next': -1, 'line_length': 200} for kind, a, b, _ in SYNTHETIC]


def free_cell(path):
    """A named camera cell and a vertical offset where the synthetic lines (a slope and a flat floor of each scale) have nothing of the path within 40 px, and no line is on the right of them:
    a place for them and for 'no floor' (at cx + 300)."""
    # (only the lines a thing can stand on count; walls and ceilings in the way change nothing the editor and the game do not both see)
    lines = [l for l in path['map']['collisions'] if l['line_type'] in ('floor', 'background_floor')]
    for c in path['map']['cameras']:
        if not str(c.get('name', '')).strip():
            continue
        for dy in range(0, max(1, GRID[1] - 260 + 1), 40):
            ok = True
            for l in synthetic_lines(c, dy):
                for m in lines:
                    if max(m['x'], m['w']) > l['x'] - 40 and min(m['x'], m['w']) < l['w'] + 40 and min(m['y'], m['h']) < max(l['y'], l['h']) + 40 and max(m['y'], m['h']) > min(l['y'], l['h']) - 40:
                        ok = False
            cx, cy = c['x'] * GRID[0], c['y'] * GRID[1]
            if ok and not any(max(m['x'], m['w']) > cx + 260 and min(m['x'], m['w']) < cx + 400 and cy - 100 < m['y'] < cy + GRID[1] + 300 for m in lines):
                return c, dy
    return None


def positions(path, cell, scale):
    """(label, x of the middle, y of the top) for each kind of place a thing can be put."""
    kind = 'floor' if scale == 'full' else 'background_floor'
    result = []
    fl = floors(path, kind)
    if fl:
        mid = max(fl, key=lambda l: l['w'] - l['x'])
        result.append(('flat floor', (mid['x'] + mid['w']) // 2, mid['y'] - 12))
        left = min(fl, key=lambda l: l['x'])
        result.append(('start of a floor line', left['x'] + 2, left['y'] - 12))
        result.append(('map edge (x = 1)', 1, left['y'] - 12))
    if cell:
        c, dy = cell
        cx, cy = c['x'] * GRID[0], c['y'] * GRID[1]
        for k, a, b, label in SYNTHETIC:
            if k == kind:
                result.append((label, cx + 130, cy + dy + (a + b) // 2 - 12))
        result.append(('no floor', cx + 320, cy + 20))
    for _, o in objects_of(path):
        b = o['base']
        if o['tlv_type'] == 'trap_door' and (o.get('scale') == 'half') == (scale == 'half') and named(path, b['top_left_x'] + (b['bottom_right_x'] - b['top_left_x']) // 2, b['top_left_y'] - 12):
            result.append(('trap door', b['top_left_x'] + (b['bottom_right_x'] - b['top_left_x']) // 2, b['top_left_y'] - 12))
            break
    for _, o in objects_of(path):
        b = o['base']
        if o['tlv_type'] == 'lift_point' and o.get('is_start_point') and (o.get('scale', 'full') == 'half') == (scale == 'half') and named(path, b['top_left_x'] + (b['bottom_right_x'] - b['top_left_x']) // 2, b['top_left_y'] - 12):
            result.append(('lift', b['top_left_x'] + (b['bottom_right_x'] - b['top_left_x']) // 2, b['top_left_y'] - 12))
            break
    return result


class Editor:
    def __init__(self):
        self.sock = 'placed-%d-%d' % (os.getpid(), time.time())
        self.proc = subprocess.Popen([EDITOR, '--automation-socket=' + self.sock, '--recovery-dir=' + os.path.join(WORK, 'recovery'), '--autosave-delay-ms=99999999'], env=ENV, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            r = self.call({'cmd': 'ping'}, retry=False)
            if r and r.get('ok'):
                return
            time.sleep(0.3)
        raise RuntimeError('editor did not start')

    def call(self, cmd, retry=True):
        r = subprocess.run([CLI, '--socket', self.sock, '--send', json.dumps(cmd)], capture_output=True, text=True, timeout=120)
        try:
            return json.loads(r.stdout)
        except Exception:
            return None

    def close(self):
        self.call({'cmd': 'close'}, retry=False)
        try:
            self.proc.wait(timeout=20)
        except Exception:
            self.proc.kill()


summary_extra = []


def run_level(level, types, templates, paths, summary):
    (lv, pid), path = best_path(paths, level)
    path = json.loads(json.dumps(path))
    cell = free_cell(path)
    if cell:
        path['map']['collisions'] += synthetic_lines(*cell)
    tag = '%s_%s_%d' % (GAME, level, pid)
    src = os.path.join(WORK, tag + '_in.json')
    json.dump(path, open(src, 'w'))
    ed = Editor()
    try:
        assert ed.call({'cmd': 'open_path', 'path': src}).get('result', {}).get('opened'), 'open failed'
        prefix = path['map']['cameras'][0]['map_objects'][0]['base']['id']['guid'][1:5] if path['map']['cameras'][0].get('map_objects') else '0101'
        for _, o in objects_of(path):
            prefix = o['base']['id']['guid'][1:5]
            break
        added = {}
        n = 0
        for scale in ('full', 'half'):
            pos = positions(path, cell, scale)
            for t in types:
                template = json.loads(json.dumps(templates[t]))
                holder = template if 'scale' in template else next((v for v in template.values() if isinstance(v, dict) and 'scale' in v), None)
                if holder is not None:
                    holder['scale'] = scale
                elif scale == 'half':
                    continue
                for label, x, y in pos:
                    n += 1
                    # (no guid: the model gives the object the id after all the path's others, as the Add object dialog's object gets)
                    r1 = ed.call({'cmd': 'add_object', 'object': template, 'x': x - 12 + 30, 'y': y - 9, 'width': 24, 'height': 24})
                    guid = r1['result']['guid']
                    r2 = ed.call({'cmd': 'move_object', 'guid': guid, 'dx': -30, 'dy': 9})
                    added[guid] = (t, scale, label)
        out = os.path.join(WORK, tag + '_out.json')
        ed.call({'cmd': 'save_path_as', 'path': out})
        items = ed.call({'cmd': 'get_scene_items'})['result']['items']
        shown = {i['guid']: i for i in items if i.get('kind') == 'map_object' and i.get('guid') in added}
    finally:
        ed.close()
    saved = json.load(open(out))
    cams = {}
    for c, o in objects_of(saved):
        if o['base']['id']['guid'] in added:
            cams[o['base']['id']['guid']] = c['name']
    # the game: a symlinked copy of the data with the saved path
    root = os.path.join(WORK, 'data_' + GAME)
    if not os.path.exists(root):
        subprocess.run(['cp', '-rs', os.path.join(DATA, GAME), root], check=True)
    target = os.path.join(root, 'relive_data', GAME, 'levels', level, str(pid), 'path.json')
    if os.path.islink(target) or os.path.exists(target):
        os.remove(target)
    json.dump(saved, open(target, 'w'))
    dump = os.path.join(WORK, tag + '_spawn.tsv')
    script = os.path.join(WORK, tag + '_spawn.txt')
    if os.path.exists(dump):
        os.remove(dump)
    with open(script, 'w') as f:
        f.write('\n'.join(['timeout 3000', 'draw 0', 'spawn_record ' + dump] + sum([['start %s %d %s' % (level, pid, c), 'wait_frames 1', 'spawn_snapshot'] for c in sorted(set(cams.values()), key=str) if str(c).strip()], []) + ['quit']) + '\n')
    subprocess.run(['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', GAME_BIN] + ([] if IS_AE else ['-AO']) + ['-automation=' + script], cwd=root, env=dict(ENV, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy'), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=3000)
    rows = {}
    if os.path.exists(dump):
        lines = open(dump).read().split('\n')
        header = lines[0].split('\t')
        for l in lines[1:]:
            if l:
                r = dict(zip(header, l.split('\t')))
                if r['tlv_id'] in added and r['class'] not in ('MotionDetector', 'MotionDetectorLaser') and 'frame1_x' in r:
                    rows.setdefault(r['tlv_id'], r)
    compare(added, shown, rows, saved, level, pid, summary, cams)
    if 'door' in templates:
        door_pairs(level, paths, templates['door'], summary_extra)


def install(saved, level, pid):
    """The symlinked copy of the data with the saved path in it; returns its root."""
    root = os.path.join(WORK, 'data_' + GAME)
    if not os.path.exists(root):
        subprocess.run(['cp', '-rs', os.path.join(DATA, GAME), root], check=True)
    target = os.path.join(root, 'relive_data', GAME, 'levels', level, str(pid), 'path.json')
    if os.path.islink(target) or os.path.exists(target):
        os.remove(target)
    json.dump(saved, open(target, 'w'))
    return root


def door_pairs(level, paths, template, report):
    """Abe through a pair of doors put in the editor (one in each of two cameras, each on a flat floor clear of everything else), through the same pair with the geometry of an original door (24
    tall, the bottom 5 below its floor), and with the bottoms on the floor (the rejected rule): where he comes out. The cut of the exit ray, which is what the bottom changes, decides his y."""
    found = None
    for (lv, pid), path in sorted(paths.items(), key=lambda kv: kv[0][1]):
        if lv != level:
            continue
        near = [o['base'] for _, o in objects_of(path) if o['tlv_type'] in ('door', 'trap_door', 'lift_point', 'slig', 'slog', 'scrab', 'paramite', 'fleech', 'mine', 'uxb', 'flying_slig', 'security_orb', 'greeter', 'glukkon', 'bat', 'meat_saw')]
        spots = []
        for c in path['map']['cameras']:
            if not str(c.get('name', '')).strip():
                continue
            cx, cy = c['x'] * GRID[0], c['y'] * GRID[1]
            for l in floors(path, 'floor'):
                x = max(l['x'] + 40, cx + 60)
                if x + 40 < min(l['w'], cx + GRID[0] - 40) and cy < l['y'] - 40 and l['y'] < cy + GRID[1] - 20 and not any(abs(d['top_left_x'] - x) < 80 and abs(d['top_left_y'] - l['y']) < 300 for d in near):
                    spots.append((c, x, l['y']))
                    break
        if len(spots) >= 2:
            found = (spots[0], spots[1], pid, path)
            break
    if not found:
        report.append('door pairs: no two cameras with a clear flat floor in the level')
        return
    (ca, ax, ay), (cb, bx, by), pid, path = found
    prefix = [o for _, o in objects_of(path)][0]['base']['id']['guid'][1:5]
    ids = ['{%s%04X-00000000-00000000-00000000}' % (prefix, 0xE100 + i) for i in range(2)]
    pair = []
    for x, y, did, tid, target in ((ax, ay, 70, 71, cb), (bx, by, 71, 70, ca)):
        t = json.loads(json.dumps(template))
        t.update({'scale': 'full', 'door_id': did, 'target_door_id': tid, 'next_level': level, 'next_path': pid, 'next_camera': int(target['name']), 'start_state': 'open', 'door_offset_x': 0, 'door_offset_y': 0})
        pair.append((x, y, t))
    src = os.path.join(WORK, 'pair_in.json')
    json.dump(path, open(src, 'w'))
    ed = Editor()
    try:
        assert ed.call({'cmd': 'open_path', 'path': src}).get('result', {}).get('opened')
        for (x, y, t), guid in zip(pair, ids):
            ed.call({'cmd': 'add_object', 'object': t, 'guid': guid, 'x': x - 12 + 30, 'y': y - 12 - 9, 'width': 24, 'height': 24})
            ed.call({'cmd': 'move_object', 'guid': guid, 'dx': -30, 'dy': 9})
        out = os.path.join(WORK, 'pair_saved.json')
        ed.call({'cmd': 'save_path_as', 'path': out})
        flagged = [i['placementProblem'] for i in ed.call({'cmd': 'get_scene_items'})['result']['items'] if i.get('guid') in ids]
    finally:
        ed.close()
    saved = json.load(open(out))
    rects = {o['base']['id']['guid']: o['base'] for _, o in objects_of(saved) if o['base']['id']['guid'] in ids}
    report.append('door pair: camera %s door at x %d on the floor at y %d, camera %s door at x %d on the floor at y %d; editor flags %s; editor rects (left, top, right, bottom) %s' % (ca['name'], ax, ay, cb['name'], bx, by, flagged, [(b['top_left_x'], b['top_left_y'], b['bottom_right_x'], b['bottom_right_y']) for b in rects.values()]))
    floor_of = {ids[0]: ay, ids[1]: by}
    for variant in ('editor', 'original geometry', 'bottom on the floor'):
        s2 = json.loads(json.dumps(saved))
        for _, o in objects_of(s2):
            guid = o['base']['id']['guid']
            if guid in ids:
                b = o['base']
                if variant == 'original geometry':
                    b['bottom_right_y'] = floor_of[guid] + 5
                    b['top_left_y'] = floor_of[guid] + 5 - 24
                elif variant == 'bottom on the floor':
                    b['bottom_right_y'] = floor_of[guid]
        root = install(s2, level, pid)
        base = os.path.join(WORK, 'pair_' + variant.replace(' ', '_'))
        for stale in glob.glob(base + '*.json'):
            os.remove(stale)
        with open(base + '.txt', 'w') as f:
            f.write('\n'.join(['timeout 300', 'start %s %d %s %d %d' % (level, pid, ca['name'], ax, ay - 2), 'wait_frames 40', 'hold up 10', 'wait_frames 40', 'hold confirm 60', 'wait_frames 20', 'wait_until in_game', 'wait_frames 80', 'dump_state ' + base + '.json', 'quit']) + '\n')
        subprocess.run([GAME_BIN] + ([] if IS_AE else ['-AO']) + ['-automation=' + base + '.txt'], cwd=root, env=dict(ENV, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy'), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
        try:
            d = json.load(open(base + '.json'))
            report.append('  %-20s Abe comes out in camera %s at (%s, %s) (the door he should come out of is in camera %s on the floor at y %d)' % (variant, d['camera'], d['controlled_character']['x'], d['controlled_character']['y'], cb['name'], by))
        except Exception as e:
            report.append('  %-20s no result (%s)' % (variant, e))


def compare(added, shown, rows, saved, level, pid, summary, cams):
    tlvs = {o['base']['id']['guid']: o for _, o in objects_of(saved)}
    # A type that never says it is on a line (a Slurg has its own line, a Mine is at a fixed offset) has no line to compare
    tracked = set(added[g][0] for g, r in rows.items() if r['on_line'] == '1')
    for guid, (t, scale, label) in added.items():
        s = shown.get(guid)
        r = rows.get(guid)
        entry = {'type': t, 'scale': scale, 'where': label, 'guid': guid}
        if not s or 'standing' not in s:
            entry['result'] = 'editor: no standing'
        elif not r and not str(cams.get(guid, '')).strip():
            entry['result'] = 'untestable: the camera has no image, so the game cannot start it'
        elif not r:
            entry['result'] = 'game: no object (not constructed)'
        else:
            st = s['standing']
            ex, ey = st['x'], st['yFixed'] / 65536.0
            if t == 'door':
                o = tlvs[guid]
                adj = 0.0
                if level in ('barracks', 'barracks_ender'):
                    adj = 14 * (0.5 if scale == 'half' else 1)
                elif level in ('bonewerkz', 'bonewerkz_ender'):
                    adj = 10 * (0.5 if scale == 'half' else 1)
                ex += o.get('door_offset_x', 0)
                ey += adj + o.get('door_offset_y', 0)
            gx, gy = float(r['x']), float(r['y'])
            on_line = r['on_line'] == '1'
            entry.update(editor=(ex, ey, st['found'], s['placementProblem']), game=(gx, gy, r['on_line'], r['scale'], r['facing']))
            # (-1: the type does not say whether it is on a line)
            line_ok = t == 'door' or t not in tracked or r['on_line'] == '-1' or on_line == st['found']
            if st['found']:
                entry['result'] = 'ok' if (abs(gx - ex) < 0.001 and abs(gy - ey) < 0.0001 and line_ok) else 'MISMATCH x,y or line'
            else:
                entry['result'] = 'no floor' if line_ok else 'MISMATCH: no floor in the editor, the game is on a line'
        summary.append(entry)


def main():
    paths = load_paths()
    summary = []
    for level, types, templates in plan(paths):
        print('level', level, types, flush=True)
        run_level(level, types, templates, paths, summary)
    json.dump(summary, open(os.path.join(WORK, 'summary_%s.json' % GAME), 'w'), indent=1)
    table = collections.defaultdict(lambda: collections.Counter())
    for e in summary:
        table[e['type']]['tried'] += 1
        res = e['result']
        table[e['type']]['ok' if res == 'ok' else 'nofloor' if res == 'no floor' else 'MISMATCH' if res.startswith('MISMATCH') else 'untestable' if res.startswith('untestable') else 'other'] += 1
    print('%-14s %6s %6s %8s %9s %10s %6s' % ('type', 'tried', 'agree', 'no floor', 'mismatch', 'untestable', 'other'))
    for t in PLACED:
        if t in table:
            c = table[t]
            print('%-14s %6d %6d %8d %9d %10d %6d' % (t, c['tried'], c['ok'], c['nofloor'], c['MISMATCH'], c['untestable'], c['other']))
    for e in summary:
        if e['result'] not in ('ok', 'no floor') and not e['result'].startswith('untestable'):
            print(e)
    for line in summary_extra:
        print(line)


main()
