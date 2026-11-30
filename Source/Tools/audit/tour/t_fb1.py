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
