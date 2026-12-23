import sys, glob, json, os, subprocess; sys.path.insert(0,'.'); from tl import *
# Ten biggest AE paths in tabs: the decoded pictures, the budget, the sprites and the process's RSS; the open time of the biggest; scrolling a path end to end; switching tabs.
# TOUR_EAGER=1 makes every picture decode at once (what the editor did before the decoded budget), TOUR_BUDGET_MB sets the budget.
data = DATA['ae']
paths = []
for f in glob.glob(os.path.join(data,'relive_data/ae/levels/*/*/path.json')):
    m = json.load(open(f)); paths.append((len(m['map']['cameras']), sum(len(c['map_objects']) for c in m['map']['cameras']), f))
paths.sort(reverse=True)
top = paths[:10]
if os.environ.get('TOUR_EAGER'): os.environ['RELIVE_EDITOR_EAGER_PICTURES']='1'
e = Ed('ae','tmem3')
MB = 1048576.0
def rep(budget=None):
    cmd = dict(cmd='memory_report')
    if budget is not None: cmd['budget_mb'] = budget
    r = e.call(**cmd); return r
bud = int(os.environ.get('TOUR_BUDGET_MB','256'))
rep(None) if False else None
first = True
for cams, n, f in top:
    lvl = f.split('/levels/')[1].split('/')
    t0 = time.time(); e.open(lvl[0], int(lvl[1])); dt = time.time()-t0
    if first:
        rep(bud); first = False
    time.sleep(1.2); e.call(cmd='ping')
    r = rep()
    print('%-16s p%-2s cams %2d  open %.2fs  decoded %6.1f MiB (%d pics)  budget %d  sprites %.1f  RSS %6.1f MiB' % (lvl[0], lvl[1], cams, dt, r['decodedBytes']/MB, r['decodedCount'], r['budgetBytes']//1048576, r['spriteBytes']/MB, r['rssBytes']/MB), flush=True)
# scroll the last tab end to end
e.call(cmd='ping')
last = top[-1][2].split('/levels/')[1].split('/')
sc = [i for i in e.call(cmd='get_scene_items')['items'] if i['kind']=='camera']
for c in sc:
    e.call(cmd='center_view', x=c['sceneX']+184, y=c['sceneY']+130, scale=1.0, width=1400, height=900)
    time.sleep(0.15)
time.sleep(1.5); e.call(cmd='ping')
r = rep(); print('after scrolling the last path end to end: decoded %.1f MiB (%d pics) RSS %.1f MiB' % (r['decodedBytes']/MB, r['decodedCount'], r['rssBytes']/MB), flush=True)
# switch to the first tab and back: what is decoded follows the current tab
e.open(top[0][2].split('/levels/')[1].split('/')[0], int(top[0][2].split('/levels/')[1].split('/')[1]))
time.sleep(1.5); e.call(cmd='ping'); r = rep(); print('switched to the biggest path: decoded %.1f MiB (%d pics) RSS %.1f MiB' % (r['decodedBytes']/MB, r['decodedCount'], r['rssBytes']/MB), flush=True)
e.close()
