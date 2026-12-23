#!/usr/bin/env python3
"""Stage 11: the per-frame world hash (hash_log) of two engines on the same converted data, over N frames of each camera given: they must match line for line.
HASH_BASE_DATA (env): the data dir of the base engine when it is not the same as the new one's.
usage: hash_compare.py <base relive> <new relive> <game ae|ao> <data dir> <out dir> <frames> <level:path:cam> ..."""
import os, subprocess, sys

base, new, game, data, out, frames = sys.argv[1:7]
cams = sys.argv[7:]
os.makedirs(out, exist_ok=True)
env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
flag = ['-AO'] if game == 'ao' else []
bad = 0


def Filter(lines):
    # Two different binaries have different pointers in their objects' memory: the "raw" parts (and the hash of the whole world, which has them) are left out; what is compared
    # is every other part of every object of every frame: its own state and its save state
    out = []
    skip = False
    for l in lines:
        if l.startswith('    '):
            if skip:
                continue
        skip = False
        if l.rstrip().endswith(' raw'):
            skip = True
            continue
        if len(l.split()) == 2 and len(l.split()[1]) == 16 and l.split()[0].isdigit():
            out.append(l.split()[0])  # the frame number only
            continue
        out.append(l)
    return out


for spec in cams:
    level, path, cam = spec.split(':')[:3]
    resfile = os.path.join(out, '%s_%s_%s.result' % (level, path, cam))
    if os.path.exists(resfile):
        # resumable: a camera already done is not run again
        line = open(resfile).read().strip()
        print(line + ' (done before)', flush=True)
        bad += 1 if 'DIFFERENT' in line else 0
        continue
    logs = {}
    for tag, binary in (('base', base), ('new', new)):
        log = os.path.join(out, '%s_%s_%s_%s.hash' % (level, path, cam, tag))
        script = log + '.txt'
        open(script, 'w').write('timeout 300\nstart %s %s %s\nwait_until in_game\ndraw 0\nhash_log %s full\nwait_frames %s\nquit\n' % (level, path, cam, log, frames))
        subprocess.run([binary] + flag + ['-automation=' + script], cwd=(os.environ.get('HASH_BASE_DATA', data) if tag == 'base' else data), env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=900)
        try:
            logs[tag] = Filter(open(log).read().splitlines())
        except Exception:
            logs[tag] = None
    same = logs['base'] is not None and logs['base'] == logs['new'] and len(logs['base']) > 100
    if not same:
        bad += 1
    line = '%s %s %s: %s (%s lines)' % (level, path, cam, 'same' if same else 'DIFFERENT', len(logs['base'] or []))
    open(resfile, 'w').write(line)
    print(line, flush=True)
print('cameras', len(cams), 'different', bad)
sys.exit(1 if bad else 0)
