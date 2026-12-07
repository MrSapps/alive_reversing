import sys; sys.path.insert(0,'.'); from tl import *
# FeeCo path 1 camera 1: a background animation (1333,445) is completely under the camera's foreground layer. The three foreground modes; selected, so its outline is seen.
e = Ed('ae','tfg')
for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
e.open('feeco_depot',1)
e.call(cmd='links', mode='selection')
cx, cy = 1333+184-60, 445+30
for mode, name in (('actionFg1InGameOrder','in_game_order'),('actionFg1Dimmed','dimmed'),('actionFg1Hidden','hidden')):
    e.setact(mode, True)
    e.call(cmd='select_object_at', tlv='background_animation', x=1333, y=445)
    e.shot('feeco_fg1_'+name,'@visible:graphicsView',cx,cy,3.0,1500,900)
e.setact('actionFg1Dimmed', True)
e.close()
