import sys, os; sys.path.insert(0,'.'); from tl import *
# The first-hands-on fixes (fb1): zoom to 32x, point objects (the security orb) outlined by their picture, hoist and edge pictures that follow their side.
# TOUR_TAG (before/after) names the files fb1_<tag>_*.png: run it with the old editor (TOUR_ED) for "before" and the new one for "after".
tag = os.environ.get('TOUR_TAG', 'after')
def opts(e):
    for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True),('actionShowShadowZones',True)): e.setact(a,v)
def fb(e, name, x, y, scale, w=1400, h=900):
    e.call(cmd='center_view', x=x, y=y, scale=scale, width=w, height=h)
    time.sleep(0.4); e.call(cmd='ping'); time.sleep(0.3)
    png = base64.b64decode(e.call(cmd='screenshot', target='@visible:graphicsView')['png_base64'])
    f = os.path.join(SHOTS, 'fb1_%s_%s.png' % (tag, name)); open(f,'wb').write(png); print('SHOT', f, flush=True)
if os.environ.get('TOUR_ONLY9') != '1':
  e = Ed('ae','tfb1'); opts(e)
  e.open('barracks',1)
  orbs = objs(e,'security_orb'); o = orbs[0]
  print('orb', o['xpos'], o['ypos'], o['width'], o['height'])
  cx, cy = (o['spriteX']+o['spriteWidth']/2, o['spriteY']+o['spriteHeight']/2) if o.get('sprite')=='shown' else (o['xpos']+o['width']/2, o['ypos']+o['height']/2)
  for sc in (3.0, 16.0):
      fb(e, 'orb_%dx' % sc, cx, cy, sc)
  e.call(cmd='select_object_at', tlv='security_orb', x=o['xpos'], y=o['ypos'])
  fb(e, 'orb_selected_3x', cx, cy, 3.0)
  fb(e, 'orb_selected_32x', cx, cy, 8.0, 1800, 900)
  fb(e, 'orb_selected_16x', cx, cy, 16.0, 1800, 900)
  # a busy camera with several orbs
  if len(orbs) > 1:
      xs=[q['xpos'] for q in orbs]; ys=[q['ypos'] for q in orbs]
      fb(e, 'orbs_overview', sum(xs)/len(xs), sum(ys)/len(ys), 1.0, 1800, 1000)
  e.open('barracks',16)
  hs = objs(e,'hoist')
  l = [h for h in hs if True]
  print('hoists', len(hs))
  h0 = hs[0]
  e.call(cmd='select_object_at', tlv='hoist', x=h0['xpos'], y=h0['ypos'])
  fb(e, 'hoist_6x', h0['xpos']+h0['width']/2, h0['ypos']+h0['height']/2, 6.0, 2400, 900)
  # flip its side through the property
  e.call(cmd='click_tree_item', target='@visible:treeWidget', row_text='Grab Direction')
  e.call(cmd='set_value', target='@visible:propertyEditor_Grab Direction', value='Facing Right')
  fb(e, 'hoist_right_6x', h0['xpos']+h0['width']/2, h0['ypos']+h0['height']/2, 6.0, 2400, 900)
  e.call(cmd='set_value', target='@visible:propertyEditor_Grab Direction', value='Facing Left')
  fb(e, 'hoist_left_6x', h0['xpos']+h0['width']/2, h0['ypos']+h0['height']/2, 6.0, 2400, 900)
  e.close()

if os.environ.get("TOUR_ONLY9") not in ("10","13"):
  # item 9: a lever and door heavy path, then the same with the lever's box etc.
  e = Ed('ae','tfb9'); opts(e)
  e.open('mines',4)
  ls = objs(e,'lever'); ms = objs(e,'mine')
  print('levers', len(ls), 'mines', len(ms))
  l0 = ls[0]
  cxl, cyl = (l0['spriteX']+l0['spriteWidth']/2, l0['spriteY']+l0['spriteHeight']/2) if l0.get('sprite')=='shown' else (l0['xpos']+l0['width']/2, l0['ypos']+l0['height']/2)
  fb(e, 'levers_3x', cxl, cyl, 3.0, 2000, 900)
  if ms:
      m0 = ms[0]
      fb(e, 'mine_3x', m0['xpos']+m0['width']/2, m0['ypos']+m0['height']/2, 3.0, 2000, 900)
  for ob in objs(e,'lcd_status_board')[:1]:
      fb(e, 'lcd_status_board_3x', ob['xpos']+ob['width']/2, ob['ypos']+ob['height']/2, 3.0, 2000, 900)
  e.close()
  e = Ed('ae','tfb9b'); opts(e)
  e.open('feeco_depot',3)
  fs = objs(e,'flying_slig')
  print('flying sligs', len(fs))
  if fs:
      f0=fs[0]; fb(e, 'flying_slig_3x', f0['xpos']+f0['width']/2, f0['ypos']+f0['height']/2, 3.0, 2000, 900)
  e.close()
  
  
if os.environ.get("TOUR_ONLY9") != "13":
  # items 10, 11, 12
  e = Ed('ae','tfb10'); opts(e)
  e.open('brewery',2)
  fl = [o for o in objs(e,'flying_slig') if abs(o['xpos']-2150)<2]
  print('brewery 2 camera 12 flying slig', fl and (fl[0]['xpos'],fl[0]['ypos'], fl[0].get('spriteX'), fl[0].get('spriteY'), fl[0].get('spriteFar')))
  if fl:
      f=fl[0]
      sx = f.get('spriteX', f['xpos']); sy = f.get('spriteY', f['ypos'])
      e.call(cmd='select_object_at', tlv='flying_slig', x=f['xpos'], y=f['ypos'])
      fb(e, 'brewery2_flying_slig', (f['xpos']+sx)/2, (f['ypos']+sy)/2, 1.6, 2400, 900)
  sp = objs(e,'flying_slig_spawner')
  if sp:
      s0=sp[0]; fb(e, 'brewery2_spawner', s0['xpos'], s0['ypos'], 1.0, 2400, 900)
  e.close()
  e = Ed('ae','tfb11'); opts(e)
  e.open('barracks',15)
  sd = objs(e,'security_door')[0]
  e.call(cmd='select_object_at', tlv='security_door', x=sd['xpos'], y=sd['ypos'])
  fb(e, 'security_door_3x', sd['xpos']+sd['width']/2, sd['ypos']+sd['height']/2, 2.5, 2000, 900)
  e.close()
  e = Ed('ae','tfb12'); opts(e)
  e.open('brewery',11)
  tm = objs(e,'tortured_mudokon')[0]
  e.call(cmd='links', mode='all')
  fb(e, 'tortured_mudokon_links', tm['xpos'], tm['ypos'], 3.0, 2000, 900)
  e.close()
  
  
# item 13 follow-up: the bird portal's ring of doves (AE barracks 14, AO monsaic_lines 2)
e = Ed('ae','tfb13'); opts(e)
e.open('barracks',14)
bp = objs(e,'bird_portal')[0]
e.call(cmd='select_object_at', tlv='bird_portal', x=bp['xpos'], y=bp['ypos'])
fb(e, 'bird_portal_ae', bp['xpos']+12, bp['ypos'], 3.0, 2000, 900)
e.close()
