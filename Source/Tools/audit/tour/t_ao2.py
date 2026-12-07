import sys; sys.path.insert(0,'.'); from tl import *
from collections import Counter
def opts(e):
    for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
def aoshot(e,name,cx,cy,scale=2.4):
    e.shot(name,'@visible:graphicsView',cx+256+184,cy+120+120,scale,1500,900)
e = Ed('ao','tao'); opts(e)
e.open('monsaic_lines',1)
aoshot(e,'ao_busy_camera_all_on',6144,480)
e.setact('actionShowShadowZones',False); aoshot(e,'ao_busy_camera_shadow_off',6144,480); e.setact('actionShowShadowZones',True)
e.setact('actionShowOverlays',False); aoshot(e,'ao_busy_camera_overlays_off',6144,480); e.setact('actionShowOverlays',True)
e.close()
e = Ed('ao','tao2'); opts(e)
e.open('rupture_farms',15)
cn=Counter()
for o in objs(e,'light_effect'):
    c=cam_at(e,o); cn[(c['sceneX'],c['sceneY'])]+=1
print(cn.most_common(4))
cx,cy=cn.most_common(1)[0][0]
aoshot(e,'ao_rupture_farms_lights',cx,cy)
l=objs(e,'lcd_screen')[0]; print('lcd',l['xpos'],l['ypos'])
e.call(cmd='center_view', x=l['xpos']+l.get('width',100)/2, y=l['ypos'], scale=3.0, width=1700, height=1000); select_at(e,l); win(e,'ao_lcd_screen_window')
e.close()
