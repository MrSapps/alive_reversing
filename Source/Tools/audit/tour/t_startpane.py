import sys, os, time; sys.path.insert(0, '.'); from tl import *
# The start pane with no mod open: no recent lists, a line and the New Mod / Open Mod buttons (shot: <build>/shots/startpane_empty.png)
open(os.path.join(SCRATCH, 'relive-editor.ini'), 'w').write('[General]\n[recent]\nmods=/nowhere/Old Mod\npaths=/nowhere/Old Mod/levels/x/1/path.json\n')
e = Ed('ae', 'tstart'); time.sleep(1.0)
e.call(cmd='resize_window', width=1400, height=800); e.call(cmd='ping'); time.sleep(0.5)
win(e, 'startpane_empty')
e.close()
