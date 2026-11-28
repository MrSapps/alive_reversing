#!/usr/bin/env python3
"""Drawing audit: the editor's picture of each drawn type against the game's, per game.

usage: drawing_audit.py <ae|ao> <engine binary> <editor binary> <data dir> <spawn dump dir> <out dir>

<data dir> is used by BOTH the engine (as its working directory) and the editor (--game-data-dir): they must see the same
camera pictures and path files, so there is one argument. The engine is run headless (SDL_VIDEO_DRIVER=offscreen), the editor
with QT_QPA_PLATFORM=offscreen: nothing is shown on the desktop.

Per type: one instance from the spawn dump (a camera where the type has one instance if there is one), the game's screenshot with
only that object (and the camera picture) drawn (`show_only`), the editor's render of the same camera at the same scale with sprites on and
overlays off, and the editor's render with sprites off. The comparison is inside the box of what either draws: the pixels the object
changes in each picture (against the same picture without it) are its footprint, and the contact sheet shows editor | game | difference.
"""
import base64, csv, json, os, socket, struct, subprocess, sys, time
import numpy as np
from PIL import Image, ImageDraw

game, engine, editor, data, dumpdir, out = [os.path.abspath(a) if i else a for i, a in enumerate(sys.argv[1:7])]
data = os.path.abspath(data); out = os.path.abspath(out)
os.makedirs(out, exist_ok=True)
GAME_W, GAME_H = 640, (480 if game == 'ae' else 240)
CAM_W, CAM_H = 368, 240

def run_engine(script_lines, tag):
    s = os.path.join(out, tag + '.txt')
    open(s, 'w').write('timeout 900\n' + '\n'.join(script_lines) + '\nquit\n')
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
    args = ['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', 'timeout', '1000', engine]
    if game == 'ao':
        args.append('-AO')
    args.append('-automation=' + s)
    r = subprocess.run(args, cwd=data, env=env, stdout=open(os.path.join(out, tag + '.log'), 'w'), stderr=subprocess.STDOUT)
    return r.returncode

# 1. what to look at: per TLV type, candidate TLVs from the dump (all the rows each TLV made)
rows = []
for f in sorted(os.listdir(dumpdir)):
    if f.startswith(game + '_') and f.endswith('.tsv'):
        with open(os.path.join(dumpdir, f)) as fh:
            for r in csv.DictReader(fh, delimiter='\t'):
                rows.append(r)
def num(v):
    try:
        return float(v)
    except ValueError:
        return None
rows_of = {}
for r in rows:
    rows_of.setdefault(r['tlv_id'], []).append(r)
count = {}
for r in rows:
    k = (r['level'], r['path'], r['camera'], r['tlv_type'])
    count[k] = count.get(k, 0) + 1
# Objects inside a shadow zone (AUDIT_ZONES=1: only those are compared): the zones of each path from its json, and the amount the game's GetColourAmount gives a point
_zone_cache = {}
def zones_of(level, pth):
    k = (level, pth)
    if k not in _zone_cache:
        zs = []
        try:
            d = json.load(open(os.path.join(data, 'relive_data', game, 'levels', level, pth, 'path.json')))
            for c in d['map']['cameras']:
                for o in c.get('map_objects', []):
                    if o['tlv_type'] == 'shadow_zone':
                        b = o['base']; zs.append((b['top_left_x'], b['top_left_y'], b['bottom_right_x'] - b['top_left_x'], b['bottom_right_y'] - b['top_left_y'], o['scale'], o['rgb']))
        except Exception:
            pass
        _zone_cache[k] = zs
    return _zone_cache[k]
def zone_amount(r):
    # the point the game uses: the object's x and (approximately) its y
    x, y = float(r['x']), float(r['y'])
    best = 0.0
    for (l, t_, w, h, sc, rgb) in zones_of(r['level'], r['path']):
        cxz, cyz = l + int(w / 2) , t_ + int(h / 2)
        mx, my = int(w / 2), int(h / 2)
        if abs(x - cxz) <= mx and abs(y - cyz) <= my:
            cmx = max(0, mx - 75)
            dx = abs(x - cxz)
            a = 1.0 if dx <= cmx else (mx - dx) / max(1, mx - cmx)
            best = max(best, a * abs(max(rgb.values(), key=abs)))
    return best
