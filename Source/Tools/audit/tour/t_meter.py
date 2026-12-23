import sys, os, time; sys.path.insert(0,'.'); from tl import *
tag = os.environ.get('TOUR_TAG', 'after')
e = Ed('ae','tmeter'); time.sleep(1.0)
for a in ('actionShowSprites','actionShowLayers','actionShowOverlays'): e.setact(a, True)
for name, level, path, x, y in (('bw4_18','bonewerkz',4,2432,311), ('mines6_2','mines',6,1000,320)):
    e.open(level, path)
    e.call(cmd='center_view', x=x+40, y=y+30, scale=2.5, width=1000, height=700)
    time.sleep(0.5); e.call(cmd='ping'); time.sleep(0.3)
    png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
    f = os.path.join(SHOTS, 'fb3_%s_meter_%s.png' % (tag, name)); open(f,'wb').write(png); print('SHOT', f, flush=True)
e.close()
