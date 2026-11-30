import sys, os, json; sys.path.insert(0,'.'); from tl import *
FIX='/home/snake/dev/alive_reversing-editor2/Source/Tools/editor/tests/fixtures/sprites'
DATA['ae']=FIX+'/data'
e = Ed('ae','tdbg2')
e.setact('actionShowSprites', True)
e.call(cmd='open_path', path=FIX+'/far_sprite_path.json')
its=e.call(cmd='get_scene_items')['items']
s=[i for i in its if i.get('tlvName')=='flying_slig' and abs(i['xpos']-500)<1][0]
print({k:s[k] for k in ('xpos','ypos','anchorX','anchorY','anchorShown','spriteFar','spriteX','spriteY','pickX','pickY','pickWidth','pickHeight')})
print(e.call(cmd='select_object_at', tlv='flying_slig', x=500, y=330))
def drag(px,py,dx):
    a=e.call(cmd='scene_to_view', x=px, y=py); b=e.call(cmd='scene_to_view', x=px+dx, y=py)
    for ph,p in (('down',a),('move',b),('up',b)):
        e.call(cmd='mouse_event', target='@visible:graphicsView', phase=ph, x=int(p['x']), y=int(p['y']))
    its=e.call(cmd='get_scene_items')['items']
    print((px,py),[(i['tlvName'],i['xpos']) for i in its if i['kind']=='map_object'])
drag(s['anchorX'],s['anchorY'],30)
e.call(cmd='select_object_at', tlv='flying_slig', x=530, y=330)
drag(300,364,20)
drag(s['spriteX']+3,s['spriteY']+3,10)
e.close()
