import sys; sys.path.insert(0,'.'); from tl import *
from PIL import Image
only = sys.argv[1:] 
def want(n): return not only or n in only
def opts(e):
    for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
cnt=[0]
def fresh(e):
    g=e.game
    e.close()
    cnt[0]+=1; n=Ed(g,'tr%d'%cnt[0]); opts(n); return n
def close(e):
    try: e.call(cmd='click', target='action_close_path')
    except Exception: pass
def objshot(e, name, o, scale, w=1200, h=800, window=False, dx=0, dy=0):
    select_at(e,o)
    e.shot(name,'@visible:graphicsView',o['xpos']+o.get('width',0)/2+dx,o['ypos']+o.get('height',0)/2+dy,scale,w,h)
if want('ae'):
    e = Ed('ae','trest'); opts(e)
    e.open('bonewerkz',1); o=objs(e,'lcd_screen')[0]
    e.call(cmd='center_view', x=o['xpos']+113, y=o['ypos']+12, scale=3.5, width=1700, height=1000); select_at(e,o); win(e,'ae_lcd_screen_window')
    e=fresh(e); e.open('barracks',10); o=objs(e,'lcd_status_board')[0]
    e.call(cmd='center_view', x=o['xpos'], y=o['ypos'], scale=5.0, width=1700, height=1000); select_at(e,o); win(e,'ae_status_board_window')
    e=fresh(e); e.open('bonewerkz',11); o=objs(e,'colourful_meter')[0]
    e.call(cmd='center_view', x=o['xpos'], y=o['ypos'], scale=6.0, width=1700, height=1000); select_at(e,o); win(e,'ae_bonewerkz_meter_start_filled_window')
    e=fresh(e); e.open('mines',6); o=objs(e,'colourful_meter')[0]
    e.call(cmd='center_view', x=o['xpos'], y=o['ypos'], scale=6.0, width=1700, height=1000); select_at(e,o); win(e,'ae_mines6_meter_window')
    # motion preview
    e=fresh(e); e.open('brewery',12); o=objs(e,'drill')[0]
    e.call(cmd='center_view', x=o['xpos']+10, y=o['ypos']+70, scale=3.0, width=1700, height=1000); select_at(e,o)
    e.call(cmd='click', target='motionPreviewSwitch'); e.call(cmd='set_value', target='motionPreviewSlider', value=40)
    win(e,'ae_motion_preview_window')
    try:
        e.call(cmd='motion_preview'); 
    except Exception as ex: print('mp', ex)
    # path properties with throwable popup
    e=fresh(e); e.open('barracks',15)
    e.call(cmd='center_view', x=900, y=300, scale=1.0, width=1700, height=1000)
    time.sleep(0.3)
    # nothing selected: click empty? use select all none via escape
    e.call(cmd='send_key', target='@visible:graphicsView', key='Escape')
    win(e,'ae_path_properties_window')
    e.call(cmd='click_tree_item', target='@visible:treeWidget', row_text='Throwable')
    e.call(cmd='click', target='propertyEditor_Throwable')
    time.sleep(0.5); e.call(cmd='ping')
    png = base64.b64decode(e.call(cmd='screenshot', target='@popup')['png_base64']); open(SHOTS+'/tour__popup.png','wb').write(png)
    w = base64.b64decode(e.call(cmd='screenshot')['png_base64']); open(SHOTS+'/tour_ae_path_throwable_dropdown.png','wb').write(w)
    import io
    bg=Image.open(io.BytesIO(w)).convert('RGB'); pu=Image.open(io.BytesIO(png)).convert('RGB'); bg.paste(pu,(1475,372)); bg.save(SHOTS+'/tour_ae_path_throwable_dropdown.png')
    # camera with area
    e=fresh(e); e.open('barracks',15); c=[i for i in e.items if i['kind']=='camera' and i['camName']=='1'][0]
    e.call(cmd='center_view', x=c['sceneX']+184, y=c['sceneY']+120, scale=1.5, width=1700, height=1000)
    r = e.call(cmd='scene_to_view', x=c['sceneX']+30, y=c['sceneY']+20)
    for ph in ('down','up'): e.call(cmd='mouse_event', target='@visible:graphicsView', phase=ph, x=int(r['x']), y=int(r['y']))
    win(e,'ae_camera_area_window')
    e.close()
if want('ao'):
    e = Ed('ao','traor'); opts(e)
    e=fresh(e); e.open('monsaic_lines',1)
    e.call(cmd='center_view', x=0, y=0, scale=1, width=1700, height=1000)
    print(busy(e,'ao'))
    ls = []
    e=fresh(e); e.open('rupture_farms',15); print('lights', [(o['xpos'],o['ypos']) for o in objs(e,'light_effect')][:5], 'lcd',[(o['xpos'],o['ypos']) for o in objs(e,'lcd_screen')][:3])
    e.close()
