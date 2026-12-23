#!/usr/bin/env python3
"""Stage 10 mod demonstration: a throwaway mod on a data copy gives AE's mines lifts a NEW theme ("Neon": the Mines lift's animations with the colours turned round) and names a
theme that does not exist ("Ghost") on a pull ring rope. No code change. Prints what to run.
usage: theme_mod_demo.py <dir with relive_data> """
import json, os, shutil, sys
from PIL import Image

root = sys.argv[1]
ae = os.path.join(root, 'relive_data/ae')
mod = os.path.join(root, 'relive_data/mods/themedemo')
shutil.rmtree(mod, ignore_errors=True)
os.makedirs(os.path.join(mod, 'animations/lifts/Neon'))
json.dump({'author': 'demo', 'name': 'themedemo', 'target_game': 'AE'}, open(os.path.join(mod, 'modinfo.json'), 'w'))
src = os.path.join(ae, 'animations/lifts/Mines')
for n in os.listdir(src):
    if n.endswith('.packed.json') or n == 'theme.json':
        continue
    shutil.copy(os.path.join(src, n), os.path.join(mod, 'animations/lifts/Neon', n))
for n in ('Lift_Platform.png', 'Lift_TopWheel.png', 'Lift_BottomWheel.png'):
    p = os.path.join(mod, 'animations/lifts/Neon', n)
    im = Image.open(p).convert('RGBA')
    r, g, b, a = im.split()
    Image.merge('RGBA', (b, r, g, a)).save(p)

pathfile = os.path.join(ae, 'levels/mines/1/path.json')
j = json.load(open(pathfile))
for cam in j['map']['cameras']:
    for o in cam['map_objects']:
        if o['tlv_type'] == 'lift_point' and cam['name'] == '16':
            o['theme'] = 'Neon'
        if o['tlv_type'] == 'pull_ring_rope' and cam['name'] == '18':
            o['theme'] = 'Ghost'
# A mod's level is the level_info.json and the path jsons next to it (the cameras' pictures are the game's)
lv = os.path.join(ae, 'levels/mines')
shutil.copy(os.path.join(lv, 'level_info.json'), os.path.join(mod, 'levels/mines/level_info.json')) if os.makedirs(os.path.join(mod, 'levels/mines'), exist_ok=True) is None else None
for d in os.listdir(lv):
    if os.path.exists(os.path.join(lv, d, 'path.json')) and d != '1':
        os.makedirs(os.path.join(mod, 'levels/mines', d), exist_ok=True)
        shutil.copy(os.path.join(lv, d, 'path.json'), os.path.join(mod, 'levels/mines', d, 'path.json'))
os.makedirs(os.path.join(mod, 'levels/mines/1'), exist_ok=True)
json.dump(j, open(os.path.join(mod, 'levels/mines/1/path.json'), 'w'))
print('mod at', mod)
