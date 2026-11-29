#!/usr/bin/env python3
"""Screenshots of the editor's shadow zone effect on a real camera: usage: shadow_shots.py <editor> <data dir> <game ae|ao> <level> <path> <camera> <out prefix> [zone index to move]
Sprites on, camera layers on, the zone rectangles visible; effect on and off; and the zone dragged to cover another object."""
import base64, json, os, socket, struct, subprocess, sys, time
editor, data, game, level, path, camera, prefix = sys.argv[1:8]
out = os.path.dirname(prefix); os.makedirs(out, exist_ok=True)
sock = prefix + '.sock'
if os.path.exists(sock): os.remove(sock)
env = dict(os.environ, QT_QPA_PLATFORM='offscreen', ASAN_OPTIONS='detect_leaks=0')
os.makedirs(prefix + '_recovery', exist_ok=True)
p = subprocess.Popen(['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', os.path.abspath(editor), '--automation-socket=' + sock, '--recovery-dir=' + prefix + '_recovery', '--game-data-dir=' + data], cwd=out, env=env, stdout=open(prefix + '_editor.log', 'w'), stderr=subprocess.STDOUT)
class C:
    def __init__(s):
        s.s = socket.socket(socket.AF_UNIX)
        for _ in range(300):
            try: s.s.connect(sock); break
            except OSError: time.sleep(0.1)
        s.n = 0
    def call(s, **cmd):
        s.n += 1; cmd['id'] = s.n; b = json.dumps(cmd).encode(); s.s.sendall(struct.pack('<I', len(b)) + b)
        while True:
            h = b''
            while len(h) < 4: h += s.s.recv(4 - len(h))
            n = struct.unpack('<I', h)[0]; d = b''
            while len(d) < n: d += s.s.recv(min(1 << 20, n - len(d)))
            m = json.loads(d)
            if m.get('id') == s.n:
                if not m.get('ok'): raise RuntimeError(str(m))
                return m.get('result')
cl = C()
def actions(): return {a['objectName']: a for a in cl.call(cmd='list_actions')}
def setact(name, on):
    if actions()[name]['checked'] != on: cl.call(cmd='click', target=name)
cl.call(cmd='open_path', path=os.path.join(data, 'relive_data', game, 'levels', level, path, 'path.json'))
setact('actionShowSprites', True); setact('actionShowLayers', True); setact('actionShowOverlays', True); setact('actionShowShadowZones', True)
items = cl.call(cmd='get_scene_items')['items']
cam = [i for i in items if i['kind'] == 'camera' and i['camName'] == camera][0]
offx, offy = (256, 120) if cam['width'] >= 1024 else (0, 0)
cx, cy = cam['sceneX'] + offx, cam['sceneY'] + offy
scale = 3.0
def shot(name):
    cl.call(cmd='center_view', x=cx + 184, y=cy + 120, scale=scale, width=1500, height=900)
    time.sleep(0.5); cl.call(cmd='ping'); time.sleep(0.3)
    png = base64.b64decode(cl.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
    f = '%s_%s.png' % (prefix, name); open(f, 'wb').write(png); print('SCREENSHOT', f, flush=True)
shot('effect_on')
setact('actionShowShadowZones', False); shot('effect_off'); setact('actionShowShadowZones', True)
# a zone in this camera, and the sprites in it
zones = [i for i in items if i['kind'] == 'map_object' and i['tlvName'] == 'shadow_zone' and cx - 150 <= i["xpos"] <= cx + 380 and cy - 150 <= i["ypos"] <= cy + 250]
sprites = [i for i in items if i['kind'] == 'map_object' and i.get('sprite') == 'shown' and i['tlvName'] != 'shadow_zone' and cx <= i['xpos'] <= cx + 368 and cy <= i['ypos'] <= cy + 240]
print('zones', len(zones), 'sprites', [(s['tlvName'], s['xpos'], s['ypos']) for s in sprites][:10])
if zones and sprites:
    zone = zones[int(sys.argv[8]) if len(sys.argv) > 8 else 0]
    # drag-select the zone alone: a rubber band just inside its rectangle can select other objects, so select by clicking its tree row after selecting by rubber band over its corner
    def view(x, y): r = cl.call(cmd='scene_to_view', x=x, y=y); return r['x'], r['y']
    # the sprite to cover: the one farthest from the zone
    zc = (zone['xpos'] + zone['width'] / 2, zone['ypos'] + zone['height'] / 2)
    target = max(sprites, key=lambda s: (s['xpos'] - zc[0]) ** 2 + (s['ypos'] - zc[1]) ** 2)
    a = view(zone['xpos'] + 1, zone['ypos'] + 1); b = view(zone['xpos'] + 6, zone['ypos'] + 6)
    cl.call(cmd='drag', target='@visible:graphicsView', **{'from': {'x': a[0] - 4, 'y': a[1] - 4}, 'to': {'x': b[0] + 4, 'y': b[1] + 4}})
    for field, value in (('xpos', int(target['xpos'] + target.get('width', 20) / 2 - zone['width'] / 2)), ('ypos', int(target['ypos'] + target.get('height', 20) / 2 - zone['height'] / 2))):
        cl.call(cmd='click_tree_item', target='treeWidget', row_text=field); cl.call(cmd='set_value', target='propertyEditor_' + field, value=value)
    shot('zone_moved_on')
    setact('actionShowShadowZones', False); shot('zone_moved_off')
p.terminate()
