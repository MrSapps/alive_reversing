import sys, os, time, json, io; sys.path.insert(0,'.'); from tl import *
from PIL import Image
# Pixel proof of the tint and recolour previews: the editor's slig and rock sack of AO Stock Yards path 2 camera 3, enlarged, against the game's screenshot (build-ui/gas/game_recolour_sy2_3.png, 640x240 = 0.625 of the 1024x480 camera) enlarged the same way.
tag = os.environ.get('TOUR_TAG', 'after'); Z = 4.0
e = Ed('ao','trecol')
for a in ('actionShowSprites','actionShowLayers','actionShowShadowZones'): e.setact(a, True)
e.setact('actionShowOverlays', False)
e.open('stock_yards', 2)
e.call(cmd='resize_window', width=1900, height=1150); time.sleep(0.5); e.call(cmd='ping')
game = Image.open(os.path.join(SHOTS, '..', 'gas', 'game_recolour_sy2_3.png')).convert('RGB')
for o in e.items:
    if not (o['kind']=='map_object' and o['tlvName'] in ('slig','rock_sack') and 1024 <= o['xpos'] < 2048): continue
    cx, cy = o['spriteX'] + o['spriteWidth']/2, o['spriteY'] + o['spriteHeight']/2
    e.call(cmd='center_view', x=cx, y=cy, scale=Z, width=900, height=600); time.sleep(0.4); e.call(cmd='ping'); time.sleep(0.3)
    img = Image.open(io.BytesIO(base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64']))).convert('RGB')
    a = e.call(cmd='scene_to_view', x=o['spriteX'], y=o['spriteY']); b = e.call(cmd='scene_to_view', x=o['spriteX']+o['spriteWidth'], y=o['spriteY']+o['spriteHeight'])
    box = (max(0,a['x']), max(0,a['y']), min(img.width,b['x']), min(img.height,b['y']))
    # the game's region of the same scene rectangle (camera 3 starts at x 1024), enlarged by Z / 0.625
    gbox = ((o['spriteX']-1024)*0.625, o['spriteY']*0.625, (o['spriteX']+o['spriteWidth']-1024)*0.625, (o['spriteY']+o['spriteHeight'])*0.625)
    gcrop = game.crop(tuple(int(v) for v in gbox)).resize((int(box[2]-box[0]), int(box[3]-box[1])), Image.NEAREST)
    ecrop = img.crop(tuple(int(v) for v in box))
    n = ecrop.width * ecrop.height
    diffs = [[abs(p[c]-q[c]) for c in range(3)] for p, q in zip(ecrop.getdata(), gcrop.getdata())]
    mean = [sum(d[c] for d in diffs)/n for c in range(3)]; mx = [max(d[c] for d in diffs) for c in range(3)]
    mg = [sum(p[c] for p in gcrop.getdata())/n for c in range(3)]; me = [sum(p[c] for p in ecrop.getdata())/n for c in range(3)]
    print(o['tlvName'], 'image', img.size, 'region', ecrop.size, 'mean colour game', [round(v,1) for v in mg], 'editor', [round(v,1) for v in me], 'mean abs diff', [round(v,1) for v in mean], 'max', mx, flush=True)
    img.save(os.path.join(SHOTS, 'fb3_%s_proof_%s_editor.png' % (tag, o['tlvName']))); gcrop.save(os.path.join(SHOTS, 'fb3_%s_proof_%s_game.png' % (tag, o['tlvName'])))
e.close()
