import sys, os, subprocess; sys.path.insert(0,'.'); from tl import *
# 2000 edits of one path: does the memory of the history grow without bound? (ASan quarantine off so freed memory is really freed)
e = Ed('ae','tmem2'); e.open('mines',4)
def rss():
    for l in subprocess.run(['ps','-eo','pid,rss,args'],capture_output=True,text=True).stdout.splitlines():
        if e.sock in l and 'relive-editor' in l and 'systemd-run' not in l:
            return int(l.split()[1])//1024
    return -1
time.sleep(1); r0 = rss(); print('opened: RSS %d MiB' % r0, flush=True)
mo = [i for i in e.call(cmd='get_scene_items')['items'] if i['kind']=='map_object'][0]
for i in range(2000):
    e.call(cmd='move_object', guid=mo['guid'], dx=(5 if i%2==0 else -5), dy=0)
    if i % 500 == 499: print('after %d edits RSS %d MiB (+%d)' % (i+1, rss(), rss()-r0), flush=True)
for _ in range(1000): e.call(cmd='click', target='action_undo')
print('after undoing 1000: RSS %d MiB' % rss(), flush=True)
e.close()
