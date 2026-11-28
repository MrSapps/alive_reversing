#!/usr/bin/env python3
"""Bakes the pictures of the AO wells into their cameras, the way AE has them (the well artwork is part of the camera image, and the fg_well / bg_well layer is the mask that
redraws it over what is drawn below), from the engine's own pixels. Run after the converter, on the converted data copy.

AO::Well draws a background animation at its rectangle's top left. For each camera with wells of a static picture (an animation of one frame) this
  1. shows the camera in the game headless and takes a screenshot with a solid colour camera image, the wells drawn and the one well hidden (hide_objects eWell <x> <y>),
     twice with two colours: the pixels that differ are the well's opaque footprint (the pictures are opaque and not blended with what is under them);
  2. takes the picture as it is with the real camera image: the camera image gets the screenshot's pixels in the footprint (the screenshot and the camera image are the same 640x240 space);
  3. writes the footprint as the camera's fg_well (full scale well) or bg_well (half scale) mask (white = redrawn), lists them in <cam>.json, and sets the well's anim_id to 0
     (an AO well with no animation draws nothing).
The two wells that animate (BG_Well9, BG_Well54) are left as they are.

usage: bake_ao_wells.py <relive binary> <converted AO data dir> <out dir> [level path camera]   (the data dir is changed in place)
"""
import json
import os
import shutil
import subprocess
import sys

import numpy as np
from PIL import Image

BIN, DATA, OUT = [os.path.abspath(a) for a in sys.argv[1:4]]
ONLY = sys.argv[4:7] if len(sys.argv) > 4 else None
LEVELS = os.path.join(DATA, 'relive_data', 'ao', 'levels')
ANIMATED = {3052, 1200}
os.makedirs(OUT, exist_ok=True)


def run(script_lines, name):
    script = os.path.join(OUT, name + '.txt')
    open(script, 'w').write('\n'.join(['timeout 120', 'draw 1'] + script_lines + ['quit']) + '\n')
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
    cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=2G', '-p', 'MemorySwapMax=0', 'timeout', '200', BIN, '-AO', '-automation=' + script]
    with open(script[:-4] + '.log', 'w') as log:
        return subprocess.run(cmd, cwd=DATA, env=env, stdout=log, stderr=subprocess.STDOUT).returncode


def shot(path):
    return np.array(Image.open(path).convert('RGB')).astype(int)


def label(mask):
    from collections import deque
    lab = np.zeros(mask.shape, int)
    n = 0
    for y, x in zip(*np.nonzero(mask)):
        if lab[y, x]:
            continue
        n += 1
        q = deque([(y, x)])
        lab[y, x] = n
        while q:
            cy, cx = q.popleft()
            for dy in range(-2, 3):
                for dx in range(-2, 3):
                    ny, nx = cy + dy, cx + dx
                    if 0 <= ny < 240 and 0 <= nx < 640 and mask[ny, nx] and not lab[ny, nx]:
                        lab[ny, nx] = n
                        q.append((ny, nx))
    return lab, n


