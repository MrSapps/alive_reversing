import sys, os, time; sys.path.insert(0,'.'); from tl import *
# The pulley (A3): AE barracks path 13 camera 14, the lift at (150,200) and its pulley at (176,118). TOUR_TAG before/after, TOUR_ED the editor to use.
tag = os.environ.get('TOUR_TAG', 'after')
e = Ed('ae','tpulley')
for a in ('actionShowSprites','actionShowLayers','actionShowOverlays'): e.setact(a, True)
e.open('barracks', 13)
for name, x, y, sc in (('lift', 190, 180, 3.0),):
    e.call(cmd='center_view', x=x, y=y, scale=sc, width=1000, height=700); time.sleep(0.5); e.call(cmd='ping'); time.sleep(0.3)
    png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
    f = os.path.join(SHOTS, 'fb3_pulley_%s_%s.png' % (name, tag)); open(f,'wb').write(png); print('SHOT', f, flush=True)
e.select = e.call(cmd='select_object_at', tlv='pulley', x=176, y=118)
time.sleep(0.4); e.call(cmd='ping'); time.sleep(0.3)
png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
f = os.path.join(SHOTS, 'fb3_pulley_selected_%s.png' % tag); open(f,'wb').write(png); print('SHOT', f, flush=True)
e.close()
