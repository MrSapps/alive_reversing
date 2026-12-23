import sys, os, time; sys.path.insert(0,'.'); from tl import *
# Show all links on busy original paths: how long the layout takes (Debug + ASan, offscreen), and screenshots (TOUR_TAG before/after).
tag = os.environ.get('TOUR_TAG', 'after')
def opts(e):
    for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
e = Ed('ae','tfb1l'); opts(e)
for level, path in (('mines',4),('feeco_depot',3),('barracks',1),('brewery',2)):
    e.open(level,path)
    mo = [i for i in e.items if i['kind']=='map_object']
    r = e.call(cmd='links', mode='all', scale=1.0, measure=True)
    drawn = r.get('drawn')
    if drawn is not None:
        bent = sum(1 for d in drawn if len(d['line'])>2)
        print('%s/%d: %d objects, %d lines (%d bent, %d with a label), full routes %.1f ms, zoom step %.1f ms, object drag step %.1f ms' % (level, path, len(mo), len(drawn), bent, sum(1 for d in drawn if d['labelBox']), r['fullMicros']/1000.0, r['zoomStepMicros']/1000.0, r['modelChangeStepMicros']/1000.0), flush=True)
    sw = r['switchLinks']
    if sw:
        w = sw[0]['writer']
        e.call(cmd='center_view', x=w['x'], y=w['y'], scale=1.0, width=2200, height=1000)
        time.sleep(0.5); e.call(cmd='ping'); time.sleep(0.3)
        png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
        f = os.path.join(SHOTS, 'fb1_%s_links_%s_%d.png' % (tag, level, path)); open(f,'wb').write(png); print('SHOT', f, flush=True)
e.close()
