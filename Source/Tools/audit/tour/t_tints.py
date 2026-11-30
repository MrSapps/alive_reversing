import sys, os, json, shutil, time; sys.path.insert(0, '.'); from tl import *
# The tint and palette tables (Level panel, an AE ender path) and a preview before and after a tint: <build>/shots/tint_*.png, on the converted AE data (path version 35: the converter wrote the original tints).
data = os.path.join(DATA['ae'], 'relive_data', 'ae', 'levels')
mod = os.path.join(SCRATCH, 'tintmod')
shutil.rmtree(mod, ignore_errors=True)
for level, path in (('mines', 1), ('mudomo_vault', 13)):
    os.makedirs(os.path.join(mod, 'levels', level, str(path)))
    shutil.copytree(os.path.join(data, level, str(path)), os.path.join(mod, 'levels', level, str(path)), dirs_exist_ok=True)
    li = json.load(open(os.path.join(data, level, 'level_info.json')))
    li['paths'] = [{'path_id': str(path)}]
    json.dump(li, open(os.path.join(mod, 'levels', level, 'level_info.json'), 'w'), indent=1)
json.dump({'name': 'Tint Demo', 'author': 'tour', 'target_game': 'AE'}, open(os.path.join(mod, 'modinfo.json'), 'w'))
open(os.path.join(SCRATCH, 'relive-editor.ini'), 'w').write('[General]\nlast_open_mod_dir=%s\n' % mod)
e = Ed('ae', 'ttints')
time.sleep(1.0)
e.call(cmd='resize_window', width=1900, height=1150)
e.call(cmd='click', target='actionShowOverlays') if False else None
e.call(cmd='open_path', path=os.path.join(mod, 'levels/mines/1/path.json'))
e.items = e.call(cmd='get_scene_items')['items']
slig = [i for i in e.items if i['kind'] == 'map_object' and i['tlvName'] == 'slig'][0]
cx, cy = slig['xpos'] + 20, slig['ypos'] + 30
e.call(cmd='click_tree_item', target='modTreeWidget', column=0, row_text='mines', double_click=True)
e.call(cmd='game_hide')
e.call(cmd='ping'); time.sleep(0.4)
e.shot('tint_before_view', '@visible:graphicsView', cx, cy, 4.0, 1000, 600)
win(e, 'tint_level_panel')
# a strong tint for the slig class: the preview follows at once
e.call(cmd='colours_set_tint', target='level', **{'class': 'slig', 'r': 255, 'g': 40, 'b': 40})
e.call(cmd='ping'); time.sleep(0.4)
e.shot('tint_after_view', '@visible:graphicsView', cx, cy, 4.0, 1000, 600)
win(e, 'tint_level_panel_edited')
# an AE ender path: its own tables, marked as replacing the level's
e.call(cmd='open_path', path=os.path.join(mod, 'levels/mudomo_vault/13/path.json'))
e.call(cmd='focus', target='@visible:graphicsView')
e.call(cmd='ping'); time.sleep(0.4)
win(e, 'tint_ender_path')
e.close()
