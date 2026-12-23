import sys; sys.path.insert(0,'.'); from tl import *
e = Ed('ae','tae')
for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
e.open('mines',6)
e.call(cmd='center_view', x=1875+184, y=1040+120, scale=2.0, width=1700, height=1000)
win(e,'ae_window_overview')
e.shot('ae_busy_camera_all_on','@visible:graphicsView',1875+184,1040+120,3.0,1500,900)
e.setact('actionShowOverlays',False)
e.shot('ae_busy_camera_overlays_off','@visible:graphicsView',1875+184,1040+120,3.0,1500,900)
e.setact('actionShowOverlays',True)
e.setact('actionShowShadowZones',False)
e.shot('ae_busy_camera_shadow_off','@visible:graphicsView',1875+184,1040+120,3.0,1500,900)
e.setact('actionShowShadowZones',True)
# meter
m = objs(e,'colourful_meter')[0]
select_at(e,m); e.shot('ae_mines6_meter','@visible:graphicsView',m['xpos'],m['ypos'],6.0,1200,800)
e.close()
