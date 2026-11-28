#!/usr/bin/env python3
"""Bakes the pictures of the AO wells into their cameras, the way AE has them (the well artwork is part of the camera image, and the fg_well / bg_well layer is the mask
that redraws it above what is drawn below it), from the engine's own pixels. Run once after the converter, on the converted data copy (it changes the copy in place).

AO::Well draws a background animation at its rectangle's top left, on the well layer (eLayer_Well_23 full scale, eLayer_Well_Half_4 half scale). The pictures are
opaque except that the sprite blend leaves a 1/255 share of what is under them in every pixel, so a well pixel is its picture's colour plus or minus one level by the camera
pixel under it. That is why the baked pixel is taken from the real camera, not from the picture alone. For each camera that shows wells with a picture of one frame:
  1. the game is run headless on the camera with a solid colour camera image (twice, magenta and green) with every object and the FG1 layers off (`show_only eWell 99999 99999`:
     no well, no Abe, no leaves), and again with only the one well on (`show_only eWell <x> <y>`); a pixel that differs between the two is covered by the well: its footprint
     (the union over the two colours);
  2. with the real camera image and every well of the camera on, the screenshot (the 640x240 framebuffer) is what the game draws there: the footprint's pixels are written into the
     camera image (the screenshot and the camera image are the same 640x240 space). Two screenshots 7 frames apart must agree there (a leaf the well makes after the
     command moves);
  3. the footprint is the camera's fg_well mask (full scale well) or bg_well mask (half scale), white where the camera's own pixel is redrawn, listed in <cam>.json;
  4. the well's anim_id is set to 0 (an AO well with no animation draws nothing; its leaves and the rest of it are as before).
The AO well layers are drawn at RGB 128 like the animation was (FG1.cpp), so the pixels come out exactly as they were. The two wells that animate (BG_Well9, BG_Well54)
are left as they are. Every screenshot is checked: the game must show the camera that is wanted, before and after the screenshot (dump_state), or the run is repeated
with Abe put somewhere else.

usage: bake_ao_wells.py <relive binary> <converted AO data dir> <work dir> [level path camera]
       bake_ao_wells.py fixup <baked AO data dir> <un-baked AO data dir>   (after the bake: pixels under the camera's own fg/bg FG1 layers keep the original camera pixel)
       bake_ao_wells.py animated <converted AO data dir>      (the two animated wells -> background animation objects; run after the bake)
The data dir must hold the converted data (relive_data/ao/levels). Also writes <work dir>/wells_baked.json (what this run baked) and <work dir>/bake_report.txt. BAKE_ORIGINAL=<un-baked data dir> makes it read the camera images from there and (when run for the whole game) do the `fixup` pass; BAKE_LEVELS=a,b limits it to levels (to run parts in parallel); a re-run skips wells that are baked already (anim_id 0).
"""
import json
import os
import subprocess
import sys

import numpy as np
from PIL import Image

ANIMATED = {3052, 1200}
COLOURS = ((255, 0, 255), (0, 255, 0))
GRID_W, GRID_H = 1024, 480


class Runner:
    def __init__(self, binary, data, work, extra=(), game='AO'):
        self.binary, self.data, self.work, self.game = binary, data, work, game
        self.extra = list(extra)
        os.makedirs(work, exist_ok=True)

    def run(self, lines, name, timeout=200):
        script = os.path.join(self.work, name + '.txt')
        open(script, 'w').write('\n'.join(['timeout 150', 'draw 1'] + lines + ['quit']) + '\n')
        env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
        cmd = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', 'timeout', str(timeout), self.binary] + (['-AO'] if self.game == 'AO' else []) + ['-automation=' + script] + self.extra
        with open(script[:-4] + '.log', 'w') as log:
            return subprocess.run(cmd, cwd=self.data, env=env, stdout=log, stderr=subprocess.STDOUT).returncode


