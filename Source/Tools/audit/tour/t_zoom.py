import sys; sys.path.insert(0,'.'); from tl import *
# Annotations (link labels, arrows, badges, warning marks, camera name labels) at three zoom levels, AE Mines 4
e = Ed('ae','tzoom')
for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
e.open('mines',4)
e.call(cmd='select_object_at', tlv='door', x=800, y=440)
for mode in ('all', 'selection'):
    e.call(cmd='links', mode=mode)
    for scale, name in ((0.12,'far'),(1.0,'normal'),(5.0,'near')):
        cx, cy = (1900,1500) if scale < 0.5 else ((800,440) if mode=='selection' else (2750,2960))
        e.shot('zoom_%s_%s' % (mode, name),'@visible:graphicsView',cx,cy,scale,1500,900)
e.close()