def main():
    jobs = []
    for pj in sorted(os.path.join(r, f) for r, _, fs in os.walk(LEVELS) for f in fs if f == 'path.json'):
        level, path = pj.split(os.sep)[-3], pj.split(os.sep)[-2]
        j = json.load(open(pj))
        for cam in j['map']['cameras']:
            wells = [o for o in cam.get('map_objects', []) if o['tlv_type'].startswith('well') and o['anim_id'] and o['anim_id'] not in ANIMATED]
            if wells and (not ONLY or [level, path, cam['name']] == ONLY):
                jobs.append((pj, level, path, cam, wells))
    report = []
    for pj, level, path, cam, wells in jobs:
        d = os.path.dirname(pj)
        name = '%s_%s_%s' % (level, path, cam['name'])
        png = os.path.join(d, cam['name'] + '.png')
        if not os.path.exists(png + '.unbaked'):
            shutil.copy(png, png + '.unbaked')
        real = np.array(Image.open(png + '.unbaked').convert('RGBA'))
        start = 'start %s %s %s' % (level, path, cam['name'])
        # which camera is shown, and which wells are alive in it
        run([start, 'wait_frames 3', 'dump_state ' + os.path.join(OUT, name + '_state.json'), 'dump_objects ' + os.path.join(OUT, name + '_obj.json')], name + '_probe')
        try:
            st = json.load(open(os.path.join(OUT, name + '_state.json')))
        except (OSError, ValueError):
            report.append('%s: could not show it' % name)
            continue
        if st.get('camera') != int(cam['name']) or st.get('path') != int(path):
            report.append('%s: showing camera %s instead' % (name, st.get('camera')))
            continue
        alive = [(o['x'], o['y']) for o in json.load(open(os.path.join(OUT, name + '_obj.json'))) if o['class'] == 'AO::Well']
        footprints = {}
        for w in wells:
            b = w['base']
            pos = (float(b['top_left_x']), float(b['top_left_y']))
            if pos not in alive:
                continue
            fp = np.zeros((240, 640), bool)
            for col in ((255, 0, 255), (0, 255, 0)):
                os.unlink(png)
                Image.fromarray(np.full((240, 640, 4), col + (255,), np.uint8)).save(png)
                a, bb = os.path.join(OUT, '%s_a.png' % name), os.path.join(OUT, '%s_b.png' % name)
                run([start, 'wait_frames 60', 'screenshot ' + a], name + '_a')
                run([start, 'wait_frames 60', 'hide_objects eWell %d %d' % (pos[0], pos[1]), 'screenshot ' + bb], name + '_b')
                fp |= (np.abs(shot(a) - shot(bb)).sum(axis=2) > 0)
            os.unlink(png)
            Image.fromarray(real).save(png)
            footprints[w['base']['id']['guid']] = (fp, w)
        if not footprints:
            report.append('%s: no well of it is alive when it is shown' % name)
            continue
        # the real picture
        a = os.path.join(OUT, '%s_real.png' % name)
        run([start, 'wait_frames 60', 'screenshot ' + a], name + '_real')
        screen = shot(a)
        new = real.copy()
        masks = {'fg_well': np.zeros((240, 640), bool), 'bg_well': np.zeros((240, 640), bool)}
        for guid, (fp, w) in footprints.items():
            new[fp, :3] = screen[fp]
            masks['bg_well' if w['scale'] == 'half' else 'fg_well'] |= fp
        os.unlink(png)
        Image.fromarray(new).save(png)
        layers = []
        for lname, m in masks.items():
            if m.any():
                img = np.zeros((240, 640, 4), np.uint8)
                img[:] = (0, 0, 0, 255)
                img[m] = (248, 252, 248, 255)
                Image.fromarray(img).save(os.path.join(d, cam['name'] + lname + '.png'))
                layers.append(cam['name'] + lname + '.png')
        manifest = os.path.join(d, cam['name'] + '.json')
        count = 1
        if os.path.exists(manifest):
            old = json.load(open(manifest))
            count = old.get('fg1_block_count', 1)
            layers = (old.get('layers') or []) + layers
        json.dump({'fg1_block_count': count, 'layers': layers}, open(manifest, 'w'), indent=4)
        pjson = json.load(open(pj))
        for c in pjson['map']['cameras']:
            for o in c.get('map_objects', []):
                if o['base']['id']['guid'] in footprints:
                    o['anim_id'] = 0
        json.dump(pjson, open(pj, 'w'), indent=4)
        report.append('%s: baked %d wells, %d footprint pixels' % (name, len(footprints), int(sum(f.sum() for f, _ in footprints.values()))))
        print(report[-1], flush=True)
    open(os.path.join(OUT, 'bake_report.txt'), 'w').write('\n'.join(report) + '\n')
    print('\n'.join(r for r in report if 'baked' not in r))


main()
