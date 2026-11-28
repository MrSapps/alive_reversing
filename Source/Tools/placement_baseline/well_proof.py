#!/usr/bin/env python3
"""Proves the baked AO wells draw exactly what the wells drew: the same script is run on the un-baked and on the baked data (same binary, same renderer) and the
screenshots (the 640x240 framebuffer) are compared pixel for pixel. Every screenshot is taken with the wanted camera checked (dump_state before and after it).

  well_proof.py cams      <binary> <unbaked dir> <baked dir> <out dir> [renderer] [level path camera]
      one screenshot of every camera that has a baked well (Abe on a floor of the camera, 60 frames after the start)
  well_proof.py anim      <binary> <unbaked dir> <baked dir> <out dir> [renderer] [level path camera]
      24 frames four game frames apart (over a full loop of an animated picture) for every camera with a baked well
  well_proof.py scenarios <binary> <unbaked dir> <baked dir> <out dir> [renderer] [level path camera]
      for every baked well of the cameras: Abe standing in front of the well, walking past it, going up into it (and coming out), with frames every few
      game frames, leaves visible

renderer: sdl3 or opengl (the engine's -renderer=). With WELL_PROOF_NOISE=1 the un-baked data is run twice and pixels where those two runs differ (the game's own run to run difference, see WELL_BAKE_NOTES.md) are not counted. A frame that differs is saved as <out dir>/diff_<name>.png (amplified difference) next to both screenshots.
Prints one line per script and a total; exit code 1 if any pixel differs or a camera could not be shown.
"""
import json
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bake_ao_wells import Runner, floor_spots, shot, state_ok  # noqa: E402


def load_baked(unbaked, baked):
    """The wells that were baked: the ones whose anim_id is 0 in the baked data and not in the un-baked data (what the two path.json files say, not what a log says)"""
    result = []
    root = os.path.join(unbaked, 'relive_data', 'ao', 'levels')
    for level in sorted(os.listdir(root)):
        for path in sorted(os.listdir(os.path.join(root, level))):
            f = os.path.join(root, level, path, 'path.json')
            if not os.path.exists(f):
                continue
            before = {o['base']['id']['guid']: o for c in json.load(open(f))['map']['cameras'] for o in c.get('map_objects', [])}
            for c in json.load(open(os.path.join(baked, 'relive_data', 'ao', 'levels', level, path, 'path.json')))['map']['cameras']:
                for o in c.get('map_objects', []):
                    old = before.get(o['base']['id']['guid'])
                    if old and old['tlv_type'].startswith('well') and old['anim_id'] and not o['anim_id']:
                        result.append({'level': level, 'path': int(path), 'camera': c['name'], 'id': o['base']['id']['guid']})
    return result


def path_json(data, level, path):
    return json.load(open(os.path.join(data, 'relive_data', 'ao', 'levels', level, str(path), 'path.json')))


def run_pair(runners, level, path, cam, name, body, count, spots, cell):
    """body: script lines after `start`/`wait`; each ('shot', i) entry takes screenshot i. Returns (files per runner) or None if a camera was not the wanted one.
    The camera is checked before and after every screenshot of both runs; if it is not the wanted one Abe is started on another floor spot (the same for both)."""
    for spot in [x for x in spots[:4] + [''] for _ in range(3)]:
        start = 'start %s %s %s' % (level, path, cam) + spot
        results = []
        ok = True
        for tag, runner in runners:
            lines = [start, 'wait_frames 3']
            states = []
            files = []
            n = 0
            for item in body:
                if item == 'SHOT':
                    f = os.path.join(runner.work, '%s_%s_%d.png' % (name, tag, n))
                    pre = os.path.join(runner.work, '%s_%s_pre%d.json' % (name, tag, n))
                    post = os.path.join(runner.work, '%s_%s_post%d.json' % (name, tag, n))
                    lines += ['dump_state ' + pre, 'screenshot ' + f, 'dump_state ' + post]
                    states += [pre, post]
                    files.append(f)
                    n += 1
                else:
                    lines.append(item)
            if runner.run(lines, '%s_%s' % (name, tag)) != 0:
                ok = False
                break
            try:
                for s in states:
                    if not state_ok(s, path, cam, cell):
                        ok = False
            except (OSError, ValueError):
                ok = False
            results.append(files)
        if ok and aligned(runners, name, len(results[0])):
            return results
    return None


