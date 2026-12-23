#!/usr/bin/env python3
"""Runs the spawn dump (spawn_record in Source/relive_lib/Automation.hpp) for every level of a converted game, headless.

usage: run_spawn_dump.py <relive binary> <ae|ao> <game data dir> <out dir> [<levels to skip, comma separated> [<only these levels, comma separated>]]

The game data dir should be a COPY of the converted data: the game runs with it as its working directory.
For each level, a script starts at every camera of every path, runs a frame and takes a snapshot. A level whose run
dies (the game crashes when Abe is put in a well, for instance) is run again a path at a time, then a camera at a time,
then with Abe put somewhere else in the camera; what still can't be run is listed in <out>/<game>_failed.txt.
Writes <out>/<game>_<level>.tsv per level (sorted lines, so two runs of the same game give the same bytes).
Every run is under a memory cap (systemd-run), so a runaway game can't take the machine.
"""
import json
import os
import subprocess
import sys

BIN, GAME, DATA, OUT = [os.path.abspath(a) for a in sys.argv[1:5]]
GAME = sys.argv[2]
SKIP = sys.argv[5].split(',') if len(sys.argv) > 5 else []
ONLY = sys.argv[6].split(',') if len(sys.argv) > 6 else []
IS_AE = GAME == 'ae'
GRID = (375, 260) if IS_AE else (1024, 480)
LEVELS = os.path.join(DATA, 'relive_data', GAME, 'levels')
os.makedirs(OUT, exist_ok=True)
SCRATCH = os.path.join(OUT, 'scratch')
os.makedirs(SCRATCH, exist_ok=True)


def cameras(level):
    result = []
    level_dir = os.path.join(LEVELS, level)
    for path_id in sorted((p for p in os.listdir(level_dir) if p.isdigit()), key=int):
        f = os.path.join(level_dir, path_id, 'path.json')
        if os.path.exists(f):
            with open(f) as fh:
                for c in json.load(fh)['map']['cameras']:
                    if str(c['name']).isdigit():
                        result.append((int(path_id), int(c['name']), c['x'], c['y']))
    return sorted(result, key=lambda c: (c[0], c[1]))


def run(level, cams, tag, abe_offset=None):
    """Runs the cameras in one game; returns the dump's lines (without the header) or None if the game failed."""
    dump = os.path.join(SCRATCH, '%s_%s_%s.tsv' % (GAME, level, tag))
    script = os.path.join(SCRATCH, '%s_%s_%s.txt' % (GAME, level, tag))
    if os.path.exists(dump):
        os.remove(dump)
    lines = ['timeout 7200', 'draw 0', 'spawn_record ' + dump]
    for path_id, cam, cx, cy in cams:
        if abe_offset:
            lines.append('start %s %d %d %d %d' % (level, path_id, cam, cx * GRID[0] + abe_offset[0], cy * GRID[1] + abe_offset[1]))
        else:
            lines.append('start %s %d %d' % (level, path_id, cam))
        lines += ['wait_frames 1', 'spawn_snapshot']
    lines.append('quit')
    with open(script, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
    cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', '7200', BIN]
    if not IS_AE:
        cmd.append('-AO')
    cmd.append('-automation=' + script)
    with open(os.path.join(SCRATCH, '%s_%s_%s.log' % (GAME, level, tag)), 'w') as log:
        rc = subprocess.run(cmd, cwd=DATA, env=env, stdout=log, stderr=subprocess.STDOUT).returncode
    if rc != 0 or not os.path.exists(dump):
        return None
    with open(dump) as f:
        return f.read().splitlines()[1:]


def run_level(level, failed):
    cams = cameras(level)
    lines = run(level, cams, 'all')
    if lines is not None:
        return lines, 'all'
    merged, how = [], 'by path/camera'
    for path_id in sorted({c[0] for c in cams}):
        path_cams = [c for c in cams if c[0] == path_id]
        part = run(level, path_cams, 'p%d' % path_id)
        if part is not None:
            merged += part
            continue
        for cam in path_cams:
            part = None
            for n, offset in enumerate([None, (30, 30), (300, 200), (150, 120)]):
                part = run(level, [cam], 'p%dc%dv%d' % (path_id, cam[1], n), offset)
                if part is not None:
                    break
            if part is None:
                failed.append('%s %d %d' % (level, cam[0], cam[1]))
            else:
                merged += part
    return merged, how


header = 'level\tpath\tcamera\ttlv_id\ttlv_type\ttlv_rect_xywh\tobject_id\tclass\ttype\tx\ty\tscale\tfacing\tanim\ton_line\tframe1\tframe1_x\tframe1_y\tframe1_on_line'
failed = []
for level in sorted(os.listdir(LEVELS)):
    if not os.path.isdir(os.path.join(LEVELS, level)) or level in SKIP or (ONLY and level not in ONLY):
        continue
    lines, how = run_level(level, failed)
    lines = sorted(set(lines))
    with open(os.path.join(OUT, '%s_%s.tsv' % (GAME, level)), 'w') as f:
        f.write(header + '\n')
        f.writelines(l + '\n' for l in lines)
    print('%s %s: %d lines (%s)' % (GAME, level, len(lines), how), flush=True)
with open(os.path.join(OUT, GAME + '_failed.txt'), 'w') as f:
    f.write('\n'.join(failed) + ('\n' if failed else ''))
print('failed cameras:', len(failed))
