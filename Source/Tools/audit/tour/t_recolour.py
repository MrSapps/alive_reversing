import sys, os, time, io; sys.path.insert(0,'.'); from tl import *
# Item 18 / 7 proof: the editor's preview of a slig and a rock sack at the game's own camera and scale (AO 640x240 of a 1024x480 camera = 0.625), saved next to the game screenshot (build-ui/gas/game_recolour_sy2_3.png)
tag = os.environ.get('TOUR_TAG', 'after')
e = Ed('ao','trecol'); time.sleep(1.0); e.call(cmd='resize_window', width=1900, height=1150)
for a in ('actionShowSprites','actionShowLayers','actionShowOverlays','actionShowShadowZones'): e.setact(a, True)
e.open('stock_yards', 2)
e.call(cmd='center_view', x=1536, y=240, scale=0.625, width=640, height=240)
time.sleep(0.5); e.call(cmd='ping'); time.sleep(0.3)
png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
import json as _j
boxes = {}
for o in e.items:
    if o['kind']=='map_object' and o['tlvName'] in ('slig','rock_sack') and 1024 <= o['xpos'] < 2048:
        a = e.call(cmd='scene_to_view', x=o['spriteX'], y=o['spriteY']); b = e.call(cmd='scene_to_view', x=o['spriteX']+o['spriteWidth'], y=o['spriteY']+o['spriteHeight'])
        boxes[o['tlvName']] = [a['x'], a['y'], b['x'], b['y'], o['spriteX'], o['spriteY'], o['spriteWidth'], o['spriteHeight']]
open(os.path.join(SHOTS, 'fb3_%s_recolour_boxes.json' % tag), 'w').write(_j.dumps(boxes))
f = os.path.join(SHOTS, 'fb3_%s_recolour_sy2_3.png' % tag); open(f,'wb').write(png); print('SHOT', f, flush=True)
for o in e.items:
    if o['kind']=='map_object' and o['tlvName'] in ('slig','rock_sack') and 1024 <= o['xpos'] < 2048:
        print(o['tlvName'], o['sprite'], o.get('spriteX'), o.get('spriteY'), o.get('spriteWidth'), o.get('spriteHeight'))
e.close()