def aligned(runners, name, count):
    """Every screenshot was taken at the same game frame in all the runs (a screenshot sometimes takes one frame more or less to be captured, which moves everything after it by a game
    frame: pictures of two runs are then of different moments and ambient creatures differ, whatever the data)"""
    for i in range(count):
        frames = set()
        for tag, runner in runners:
            for kind in ('pre', 'post'):
                f = os.path.join(runner.work, '%s_%s_%s%d.json' % (name, tag, kind, i))
                frames.add((kind, json.load(open(f)).get('game_frame')))
        if len({v for k, v in frames if k == 'pre'}) > 1 or len({v for k, v in frames if k == 'post'}) > 1:
            return False
    return True


def compare(files_a, files_b, out, name, files_noise=None):
    """Number of differing pixels per frame; saves the diff image of any that differ"""
    diffs = []
    for i, (a, b) in enumerate(zip(files_a, files_b)):
        pa, pb = shot(a), shot(b)
        d = np.abs(pa - pb).sum(axis=2)
        if files_noise:
            # pixels where two runs of the SAME un-baked data differ are the game's own run to run difference (what an ambient creature does with the random numbers when the
            # run is timed differently): not counted
            d = np.where(np.abs(pa - shot(files_noise[i])).sum(axis=2) > 0, 0, d)
        n = int((d > 0).sum())
        diffs.append(n)
        if n:
            img = np.clip(d * 40, 0, 255).astype(np.uint8)
            Image.fromarray(np.dstack([img, img, img])).save(os.path.join(out, 'diff_%s_%d.png' % (name, i)))
            Image.fromarray(pa.astype(np.uint8)).save(os.path.join(out, 'diff_%s_%d_unbaked.png' % (name, i)))
            Image.fromarray(pb.astype(np.uint8)).save(os.path.join(out, 'diff_%s_%d_baked.png' % (name, i)))
    return diffs


