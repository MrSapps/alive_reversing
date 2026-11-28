#!/usr/bin/env python3
"""A well's leaves come out of a position the game works out from the well's rectangle while leaf_x and leaf_y are 0; the converter writes that position into the fields
when it changes the rectangle. This runs the same well twice in the game as a mod, with the rectangle as authored and the fields 0 (what the game did before), and with
the changed rectangle and the fields the converter writes, and compares every object at several frames: the leaves are made by random chance from a fixed table, so
the same frames make leaves in both runs and they must be in the same places. Measurement only.

usage: leaf_check.py <relive binary> <dir with ae/ and ao/ data copies and original/> <out dir>
Four wells: AE local and express (their rectangles are widened here, as no AE well needs cutting down), AO local and express (the two that the converter cut down).
"""
import copy
import json
import os
import shutil
import subprocess
import sys

BIN, ROOT, OUT = [os.path.abspath(a) for a in sys.argv[1:4]]
os.makedirs(OUT, exist_ok=True)


def find(game, level, path, guid=None, kind=None, scale=None):
    p = os.path.join(ROOT, 'original', game, 'relive_data', game, 'levels', level, str(path), 'path.json')
    j = json.load(open(p))
    for c in j['map']['cameras']:
        for o in c.get('map_objects', []):
            if guid and o['base']['id']['guid'] != guid:
                continue
            if kind and (o['tlv_type'] != kind or not o['emit_leaves'] or (scale and o['scale'] != scale)):
                continue
            if o['tlv_type'].startswith('well'):
                return j, c['name'], o
    raise SystemExit('no well')


def bake(game, o):
    b = o['base']
    w = b['bottom_right_x'] - b['top_left_x']
    if game == 'ae':
        return b['top_left_x'] + (40 * w) // 23 // 2, b['top_left_y'] + 5
    return b['top_left_x'] + (40 * w + 11) // 23 // 2, b['top_left_y']


def run(game, level, path, cam, variant, j, name):
    mod = os.path.join(ROOT, game, 'relive_data', 'mods', 'leaf-' + variant)
    shutil.rmtree(mod, ignore_errors=True)
    os.makedirs(os.path.join(mod, 'levels', level, str(path)))
    json.dump({'author': 'test', 'name': 'leaf-' + variant, 'target_game': game.upper()}, open(os.path.join(mod, 'modinfo.json'), 'w'))
    json.dump({'paths': [{'path_id': str(path)}]}, open(os.path.join(mod, 'levels', level, 'level_info.json'), 'w'))
    j['path_version'] = 23
    json.dump(j, open(os.path.join(mod, 'levels', level, str(path), 'path.json'), 'w'))
    script = os.path.join(OUT, '%s_%s.txt' % (name, variant))
    lines = ['timeout 300', 'draw 0', 'start %s %s %s' % (level, path, cam)]
    for i in range(6):
        lines += ['wait_frames 100', 'dump_objects ' + os.path.join(OUT, '%s_%s_%d.json' % (name, variant, i))]
    lines.append('quit')
    open(script, 'w').write('\n'.join(lines) + '\n')
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
    cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', '400', BIN] + (['-AO'] if game == 'ao' else []) + ['-mod=leaf-' + variant, '-automation=' + script]
    with open(script[:-4] + '.log', 'w') as log:
        subprocess.run(cmd, cwd=os.path.join(ROOT, game), env=env, stdout=log, stderr=subprocess.STDOUT)
    shutil.rmtree(mod, ignore_errors=True)


def objects(name, variant, i):
    try:
        return sorted((o['type'], o.get('x'), o.get('y')) for o in json.load(open(os.path.join(OUT, '%s_%s_%d.json' % (name, variant, i)))))
    except (OSError, ValueError):
        return None


def main():
    cases = [('ae', 'well_local', 'full', None), ('ae', 'well_express', 'half', None), ('ao', None, None, '{0909088C-00000000-00000000-00000000}'), ('ao', None, None, '{09080898-00000000-00000000-00000000}')]
    for game, kind, scale, guid in cases:
        lv_dir = os.path.join(ROOT, 'original', game, 'relive_data', game, 'levels')
        picked = None
        for level in sorted(os.listdir(lv_dir)):
            for path in sorted(os.listdir(os.path.join(lv_dir, level)), key=lambda x: (not x.isdigit(), int(x) if x.isdigit() else 0)):
                if not path.isdigit():
                    continue
                try:
                    picked = (level, int(path)) + find(game, level, int(path), guid, kind, scale)
                    break
                except SystemExit:
                    continue
            if picked:
                break
        level, path, j, cam, o = picked
        name = '%s_%s_%s_%s' % (game, level, path, o['tlv_type'])
        # The rectangle changed, as the converter does it: cut down on the right to one grid position (AO: the real change); AE: widened by nothing, cut by 8 on the right
        a = copy.deepcopy(j)
        b = copy.deepcopy(j)
        for c in b['map']['cameras']:
            for ob in c.get('map_objects', []):
                if ob['base']['id']['guid'] == o['base']['id']['guid']:
                    lx, ly = bake(game, ob)
                    ob['leaf_x'], ob['leaf_y'] = lx, ly
                    if game == 'ao':
                        conv = json.load(open(os.path.join(ROOT, game, 'relive_data', game, 'levels', level, str(path), 'path.json')))
                        for cc in conv['map']['cameras']:
                            for oc in cc.get('map_objects', []):
                                if oc['base']['id']['guid'] == ob['base']['id']['guid']:
                                    ob['base'] = oc['base']
                                    ob['leaf_x'], ob['leaf_y'] = oc['leaf_x'], oc['leaf_y']
                    else:
                        ob['base']['bottom_right_x'] -= 8
        run(game, level, path, cam, 'old', a, name)
        run(game, level, path, cam, 'new', b, name)
        same = [objects(name, 'old', i) == objects(name, 'new', i) and objects(name, 'old', i) is not None for i in range(6)]
        leaves = max(len([x for x in (objects(name, 'new', i) or []) if x[0] == 'eLeaf']) for i in range(6))
        print('%s: %s %s well %s emit leaves, leaf fields (%s, %s) vs 0,0; frames identical %s; most leaves seen at once %d' % (name, game, o['tlv_type'], o['scale'], b['map']['cameras'][0] and '', '', same, leaves))


main()
