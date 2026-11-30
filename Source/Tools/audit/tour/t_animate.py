import sys, os, time; sys.path.insert(0,'.'); from tl import *
# Cost of "Animate objects" on AE mines path 4 (Debug + ASan, offscreen): the time of one animation tick with the view redrawn
e = Ed('ae','tanim')
for a in ('actionShowSprites','actionShowLayers','actionShowOverlays'): e.setact(a, True)
e.open('mines', 4)
e.call(cmd='center_view', x=1500, y=300, scale=1.0, width=1000, height=600)
for n in (1, 2):
    r = e.call(cmd='animate_cost', ticks=20)
    print('mines/4 run %d: %d us per animated tick, %d us for the same redraw without a tick' % (n, r['microsPerTick'], r['baselineMicros']), flush=True)
e.close()
