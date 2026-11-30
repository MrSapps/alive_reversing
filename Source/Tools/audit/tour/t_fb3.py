import sys, os, time; sys.path.insert(0,'.'); from tl import *
# Second round of hands-on fixes (fb3). Shots <build>/shots/fb3_<tag>_*.png, TOUR_TAG before/after. Batch 1: click-to-final-routes timing on mines 4, status light, bird portal, gas countdown.
tag = os.environ.get('TOUR_TAG', 'after')
def opts(e):
    for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
def fb(e, name, x, y, scale, w=1400, h=900):
    e.call(cmd='center_view', x=x, y=y, scale=scale, width=w, height=h)
    time.sleep(0.4); e.call(cmd='ping'); time.sleep(0.3)
    png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
    f = os.path.join(SHOTS, 'fb3_%s_%s.png' % (tag, name)); open(f,'wb').write(png); print('SHOT', f, flush=True)
e = Ed('ae','tfb3'); opts(e)
if os.environ.get('TOUR_TIMING') != '0':
    e.open('mines', 4)
    r = e.call(cmd='links', mode='all', scale=1.0)
    print('mines/4 links:', len(r['switchLinks']))
    ws = [(l['writer']['x'], l['writer']['y']) for l in r['switchLinks']]
    w = [i for i in e.items if i['kind']=='map_object' and (i['xpos'], i['ypos']) in ws]
    e.call(cmd='links', mode='selection', scale=1.0)
    for it in w[:6]:
        try: t = e.call(cmd='select_and_time_links', tlv=it['tlvName'], x=it['xpos'], y=it['ypos'])
        except Exception as ex: print('timing failed', ex); break
        print('mines/4 select %s: %d us, layout %d us, %d links, straight pending: %s' % (it['tlvName'], t['micros'], t['layoutMicros'], t['links'], t['straightPending']), flush=True)
for name, level, path, tlv, sc in (('status_light','barracks',14,'status_light',6.0), ('bird_portal','barracks',16,'bird_portal',4.0)):
    e.open(level, path)
    os_ = objs(e, tlv)
    print(name, len(os_))
    for o in os_[:1]:
        cx, cy = (o['spriteX']+o['spriteWidth']/2, o['spriteY']+o['spriteHeight']/2) if o.get('sprite')=='shown' else (o['xpos']+o['width']/2, o['ypos']+o['height']/2)
        print(name, 'sprite', o.get('sprite'), 'box', o['xpos'], o['ypos'], o['width'], o['height'])
        fb(e, name, cx, cy, sc)
        e.call(cmd='select_object_at', tlv=tlv, x=o['xpos'], y=o['ypos'])
        fb(e, name + '_selected', cx, cy, sc)
e.close()