def floor_spots(path_json, cx, cy):
    """Start positions for Abe in camera (cx, cy)'s cell, as the text after `start <level> <path> <cam>`: on a floor line of the cell (the longest first; a background floor with
    `half`), then the top of the cell (he is only there for the first frames: for a screenshot that does not need him)."""
    left, top = cx * GRID_W, cy * GRID_H
    spots = []
    for kind, suffix in (('floor', ''), ('background_floor', ' half')):
        for ln in path_json['map']['collisions']:
            if ln['line_type'] != kind:
                continue
            x1, y1, x2, y2 = ln['x'], ln['y'], ln['w'], ln['h']
            if x1 > x2:
                x1, y1, x2, y2 = x2, y2, x1, y1
            if not (top + 20 < min(y1, y2) and max(y1, y2) < top + GRID_H - 10):
                continue
            a, b = max(x1, left + 20), min(x2, left + GRID_W - 20)
            if b - a < 40:
                continue
            mid = (a + b) // 2
            y = y1 + (y2 - y1) * (mid - x1) // max(1, (x2 - x1))
            spots.append((0 if kind == 'floor' else 1, -(b - a), ' %d %d%s' % (mid, y - 2, suffix)))
    spots.sort()
    return [s for _, _, s in spots] + [' %d %d' % (left + GRID_W // 2, top + 8)]


def shot(path):
    return np.array(Image.open(path).convert('RGB')).astype(int)


def state_ok(state_file, path, cam, cell):
    """dump_state shows the wanted camera of the path, and its world position is the camera cell's"""
    st = json.load(open(state_file))
    return st.get('camera') == int(cam) and st.get('path') == int(path) and st.get('camera_world_pos') == [cell[0] * GRID_W, cell[1] * GRID_H]


def checked_shot(runner, level, path, cam, name, pre_lines, spots, shots, cell):
    """Runs `start`, the script lines and the screenshots; True if the game showed camera `cam` of the path before and after every screenshot (dump_state), else it is run
    again with Abe put on a floor of the camera. shots = [(file, lines before it)]"""
    for spot in spots[:4] + ['']:
        start = 'start %s %s %s' % (level, path, cam) + spot
        lines = [start, 'wait_frames %s' % (3 + int(os.environ.get('BAKE_PRE', '0')))] + pre_lines
        states = []
        for i, (file, before) in enumerate(shots):
            pre = os.path.join(runner.work, '%s_pre%d.json' % (name, i))
            post = os.path.join(runner.work, '%s_post%d.json' % (name, i))
            lines += before + ['dump_state ' + pre, 'screenshot ' + file, 'dump_state ' + post]
            states += [pre, post]
        if runner.run(lines, name) != 0:
            continue
        try:
            ok = all(state_ok(s, path, cam, cell) for s in states)
        except (OSError, ValueError):
            ok = False
        if ok:
            return True
    return False


def keep_pixels_under_fg1_layers(baked, unbaked):
    """A camera's own FG1 layers (fg, bg: `<cam>fg.png`, `<cam>bg.png`) redraw the camera's pixels above the wells (the fg layer is above both well layers, the bg layer above a
    half scale well's): where one covers a well's pixel the game shows the ORIGINAL camera pixel, but a layer redraws whatever the camera image holds, so there the camera
    image must keep the original pixel (the well's layer redraws it too, harmlessly: the upper layer overdraws it). Run on the baked data after the bake; also run by the
    bake itself. Returns the number of pixels put back."""
    levels = os.path.join(baked, 'relive_data', 'ao', 'levels')
    put_back = 0
    cams = {}
    for root, _, files in os.walk(levels):
        for f in files:
            for suffix in ('fg_well.png', 'bg_well.png'):
                if f.endswith(suffix) and f[:-len(suffix)].isdigit():
                    cams.setdefault((root, f[:-len(suffix)]), set()).add(suffix)
    for (root, cam), suffixes in sorted(cams.items()):
        orig_root = root.replace(baked, unbaked)
        def mask(name, directory):
            path = os.path.join(directory, name)
            return (np.array(Image.open(path).convert('RGB'))[:, :, 0] > 0) if os.path.exists(path) else np.zeros((240, 640), bool)
        fg, bg = mask(cam + 'fg.png', orig_root), mask(cam + 'bg.png', orig_root)
        wells_full = mask(cam + 'fg_well.png', root)
        wells_half = mask(cam + 'bg_well.png', root)
        keep = (wells_full & fg) | (wells_half & (fg | bg))
        if not keep.any():
            continue
        png = os.path.join(root, cam + '.png')
        image = np.array(Image.open(png).convert('RGBA'))
        original = np.array(Image.open(os.path.join(orig_root, cam + '.png')).convert('RGBA'))
        put_back += int((image[keep] != original[keep]).any(axis=1).sum())
        image[keep] = original[keep]
        Image.fromarray(image).save(png)
    return put_back


def animated_wells_to_background_animations(data):
    """The two wells whose picture animates (BG_Well9, BG_Well54: foliage swaying over the well mouth, an exit) are made ordinary background animation objects: a
    `background_animation` TLV of the same animation id at the well's place (its top left; the TLV's own offset is 0 where AO::Well's was 5, hence the top + 5), on the
    well layer of the well's scale (layer "well" or "well_half": drawn as AO::Well drew it, see BackgroundAnimation.cpp), silent; the well itself then draws nothing
    (anim_id 0). Its id is the well's with 4 added to its offset in the path (the next TLV ids are further on: checked unique). Returns what it changed."""
    changed = []
    levels = os.path.join(data, 'relive_data', 'ao', 'levels')
    for pj in sorted(os.path.join(r, f) for r, _, fs in os.walk(levels) for f in fs if f == 'path.json'):
        j = json.load(open(pj))
        ids = {o['base']['id']['guid'] for c in j['map']['cameras'] for o in c.get('map_objects', [])}
        dirty = False
        for cam in j['map']['cameras']:
            for i, o in enumerate(list(cam.get('map_objects', []))):
                if not o['tlv_type'].startswith('well') or o['anim_id'] not in ANIMATED:
                    continue
                b = o['base']
                guid = b['id']['guid']
                new_guid = '{%08X%s' % (int(guid[1:9], 16) + 4, guid[9:])
                assert new_guid not in ids, new_guid
                ids.add(new_guid)
                tlv = {'anim_id': o['anim_id'],
                       'base': {'bottom_right_x': b['bottom_right_x'], 'bottom_right_y': b['top_left_y'] + 5 + (b['bottom_right_y'] - b['top_left_y']), 'id': {'guid': new_guid}, 'length': 0,
                                'tlv_flags': 0, 'tlv_specific_meaning': 0, 'top_left_x': b['top_left_x'], 'top_left_y': b['top_left_y'] + 5},
                       'is_semi_trans': False, 'layer': 'well_half' if o['scale'] == 'half' else 'well', 'semi_trans_mode': 'blend_0', 'sound_effect': 'none', 'tlv_type': 'background_animation'}
                cam['map_objects'].insert(i + 1, tlv)
                changed.append({'path': pj, 'well': guid, 'background_animation': new_guid, 'anim_id': o['anim_id']})
                o['anim_id'] = 0
                dirty = True
        if dirty:
            json.dump(j, open(pj, 'w'), indent=4)
    return changed


def main():
    if sys.argv[1] == 'fixup':
        print('pixels put back under the cameras own fg/bg layers:', keep_pixels_under_fg1_layers(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])))
        return
    if sys.argv[1] == 'animated':
        print(json.dumps(animated_wells_to_background_animations(os.path.abspath(sys.argv[2])), indent=2))
        return
    binary, data, work = [os.path.abspath(a) for a in sys.argv[1:4]]
    only = sys.argv[4:7] if len(sys.argv) > 4 else None
    levels = os.path.join(data, 'relive_data', 'ao', 'levels')
    runner = Runner(binary, data, work)
    report = []
    baked_list = []
    for pj in sorted(os.path.join(r, f) for r, _, fs in os.walk(levels) for f in fs if f == 'path.json'):
        level, path = pj.split(os.sep)[-3], pj.split(os.sep)[-2]
        if os.environ.get('BAKE_LEVELS') and level not in os.environ['BAKE_LEVELS'].split(','):
            continue
        j = json.load(open(pj))
        for cam in j['map']['cameras']:
            wells = [o for o in cam.get('map_objects', []) if o['tlv_type'].startswith('well') and o['anim_id'] and o['anim_id'] not in ANIMATED]
            if not wells or (only and [level, path, cam['name']] != only):
                continue
            name = '%s_%s_%s' % (level, path, cam['name'])
            d = os.path.dirname(pj)
            png = os.path.join(d, cam['name'] + '.png')
            # (BAKE_ORIGINAL=<dir of the un-baked converted data>: the camera image is read from there, so a run that was stopped half way cannot leave a solid colour image behind)
            original_png = os.path.join(os.environ['BAKE_ORIGINAL'], 'relive_data', 'ao', 'levels', level, path, cam['name'] + '.png') if os.environ.get('BAKE_ORIGINAL') else png
            real = np.array(Image.open(original_png).convert('RGBA'))
            spots = floor_spots(j, cam['x'], cam['y'])
            cell = (cam['x'], cam['y'])
            footprints = {}
            try:
                solid = {}
                for ci, col in enumerate(COLOURS):
                    Image.fromarray(np.full((240, 640, 4), col + (255,), np.uint8)).save(png)
                    solid[ci] = {}
                    for wi, w in enumerate(wells):
                        x, y = w['base']['top_left_x'], w['base']['top_left_y']
                        f = os.path.join(work, '%s_%d_%d_c%d.png' % (name, x, y, ci))
                        fh = os.path.join(work, '%s_hidden_c%d.png' % (name, ci))
                        # the one well on, a screenshot; then (the first well's run only) everything off, a screenshot: show_only only ever hides more
                        shots = [(f, [])]
                        pre = ['show_only eWell %d %d' % (x, y)]
                        if wi == 0:
                            shots.append((fh, ['show_only eWell 99999 99999']))
                        if not checked_shot(runner, level, path, cam['name'], '%s_%d_%d_c%d' % (name, x, y, ci), pre, spots, shots, cell):
                            solid[ci][w['base']['id']['guid']] = None
                            continue
                        solid[ci][w['base']['id']['guid']] = shot(f)
                        if wi == 0:
                            solid[ci]['hidden'] = shot(fh)
                    if 'hidden' not in solid[ci]:
                        break
                Image.fromarray(real).save(png)
                if len(solid) != 2:
                    report.append('%s: the camera could not be shown' % name)
                    continue
                fps = {}
                for w in wells:
                    b = w['base']
                    x, y, guid = b['top_left_x'], b['top_left_y'], b['id']['guid']
                    if solid[0][guid] is None or solid[1][guid] is None:
                        report.append('%s well at %d,%d: the camera could not be shown' % (name, x, y))
                        continue
                    fp = (solid[0][guid] != solid[0]['hidden']).any(axis=2) | (solid[1][guid] != solid[1]['hidden']).any(axis=2)
                    if not fp.any():
                        report.append('%s well at %d,%d: draws nothing in this camera' % (name, x, y))
                        continue
                    fps[guid] = (fp, w)
                if not fps:
                    continue
                # the pixels: every well of the camera on, over the real camera image (a well drawn over another one leaves a share of what is under it in its pixels, so a
                # pixel is taken with the wells below it drawn); two screenshots 7 frames apart must agree where the wells are
                f0 = os.path.join(work, '%s_real0.png' % name)
                f1 = os.path.join(work, '%s_real1.png' % name)
                if not checked_shot(runner, level, path, cam['name'], '%s_real' % name, ['show_only eWell'], spots, [(f0, []), (f1, ['wait_frames %s' % os.environ.get('BAKE_GAP', '7')])], cell):
                    report.append('%s: the camera could not be shown' % name)
                    continue
                r0, r1 = shot(f0), shot(f1)
                union = np.zeros((240, 640), bool)
                for fp, w in fps.values():
                    union |= fp
                unstable = union & (r0 != r1).any(axis=2)
                if unstable.any():
                    report.append('%s: %d well pixels change between frames (a leaf over the picture?)' % (name, int(unstable.sum())))
                    continue
                for guid, (fp, w) in fps.items():
                    footprints[guid] = (fp, r0, w)
            finally:
                Image.fromarray(real).save(png)
            if not footprints:
                continue
            new = real.copy()
            masks = {'fg_well': np.zeros((240, 640), bool), 'bg_well': np.zeros((240, 640), bool)}
            for guid, (fp, pixels, w) in footprints.items():
                new[fp, :3] = pixels[fp]
                masks['bg_well' if w['scale'] == 'half' else 'fg_well'] |= fp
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
                layers = [l for l in (old.get('layers') or []) if 'well' not in l] + layers
            json.dump({'fg1_block_count': count, 'layers': layers}, open(manifest, 'w'), indent=4)
            pj_json = json.load(open(pj))
            for c in pj_json['map']['cameras']:
                for o in c.get('map_objects', []):
                    guid = o['base']['id']['guid']
                    if guid in footprints and o['anim_id']:
                        baked_list.append({'level': level, 'path': int(path), 'camera': c['name'], 'id': guid, 'anim_id': o['anim_id'], 'pixels': int(footprints[guid][0].sum())})
                        o['anim_id'] = 0
            json.dump(pj_json, open(pj, 'w'), indent=4)
            report.append('%s: baked %d wells, %d footprint pixels' % (name, len(footprints), int(sum(f.sum() for f, _, _ in footprints.values()))))
            print(report[-1], flush=True)
    if os.environ.get('BAKE_ORIGINAL') and not only and not os.environ.get('BAKE_LEVELS'):
        report.append('put back under the cameras own fg/bg layers: %d pixels' % keep_pixels_under_fg1_layers(data, os.environ['BAKE_ORIGINAL']))
    open(os.path.join(work, 'bake_report.txt'), 'w').write('\n'.join(report) + '\n')
    json.dump(baked_list, open(os.path.join(work, 'wells_baked.json'), 'w'), indent=2)
    print('\n'.join(r for r in report if 'baked' not in r))


if __name__ == '__main__':
    main()
