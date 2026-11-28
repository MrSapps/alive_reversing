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

# 1. what to look at: per TLV type, candidate rows from the dump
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
by_type = {}
for r in rows:
    if num(r['x']) is None or r['anim'] in ('-', '') or r['class'] in ('', '-'):
        continue
    by_type.setdefault(r['tlv_type'], []).append(r)
count = {}
for r in rows:
    k = (r['level'], r['path'], r['camera'], r['tlv_type'])
    count[k] = count.get(k, 0) + 1
cands = {}
for t, rs in sorted(by_type.items()):
    rs = sorted(rs, key=lambda r: (count[(r['level'], r['path'], r['camera'], t)], r['level'], int(r['path']), int(r['camera'])))
    cands[t] = rs[:2]
print(len(cands), 'types')

# 2. the game's objects at those cameras: which type name and where
cams = sorted({(r['level'], r['path'], r['camera']) for rs in cands.values() for r in rs})
# one engine run per camera (several `start`s in one run have crashed the engine in AO)
for i, (l, p, c) in enumerate(cams):
    if os.path.exists('%s/objs_%d.json' % (out, i)):
        continue
    run_engine(['start %s %s %s' % (l, p, c), 'wait_frames 3', 'dump_objects %s/objs_%d.json' % (out, i)], 'phase1_%d' % i)
camidx = {c: i for i, c in enumerate(cams)}
chosen = {}
for t, rs in cands.items():
    for r in rs:
        i = camidx[(r['level'], r['path'], r['camera'])]
        try:
            objs = json.load(open('%s/objs_%d.json' % (out, i)))
        except Exception:
            continue
        for o in objs:
            if o.get('class') == r['class'] and 'x' in o and abs(o['x'] - float(r['x'])) < 0.02 and abs(o['y'] - float(r['y'])) < 0.02:
                chosen[t] = (r, o['type'], o)
                break
        if t in chosen:
            break
print(len(chosen), 'types found in the game of', len(cands))

# 3. game screenshots: only the object, and nothing (the camera picture)
# One engine run per type: a `start` after a `show_only` in the same run trips a use after free in the engine's quicksave (WriteListOrder, found by this audit)
cam_bg = {}
for t, (r, typ, o) in chosen.items():
    c = (r['level'], r['path'], r['camera'])
    lines = ['start %s %s %s' % c, 'wait_frames 3', 'show_only %s %s %s' % (typ, int(float(r['x'])), int(float(r['y']))), 'wait_frames 2', 'screenshot %s/game_%s.png' % (out, t)]
    bgfile = '%s/gamebg_%s_%s_%s.png' % ((out,) + c)
    if c not in cam_bg:
        cam_bg[c] = bgfile
        lines += ['show_only eNothingAtAll', 'wait_frames 2', 'screenshot ' + bgfile]
    if os.environ.get('AUDIT_REUSE') and os.path.exists('%s/game_%s.png' % (out, t)) and os.path.exists(bgfile):
        continue
    rc = run_engine(lines, 'phase3_' + t)
    if rc != 0:
        print('phase3', t, 'exit', rc)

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