cands = {}
for t in sorted({r['tlv_type'] for r in rows}):
    tl = {}
    for r in rows:
        if r['tlv_type'] == t and num(r['x']) is not None and r['anim'] not in ('-', ''):
            tl.setdefault(r['tlv_id'], r)
    order = sorted(tl.values(), key=lambda r: (count[(r['level'], r['path'], r['camera'], t)], r['level'], int(r['path']), int(r['camera'])))
    if os.environ.get('AUDIT_ZONES'):
        order = sorted([r for r in order if zone_amount(r) > 20], key=lambda r: -zone_amount(r))
    if order:
        cands[t] = [r['tlv_id'] for r in order[:3]]
print(len(cands), 'types')

# 4. the editor
class Client:
    def __init__(self, path):
        self.s = socket.socket(socket.AF_UNIX)
        for _ in range(300):
            try:
                self.s.connect(path); break
            except OSError:
                time.sleep(0.1)
        else:
            raise RuntimeError('no editor')
        self.n = 0
    def call(self, **cmd):
        self.n += 1; cmd['id'] = self.n
        b = json.dumps(cmd).encode()
        self.s.sendall(struct.pack('<I', len(b)) + b)
        while True:
            h = b''
            while len(h) < 4:
                h += self.s.recv(4 - len(h))
            n = struct.unpack('<I', h)[0]
            d = b''
            while len(d) < n:
                d += self.s.recv(min(1 << 20, n - len(d)))
            m = json.loads(d)
            if m.get('id') == self.n:
                if not m.get('ok'):
                    raise RuntimeError(str(m))
                return m.get('result')

sock = os.path.join(out, 'editor.sock')
if os.path.exists(sock):
    os.remove(sock)
env = dict(os.environ, QT_QPA_PLATFORM='offscreen', ASAN_OPTIONS='detect_leaks=0')
os.makedirs(os.path.join(out, 'recovery'), exist_ok=True)
ed = subprocess.Popen(['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', editor, '--automation-socket=' + sock, '--recovery-dir=' + os.path.join(out, 'recovery'),
                       '--game-data-dir=' + data], cwd=out, env=env, stdout=open(os.path.join(out, 'editor.log'), 'w'), stderr=subprocess.STDOUT)
cl = Client(sock)

def action(name):
    for a in cl.call(cmd='list_actions'):
        if a['objectName'] == name:
            return a
def set_action(name, checked):
    if action(name)['checked'] != checked:
        cl.call(cmd='click', target=name)
        assert action(name)['checked'] == checked

