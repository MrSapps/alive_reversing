import sys; sys.path.insert(0,'.'); from tl import *
e = Ed('ae','tdoor')
for a,v in (('actionShowSprites',True),('actionShowLayers',True),('actionShowOverlays',True)): e.setact(a,v)
e.open('mines',6)
d = objs(e,'door')[0]
e.call(cmd='center_view', x=d['xpos'], y=d['ypos'], scale=3.0, width=1700, height=1000)
select_at(e,d)
e.call(cmd='click_tree_item', target='treeWidget', row_text='Theme')
win(e,'ae_door_theme_row')
e.call(cmd='click', target='propertyEditor_Theme'); roww=int(e.call(cmd='get_state', target='propertyEditor_Theme')['geometry']['y']) if False else 755
time.sleep(0.5); e.call(cmd='ping')
png = base64.b64decode(e.call(cmd='screenshot', target='@popup')['png_base64'])
import io
from PIL import Image
w = base64.b64decode(e.call(cmd='screenshot')['png_base64'])
bg=Image.open(io.BytesIO(w)).convert('RGB'); pu=Image.open(io.BytesIO(png)).convert('RGB'); bg.paste(pu,(1475,roww)); bg.save(SHOTS+'/tour_ae_door_theme_dropdown.png'); print('SHOT door dropdown')
e.close()
