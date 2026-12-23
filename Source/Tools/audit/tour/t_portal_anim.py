import sys, os, time; sys.path.insert(0, '.'); from tl import *
# Bird portals on AE Barracks path 14 (an Abe portal and others): the still picture and three moments of "Animate objects" (the doves fly round)
e = Ed('ae', 'tportal')
for a in ('actionShowSprites', 'actionShowLayers', 'actionShowOverlays'): e.setact(a, True)
e.open('barracks', 14)
for n, o in enumerate(objs(e, 'bird_portal')):
    cx = o['spriteX'] + o['spriteWidth'] / 2; cy = o['spriteY'] + o['spriteHeight'] / 2
    print(n, o['guid'], 'sprite', o['sprite'], o['spriteAnimation'], 'rect', o['xpos'], o['ypos'], o['width'], o['height'], 'pic', round(o['spriteX']), round(o['spriteY']), round(o['spriteWidth']), round(o['spriteHeight']), flush=True)
    shot_at(e, 'portal%d_still' % n, o, scale=3.0, w=900, h=700, cx=cx, cy=cy)
    if n == 0:
        e.setact('actionAnimateObjects', True)
        for k in range(3):
            time.sleep(0.35)
            shot_at(e, 'portal%d_anim%d' % (n, k), o, scale=3.0, w=900, h=700, cx=cx, cy=cy)
        e.setact('actionAnimateObjects', False)
e.close()