def main():
    mode = sys.argv[1]
    binary, unbaked, baked, out = [os.path.abspath(a) for a in sys.argv[2:6]]
    args = sys.argv[6:]
    renderer = args.pop(0) if args and args[0] in ('sdl3', 'opengl') else 'sdl3'
    only = args[:3] if len(args) >= 3 else None
    os.makedirs(out, exist_ok=True)
    extra = ['-renderer=' + renderer]
    runners = [('u', Runner(binary, unbaked, os.path.join(out, 'work_unbaked'), extra)), ('b', Runner(binary, baked, os.path.join(out, 'work_baked'), extra))]
    if os.environ.get('WELL_PROOF_NOISE'):
        runners.append(('n', Runner(binary, unbaked, os.path.join(out, 'work_unbaked_again'), extra)))
    baked_list = load_baked(unbaked, baked)
    cams = sorted({(w['level'], w['path'], w['camera']) for w in baked_list})
    total_px = 0
    total_frames = 0
    failures = []
    for level, path, cam in cams:
        if only and [level, str(path), cam] != only:
            continue
        pj = path_json(unbaked, level, path)
        camera = [c for c in pj['map']['cameras'] if c['name'] == cam][0]
        spots = floor_spots(pj, camera['x'], camera['y'])
        name = '%s_%s_%s' % (level, path, cam)
        if mode == 'cams':
            scripts = [(name + '_cam', ['wait_frames 57', 'SHOT'])]
        elif mode == 'anim':
            # a series of frames over more than one loop of an animation (8 frames at frame rate 4: about 60 game frames)
            scripts = [(name + '_anim', ['wait_frames 4'] + sum([['wait_frames 4', 'SHOT'] for _ in range(24)], []))]
        else:
            scripts = []
            for w in [o for o in camera['map_objects'] if o['tlv_type'].startswith('well')]:
                if not any(bw['id'] == w['base']['id']['guid'] for bw in baked_list):
                    continue
                b = w['base']
                mid, bottom, left = (b['top_left_x'] + b['bottom_right_x']) // 2, b['bottom_right_y'], b['top_left_x']
                wn = '%s_%s_%d_%d' % (w['tlv_type'], w['scale'], b['top_left_x'], b['top_left_y'])
                # Abe standing in front of the well, then walking right past it, then (back at it) up into it and out again; a frame every few game frames
                scripts.append((name + '_stand_' + wn, ['wait_frames 40', 'SHOT', 'wait_frames 20', 'SHOT']))
                scripts.append((name + '_walk_' + wn, ['wait_frames 30', 'SHOT'] + sum([['hold right 8', 'SHOT'] for _ in range(10)], [])))
                scripts.append((name + '_up_' + wn, ['wait_frames 30', 'SHOT'] + sum([['hold up 3', 'SHOT'] for _ in range(12)], []) + sum([['wait_frames 6', 'SHOT'] for _ in range(6)], [])))
                scripts[-3] = (scripts[-3][0], scripts[-3][1], (mid, bottom, left, w['scale'] == 'half'))
                scripts[-2] = (scripts[-2][0], scripts[-2][1], (left - 60, bottom, left, w['scale'] == 'half'))
                scripts[-1] = (scripts[-1][0], scripts[-1][1], (mid, bottom, left, w['scale'] == 'half'))
        for script in scripts:
            sname, body = script[0], script[1]
            sspots = ([' %d %d' % (script[2][0], script[2][1]) + (' half' if script[2][3] else '')] if len(script) > 2 else []) + spots
            # a scenario starts Abe at its own position: the first spot is tried first
            res = None
            if len(script) > 2:
                res = run_pair_at(runners, level, path, cam, sname, body, sspots, (camera['x'], camera['y']))
            else:
                res = run_pair(runners, level, path, cam, sname, body, 0, spots, (camera['x'], camera['y']))
            if res is None:
                failures.append(sname + ': the wanted camera was not shown')
                print('CAMERA NOT SHOWN', sname, flush=True)
                continue
            diffs = compare(res[0], res[1], out, sname, res[2] if len(res) > 2 else None)
            total_frames += len(diffs)
            total_px += sum(diffs)
            print('%-70s frames %2d differing pixels %s' % (sname, len(diffs), sum(diffs)), flush=True)
            if sum(diffs):
                failures.append('%s: %s' % (sname, diffs))
    print('TOTAL frames %d, differing pixels %d, failures %d' % (total_frames, total_px, len(failures)))
    for f in failures:
        print('FAIL', f)
    sys.exit(1 if failures else 0)


def run_pair_at(runners, level, path, cam, name, body, spots, cell):
    """as run_pair, but Abe's start position is spots[0] first (a scenario), then the floor spots"""
    for spot in [x for x in spots[:5] for _ in range(3)]:
        start = 'start %s %s %s' % (level, path, cam) + spot
        results = []
        ok = True
        for tag, runner in runners:
            lines = [start, 'wait_frames 3']
            states, files, n = [], [], 0
            for item in body:
                if item == 'SHOT':
                    f = os.path.join(runner.work, '%s_%s_%d.png' % (name, tag, n))
                    pre = os.path.join(runner.work, '%s_%s_pre%d.json' % (name, tag, n))
                    post = os.path.join(runner.work, '%s_%s_post%d.json' % (name, tag, n))
                    lines += ['dump_state ' + pre, 'screenshot ' + f, 'dump_state ' + post]
                    states += [pre, post]
                    files.append(f)
                    n += 1
                else:
                    lines.append(item)
            if runner.run(lines, '%s_%s' % (name, tag)) != 0:
                ok = False
                break
            try:
                for s in states:
                    if not state_ok(s, path, cam, cell):
                        ok = False
            except (OSError, ValueError):
                ok = False
            results.append(files)
        if ok and aligned(runners, name, len(results[0])):
            return results
    return None


if __name__ == '__main__':
    main()
