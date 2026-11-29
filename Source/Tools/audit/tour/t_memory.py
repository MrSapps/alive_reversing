import sys, glob, json, os, subprocess; sys.path.insert(0,'.'); from tl import *
# Memory: the ten biggest AE paths open in tabs at once, then 1000 edits of one of them (RSS of the editor process, an ASan build)
data = DATA['ae']
paths = []
for f in glob.glob(os.path.join(data,'relive_data/ae/levels/*/*/path.json')):
    m = json.load(open(f)); n = sum(len(c['map_objects']) for c in m['map']['cameras'])
    pics = sum(os.path.getsize(p) for p in glob.glob(os.path.join(os.path.dirname(f), '*.png')))
    paths.append((len(m['map']['cameras']), n, pics, f))
paths.sort(reverse=True)
top = paths[:10]
e = Ed('ae','tmem')
def rss():
    for l in subprocess.run(['ps','-eo','pid,rss,args'],capture_output=True,text=True).stdout.splitlines():
        if e.sock in l and 'relive-editor' in l and 'systemd-run' not in l:
            return int(l.split()[1])//1024
    return -1
print('start RSS MiB', rss())
for cams, n, pics, f in top:
    lvl = f.split('/levels/')[1].split('/')
    e.open(lvl[0], int(lvl[1]))
    time.sleep(1.0)
    print('%s p%s cameras %d objects %d pictures %.1f MiB on disk -> RSS %d MiB' % (lvl[0], lvl[1], cams, n, pics/1048576, rss()))
r0 = rss()
# 1000 edits on the last tab: moves of an object, as undo steps
objs0 = [o for o in e.items if o['kind']=='map_object']
guid = None
sc = e.call(cmd='get_scene_items')['items']
mo = [i for i in sc if i['kind']=='map_object'][0]
for i in range(1000):
    e.call(cmd='move_object', guid=mo['guid'], dx=(5 if i%2==0 else -5), dy=0)
    if i % 250 == 249: print('after %d edits RSS %d MiB' % (i+1, rss()))
st = e.call(cmd='get_state', target='@visible:undoHistoryWidget') if False else None
print('RSS growth for 1000 edits: %d MiB' % (rss()-r0))
e.close()
