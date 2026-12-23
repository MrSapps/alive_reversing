import sys, time; sys.path.insert(0,'.'); from tl import *
# Tab switch and a fast scroll on the biggest AE path: placeholder paints, pictures decoded inside a paint, time of the switch.
e = Ed('ae','tflash')
def rep(): return e.call(cmd='memory_report')
e.open('mines',4); time.sleep(1.5); e.call(cmd='ping')
sc = [i for i in e.call(cmd='get_scene_items')['items'] if i['kind']=='camera']
def view(c): e.call(cmd='center_view', x=c['sceneX']+184, y=c['sceneY']+130, scale=1.0, width=1400, height=900)
for c in sc[:6]: view(c)
time.sleep(1); e.call(cmd='ping')
e.open('credits',1); time.sleep(1); e.call(cmd='ping')
r0 = rep()
t0 = time.time(); e.open('mines',4); dt = time.time()-t0
e.call(cmd='ping'); r1 = rep()
print('tab switch back: %.0f ms, placeholders %d, sync decodes %d, decoded %d pics' % (dt*1000, r1['placeholders']-r0['placeholders'], r1['syncDecodes']-r0['syncDecodes'], r1['decodedCount']))
time.sleep(1.5); e.call(cmd='ping'); r2 = rep()
print('after idle: placeholders total +%d, decoded %d' % (r2['placeholders']-r0['placeholders'], r2['decodedCount']))
t0 = time.time()
for c in sc: view(c)
dt = time.time()-t0; r3 = rep()
print('fast scroll over %d cameras: %.0f ms (%.1f ms per step), placeholders +%d, sync decodes +%d' % (len(sc), dt*1000, dt*1000/len(sc), r3['placeholders']-r2['placeholders'], r3['syncDecodes']-r2['syncDecodes']))
e.close()