def grab(x, y, scale, w=1500, h=1000):
    r = cl.call(cmd='center_view', x=x, y=y, scale=scale, width=w, height=h)
    cl.call(cmd='ping')
    time.sleep(0.5)
    cl.call(cmd='ping')
    png = base64.b64decode(cl.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
    open(os.path.join(out, 'tmp.png'), 'wb').write(png)
    return Image.open(os.path.join(out, 'tmp.png')).convert('RGB')

def norm(g):
    return g.strip('{}').upper()

# 2. the editor first: what it draws for each candidate TLV
opened = None
SCALE = 2.0
editor_info = {}
def open_tlv(r):
    global opened
    key = (r['level'], r['path'])
    if opened != key:
        cl.call(cmd='open_path', path=os.path.join(data, 'relive_data', game, 'levels', r['level'], r['path'], 'path.json'))
        opened = key
    set_action('actionShowSprites', True)
    set_action('actionShowOverlays', False)
    items = cl.call(cmd='get_scene_items')['items']
    cam = [i for i in items if i['kind'] == 'camera' and i['camName'] == r['camera']][0]
    offx, offy = (256, 120) if cam['width'] >= 1024 else (0, 0)
    mine = [i for i in items if i['kind'] == 'map_object' and norm(i['guid']) == norm(r['tlv_id'])]
    return cam, offx, offy, (mine[0] if mine else None)

chosen = {}
chosen_edit = {}
for t, ids in cands.items():
    for tid in ids:
        first = rows_of[tid][0]
        try:
            cam, offx, offy, it = open_tlv(first)
        except Exception as e:
            print('editor', t, tid, repr(e)); continue
        if it is None or it['sprite'] != 'shown':
            continue
        chosen_edit[t] = (tid, cam, offx, offy, it)
        break
print(len(chosen_edit), 'types the editor draws a sprite for')

# 3. the game's row for that TLV: the object the editor draws (by animation), not just the first the TLV made
def last(n):
    return (n or '').split('/')[-1]
pick = {}
for t, (tid, cam, offx, offy, it) in chosen_edit.items():
    trs = [r for r in rows_of[tid] if num(r['x']) is not None]
    want = last(it['spriteAnimation'])
    exact = [r for r in trs if r['anim'] == want]
    if exact:
        pick[t] = (exact[0], 'animation')
    elif trs:
        pick[t] = (trs[0], 'first row (no row has the editor animation %s: %s)' % (want, sorted({r['anim'] for r in trs})))
cams = sorted({(r['level'], r['path'], r['camera']) for r, _ in pick.values()})
for i, (l, p, c) in enumerate(cams):
    if os.environ.get('AUDIT_REUSE') and os.path.exists('%s/objs_%d.json' % (out, i)):
        continue
    run_engine(['start %s %s %s' % (l, p, c), 'wait_frames 1', 'dump_objects %s/objs_%d.json' % (out, i)], 'phase1_%d' % i)
camidx = {c: i for i, c in enumerate(cams)}
for t, (r, how) in pick.items():
    i = camidx[(r['level'], r['path'], r['camera'])]
    try:
        objs = json.load(open('%s/objs_%d.json' % (out, i)))
    except Exception:
        continue
    for o in objs:
        if o.get('class') == r['class'] and 'x' in o and abs(o['x'] - float(r['x'])) < 0.02 and abs(o['y'] - float(r['y'])) < 0.02:
            chosen[t] = (r, o['type'], o, how)
            break
print(len(chosen), 'types found in the game of', len(pick))

# 4. game screenshots: only the object, and nothing (the camera picture); one engine run per type
cam_bg = {}
for t, (r, typ, o, how) in chosen.items():
    c = (r['level'], r['path'], r['camera'])
    lines = ['start %s %s %s' % c, 'wait_frames 1', 'show_only %s,eFG1 %s %s' % (typ, int(float(r['x'])), int(float(r['y']))), 'wait_frames 1', 'dump_objects %s/gobj_%s.json' % (out, t), 'screenshot %s/game_%s.png' % (out, t)]
    bgfile = '%s/gamebg_%s_%s_%s.png' % ((out,) + c)
    if c not in cam_bg:
        cam_bg[c] = bgfile
        lines += ['show_only eFG1', 'wait_frames 1', 'screenshot ' + bgfile]
    if os.environ.get('AUDIT_REUSE') and os.path.exists('%s/game_%s.png' % (out, t)) and os.path.exists(bgfile):
        continue
    rc = run_engine(lines, 'phase3_' + t)
    if rc != 0:
        print('phase3', t, 'exit', rc)

results = []
for t, (r, typ, o, how) in sorted(chosen.items()):
    if os.environ.get('AUDIT_ONLY') and t not in os.environ['AUDIT_ONLY'].split(','):
        continue
    key = (r['level'], r['path'])
    c = (r['level'], r['path'], r['camera'])
    res = {'type': t, 'level': r['level'], 'path': r['path'], 'camera': r['camera'], 'game_class': r['class'], 'game_type': typ, 'game_anim': o.get('anim', {}).get('id'), 'dump_anim': r['anim'], 'row_chosen_by': how}
    try:
        if opened != key:
            cl.call(cmd='open_path', path=os.path.join(data, 'relive_data', game, 'levels', r['level'], r['path'], 'path.json'))
            opened = key
        set_action('actionShowSprites', True)
        set_action('actionShowOverlays', False)
        items = cl.call(cmd='get_scene_items')['items']
        cam = [i for i in items if i['kind'] == 'camera' and i['camName'] == r['camera']][0]
        offx, offy = (256, 120) if cam['width'] >= 1024 else (0, 0)
        camx, camy = cam['sceneX'] + offx, cam['sceneY'] + offy
        mine = [i for i in items if i['kind'] == 'map_object' and norm(i['guid']) == norm(r['tlv_id'])]
        if not mine:
            res['error'] = 'no editor object with that id'; results.append(res); continue
        it = mine[0]
        res['editor_sprite'] = it['sprite']
        res['editor_animation'] = it['spriteAnimation']
        res['editor_flipped'] = it['spriteFlipped']
        # the object in the game at the time of the picture: the frame it shows, its flip and scale
        frame = 0
        try:
            for go in json.load(open('%s/gobj_%s.json' % (out, t))):
                if go.get('class') == r['class'] and abs(go.get('x', 1e9) - float(r['x'])) < 0.02 and abs(go.get('y', 1e9) - float(r['y'])) < 0.02:
                    res['game_frame'] = go['anim']['frame']; res['game_flip'] = go['anim'].get('flip_x'); res['game_scale'] = go.get('sprite_scale')
                    res['game_anim_at_picture'] = go['anim']['id']
                    frame = go['anim']['frame']
                    break
        except Exception as e:
            res['game_object_error'] = repr(e)
        cl.call(cmd='set_sprite_object', guid=it['guid'])
        best = None
        scan = int(os.environ.get('AUDIT_SCAN', '0'))
        for fr in (list(range(0, scan)) if scan else ([frame, frame + 1] if not os.environ.get('AUDIT_FRAME0') else [0])):
            trial = dict(res)
            trial['frame_used'] = fr
            cl.call(cmd='set_sprite_frame', frame=fr)
            cl.call(cmd='set_sprite_object', guid=it['guid'])
            trial['editor_tooltip'] = it.get('tooltip', '')[:200]
            if it['sprite'] != 'shown':
                trial['error'] = 'editor draws no sprite (%s)' % it['sprite']; break
            gx, gy = camx + CAM_W / 2, camy + CAM_H / 2
            img = grab(gx, gy, SCALE)
            p0 = cl.call(cmd='scene_to_view', x=camx, y=camy)
            x0, y0 = p0['x'], p0['y']
            ed_on = img.crop((x0, y0, x0 + int(CAM_W * SCALE), y0 + int(CAM_H * SCALE))).resize((GAME_W, GAME_H), Image.LANCZOS)
            set_action('actionShowSprites', False)
            img2 = grab(gx, gy, SCALE)
            ed_off = img2.crop((x0, y0, x0 + int(CAM_W * SCALE), y0 + int(CAM_H * SCALE))).resize((GAME_W, GAME_H), Image.LANCZOS)
            set_action('actionShowSprites', True)
            cl.call(cmd='set_sprite_object', guid='')
            g_on = Image.open('%s/game_%s.png' % (out, t)).convert('RGB')
            g_off = Image.open('%s/gamebg_%s_%s_%s.png' % ((out,) + c)).convert('RGB')
            if g_on.size != (GAME_W, GAME_H):
                trial['error'] = 'game screenshot is %s' % (g_on.size,); break
            a_on, a_off = np.asarray(ed_on).astype(int), np.asarray(ed_off).astype(int)
            b_on, b_off = np.asarray(g_on).astype(int), np.asarray(g_off).astype(int)
            # the footprint: pixels the object changes in each picture (a few levels of noise are not the object)
            fe = np.abs(a_on - a_off).sum(2) > 24
            fg = np.abs(b_on - b_off).sum(2) > 24
            # the editor draws every object of the camera, the game picture has only this one: everything is compared inside the editor's sprite box (scene units to game pixels) with a margin
            kx, ky = GAME_W / CAM_W, GAME_H / CAM_H
            pad = 16
            wx0 = max(0, int((it['spriteX'] - camx) * kx) - pad); wx1 = min(GAME_W, int((it['spriteX'] + it['spriteWidth'] - camx) * kx) + pad)
            wy0 = max(0, int((it['spriteY'] - camy) * ky) - pad); wy1 = min(GAME_H, int((it['spriteY'] + it['spriteHeight'] - camy) * ky) + pad)
            win = np.zeros(fe.shape, bool); win[wy0:wy1, wx0:wx1] = True
            fe &= win; fg &= win
            trial['window_px'] = [wx0, wy0, wx1, wy1]
            trial['editor_footprint_px'] = int(fe.sum()); trial['game_footprint_px'] = int(fg.sum())
            # the shift of the editor's footprint that best covers the game's: a real offset moves the whole shape, a different frame or lighting does not
            best_iou, best_shift = -1.0, (0, 0)
            if fe.any() and fg.any():
                for sy in range(-12, 13):
                    for sx in range(-12, 13):
                        sh = np.roll(np.roll(fe, sy, axis=0), sx, axis=1)
                        iou = float((sh & fg).sum()) / max(1, int((sh | fg).sum()))
                        if iou > best_iou:
                            best_iou, best_shift = iou, (sx, sy)
            trial['best_shift_px'] = list(best_shift); trial['iou_at_best_shift'] = round(best_iou, 3)
            union = fe | fg
            trial['footprint_iou'] = round(float((fe & fg).sum()) / max(1, union.sum()), 3)
            if union.any():
                ys, xs = np.nonzero(union)
                bx0, bx1, by0, by1 = int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1
            else:
                bx0, bx1, by0, by1 = 0, 1, 0, 1
            trial['box_px'] = [bx0, by0, bx1, by1]
            d = np.abs(a_on - b_on)[by0:by1, bx0:bx1].sum(2)
            trial['mean_abs_diff_in_box'] = round(float(np.abs(a_on - b_on)[by0:by1, bx0:bx1].mean()), 2)
            trial['pct_px_differing_gt_32'] = round(float((d > 32).mean() * 100), 1)
            trial['pct_px_differing_gt_0'] = round(float((d > 0).mean() * 100), 1)
            # the same comparison for the picture without the object (the background: how much of the difference is not the object)
            db = np.abs(a_off - b_off)[by0:by1, bx0:bx1].sum(2)
            trial['background_pct_differing_gt_32'] = round(float((db > 32).mean() * 100), 1)
            # the same comparison with the shadow zone effect switched off: the effect must bring the editor closer to the game
            trial['zone_amount'] = zone_amount(r)
            set_action('actionShowShadowZones', False)
            cl.call(cmd='set_sprite_object', guid=it['guid'])
            img3 = grab(gx, gy, SCALE)
            cl.call(cmd='set_sprite_object', guid='')
            ed_noz = np.asarray(img3.crop((x0, y0, x0 + int(CAM_W * SCALE), y0 + int(CAM_H * SCALE))).resize((GAME_W, GAME_H), Image.LANCZOS)).astype(int)
            set_action('actionShowShadowZones', True)
            trial['mean_abs_diff_effect_off'] = round(float(np.abs(ed_noz - b_on)[by0:by1, bx0:bx1].mean()), 2)
            trial['mean_abs_diff_effect_on'] = trial['mean_abs_diff_in_box']
            # centre of the footprints, game pixels
            def cen(m):
                if not m.any():
                    return None
                ys, xs = np.nonzero(m); return [round(float(xs.mean()), 1), round(float(ys.mean()), 1)]
            trial['editor_footprint_centre'] = cen(fe); trial['game_footprint_centre'] = cen(fg)
            def bbox(m):
                if not m.any():
                    return None
                ys, xs = np.nonzero(m); return [int(xs.max() - xs.min() + 1), int(ys.max() - ys.min() + 1)]
            trial['editor_footprint_size'] = bbox(fe); trial['game_footprint_size'] = bbox(fg)
            # the sheet row: editor | game | difference, the box padded and magnified
            pad = 12
            cx0, cy0, cx1, cy1 = max(0, bx0 - pad), max(0, by0 - pad), min(GAME_W, bx1 + pad), min(GAME_H, by1 + pad)
            k = max(1, min(6, 200 // max(1, max(cx1 - cx0, cy1 - cy0))))
            def crop(im):
                return im.crop((cx0, cy0, cx1, cy1)).resize(((cx1 - cx0) * k, (cy1 - cy0) * k), Image.NEAREST)
            diff = Image.fromarray(np.clip(np.abs(a_on - b_on), 0, 255).astype('uint8'))
            trial['_row'] = (crop(ed_on), crop(g_on), crop(diff))
            os.makedirs(os.path.join(out, 'rows'), exist_ok=True)
            ed_on.save(os.path.join(out, 'rows', t + '_editor.png')); ed_off.save(os.path.join(out, 'rows', t + '_editor_nosprites.png'))

            if 'error' in trial:
                best = trial; break
            if best is None or trial['footprint_iou'] > best['footprint_iou']:
                best = trial
        res = best
        # what the game did between the spawn and the picture, and what differs from the editor's drawing
        causes = []
        if res.get('game_anim_at_picture') and res['editor_animation'].split('/')[-1] != res['game_anim_at_picture']:
            causes.append('the game shows another animation (%s)' % res['game_anim_at_picture'])
        if res.get('game_flip') is not None and res['game_flip'] != res['editor_flipped']:
            causes.append('facing differs (the game turned it at run time)')
        try:
            gobj = [go for go in json.load(open('%s/gobj_%s.json' % (out, t))) if go.get('class') == r['class']]
            near = [go for go in gobj if abs(go.get('x', 1e9) - float(r['x'])) < 40 and abs(go.get('y', 1e9) - float(r['y'])) < 60]
            res['game_moved_px'] = round(min([abs(go['x'] - float(r['x'])) + abs(go['y'] - float(r['y'])) for go in near]), 1) if near else None
            if not near or res['game_moved_px'] > 1.0:
                causes.append('the object moves at run time (%s px between spawn and the picture)' % res['game_moved_px'])
        except Exception:
            pass
        res['causes'] = causes
    except Exception as e:
        res['error'] = repr(e)
    results.append(res)
    print(t, {k: v for k, v in res.items() if k not in ('_row', 'editor_tooltip')}, flush=True)

for t in sorted(cands):
    if t not in chosen_edit:
        results.append({'type': t, 'error': 'editor draws no sprite for any candidate'})
    elif t not in chosen:
        results.append({'type': t, 'error': 'no game object matched the dump row (class and position)', 'dump_animations': sorted({r['anim'] for r in rows_of[chosen_edit[t][0]]})})
ed.terminate()

# the contact sheet
rows_ok = [r for r in results if '_row' in r]
if rows_ok:
    cw = max(sum(i.size[0] for i in r['_row']) + 40 for r in rows_ok)
    rh = [max(i.size[1] for i in r['_row']) + 36 for r in rows_ok]
    sheet = Image.new('RGB', (cw, sum(rh)), (30, 30, 30))
    dr = ImageDraw.Draw(sheet)
    y = 0
    for r, h in zip(rows_ok, rh):
        dr.text((4, y + 2), '%s  %s p%s cam%s  editor | game | difference   IoU %s  mean diff %s  >32: %s%%  anim game %s' % (r['type'], r['level'], r['path'], r['camera'], r['footprint_iou'], r['mean_abs_diff_in_box'], r['pct_px_differing_gt_32'], r['game_anim']), fill=(255, 255, 255))
        x = 4
        for im in r['_row']:
            sheet.paste(im, (x, y + 16)); x += im.size[0] + 16
        y += h
    sheet.save(os.path.join(out, 'contact_sheet_%s%s.png' % (game, '_only' if os.environ.get('AUDIT_ONLY') else '')))
for r in results:
    r.pop('_row', None)
json.dump(results, open(os.path.join(out, 'audit_%s%s.json' % (game, '_only' if os.environ.get('AUDIT_ONLY') else '')), 'w'), indent=1)
print('done', len(rows_ok), 'compared of', len(cands))
