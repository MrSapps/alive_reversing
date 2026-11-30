import sys, os, time; sys.path.insert(0,'.'); from tl import *
# Item 18: the recolour (.pal colour change) in the previews. AO Stock Yards path 2 camera 3 (a slig and a rock sack): TOUR_TAG before/after, TOUR_AO_DATA must be a converted AO data dir.
tag = os.environ.get('TOUR_TAG', 'after')
e = Ed('ao','trecol')
for a in ('actionShowSprites','actionShowLayers','actionShowOverlays'): e.setact(a, True)
e.open('stock_yards', 2)
e.call(cmd='center_view', x=1400, y=300, scale=0.9, width=1000, height=520)
time.sleep(0.5); e.call(cmd='ping'); time.sleep(0.3)
png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
f = os.path.join(SHOTS, 'fb3_%s_recolour_sy2_3.png' % tag); open(f,'wb').write(png); print('SHOT', f, flush=True)
e.close()