results = []
opened = None
SCALE = 2.0
for t, (r, typ, o) in sorted(chosen.items()):
    key = (r['level'], r['path'])
    c = (r['level'], r['path'], r['camera'])
    res = {'type': t, 'level': r['level'], 'path': r['path'], 'camera': r['camera'], 'game_class': r['class'], 'game_type': typ, 'game_anim': o.get('anim', {}).get('id'), 'dump_anim': r['anim']}
    try:
        if opened != key:
            cl.call(cmd='open_path', path=os.path.join(data, 'relive_data', game, 'levels', r['level'], r['path'], 'path.json'))
            opened = key
        set_action('actionShowSprites', True)
        set_action('actionShowOverlays', False)
        items = cl.call(cmd='get_scene_items')['items']
        cam = [i for i in items if i['kind'] == 'camera' and i['camName'] == r['camera']][0]
        offx, offy = (258, 114) if cam['width'] >= 1024 else (0, 0)
        camx, camy = cam['sceneX'] + offx, cam['sceneY'] + offy
        mine = [i for i in items if i['kind'] == 'map_object' and norm(i['guid']) == norm(r['tlv_id'])]
        if not mine:
            res['error'] = 'no editor object with that id'; results.append(res); continue
        it = mine[0]
        res['editor_sprite'] = it['sprite']
        res['editor_tooltip'] = it.get('tooltip', '')[:200]
        if it['sprite'] != 'shown':
            res['error'] = 'editor draws no sprite (%s)' % it['sprite']; results.append(res); continue
        gx, gy = camx + CAM_W / 2, camy + CAM_H / 2
        img = grab(gx, gy, SCALE)
        p0 = cl.call(cmd='scene_to_view', x=camx, y=camy)
        x0, y0 = p0['x'], p0['y']
        ed_on = img.crop((x0, y0, x0 + int(CAM_W * SCALE), y0 + int(CAM_H * SCALE))).resize((GAME_W, GAME_H), Image.LANCZOS)
        set_action('actionShowSprites', False)
        img2 = grab(gx, gy, SCALE)
        ed_off = img2.crop((x0, y0, x0 + int(CAM_W * SCALE), y0 + int(CAM_H * SCALE))).resize((GAME_W, GAME_H), Image.LANCZOS)
        set_action('actionShowSprites', True)
        g_on = Image.open('%s/game_%s.png' % (out, t)).convert('RGB')
        g_off = Image.open('%s/gamebg_%s_%s_%s.png' % ((out,) + c)).convert('RGB')
        if g_on.size != (GAME_W, GAME_H):
            res['error'] = 'game screenshot is %s' % (g_on.size,); results.append(res); continue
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
        res['window_px'] = [wx0, wy0, wx1, wy1]
        res['editor_footprint_px'] = int(fe.sum()); res['game_footprint_px'] = int(fg.sum())
        union = fe | fg
        res['footprint_iou'] = round(float((fe & fg).sum()) / max(1, union.sum()), 3)
        if union.any():
            ys, xs = np.nonzero(union)
            bx0, bx1, by0, by1 = int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1
        else:
            bx0, bx1, by0, by1 = 0, 1, 0, 1
        res['box_px'] = [bx0, by0, bx1, by1]
        d = np.abs(a_on - b_on)[by0:by1, bx0:bx1].sum(2)
        res['mean_abs_diff_in_box'] = round(float(np.abs(a_on - b_on)[by0:by1, bx0:bx1].mean()), 2)
        res['pct_px_differing_gt_32'] = round(float((d > 32).mean() * 100), 1)
        res['pct_px_differing_gt_0'] = round(float((d > 0).mean() * 100), 1)
        # the same comparison for the picture without the object (the background: how much of the difference is not the object)
        db = np.abs(a_off - b_off)[by0:by1, bx0:bx1].sum(2)
        res['background_pct_differing_gt_32'] = round(float((db > 32).mean() * 100), 1)
        # centre of the footprints, game pixels
        def cen(m):
            if not m.any():
                return None
            ys, xs = np.nonzero(m); return [round(float(xs.mean()), 1), round(float(ys.mean()), 1)]
        res['editor_footprint_centre'] = cen(fe); res['game_footprint_centre'] = cen(fg)
        # the sheet row: editor | game | difference, the box padded and magnified
        pad = 12
        cx0, cy0, cx1, cy1 = max(0, bx0 - pad), max(0, by0 - pad), min(GAME_W, bx1 + pad), min(GAME_H, by1 + pad)
        k = max(1, min(6, 200 // max(1, max(cx1 - cx0, cy1 - cy0))))
        def crop(im):
            return im.crop((cx0, cy0, cx1, cy1)).resize(((cx1 - cx0) * k, (cy1 - cy0) * k), Image.NEAREST)
        diff = Image.fromarray(np.clip(np.abs(a_on - b_on), 0, 255).astype('uint8'))
        res['_row'] = (crop(ed_on), crop(g_on), crop(diff))
        os.makedirs(os.path.join(out, 'rows'), exist_ok=True)
        ed_on.save(os.path.join(out, 'rows', t + '_editor.png')); ed_off.save(os.path.join(out, 'rows', t + '_editor_nosprites.png'))
    except Exception as e:
        res['error'] = repr(e)
    results.append(res)
    print(t, {k: v for k, v in res.items() if k not in ('_row', 'editor_tooltip')}, flush=True)

cl.call(cmd='close', target='mainWindow') if False else None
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
    sheet.save(os.path.join(out, 'contact_sheet_%s.png' % game))
for r in results:
    r.pop('_row', None)
json.dump(results, open(os.path.join(out, 'audit_%s.json' % game), 'w'), indent=1)
print('done', len(rows_ok), 'compared of', len(cands))
