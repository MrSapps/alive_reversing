import sys, os, json, shutil, time; sys.path.insert(0, '.'); from tl import *
# The levels of a mod: a three-level ring (alpha, beta, gamma: real AE paths whose first door leads to the next level), the level drop-down value in red for an unknown level, the game node's level cells, and a rename: <build>/shots/tour_levels_*.png
data = os.path.join(DATA['ae'], 'relive_data', 'ae', 'levels')
mod = os.path.join(SCRATCH, 'ringmod')
shutil.rmtree(mod, ignore_errors=True)
ring = [('alpha', 'mines', 1), ('beta', 'necrum', 2), ('gamma', 'mudomo_vault', 1)]
for i, (name, src, path) in enumerate(ring):
    os.makedirs(os.path.join(mod, 'levels', name, str(path)))
    shutil.copytree(os.path.join(data, src, str(path)), os.path.join(mod, 'levels', name, str(path)), dirs_exist_ok=True)
    p = os.path.join(mod, 'levels', name, str(path), 'path.json')
    j = json.load(open(p)); done = False
    nxt = ring[(i + 1) % 3]
    for c in j['map']['cameras']:
        for o in c['map_objects']:
            if o['tlv_type'] == 'door' and not done:
                o['next_level'] = nxt[0]; o['next_path'] = nxt[2]; o['next_camera'] = 1; done = True
    json.dump(j, open(p, 'w'), indent=4, sort_keys=True)
    li = json.load(open(os.path.join(data, src, 'level_info.json'))); li['paths'] = [{'path_id': str(path)}]
    json.dump(li, open(os.path.join(mod, 'levels', name, 'level_info.json'), 'w'), indent=1)
json.dump({'name': 'Ring', 'author': 'tour', 'target_game': 'AE'}, open(os.path.join(mod, 'modinfo.json'), 'w'))
json.dump({'version': 5, 'global_switches': [], 'start': {'level': 'alpha', 'path': 1, 'camera': 1}, 'rules': [{'on_arrive': {'level': 'beta', 'from': 'alpha'}}, {'while_in': {'level': 'atlantis'}}]}, open(os.path.join(mod, 'game_config.json'), 'w'), indent=1)
open(os.path.join(SCRATCH, 'relive-editor.ini'), 'w').write('[General]\nlast_open_mod_dir=%s\n' % mod)
e = Ed('ae', 'tlevels')
time.sleep(1.0)
e.call(cmd='resize_window', width=1900, height=1150)
e.call(cmd='open_path', path=os.path.join(mod, 'levels/alpha/1/path.json'))
e.items = e.call(cmd='get_scene_items')['items']
doors = [i for i in e.items if i['kind'] == 'map_object' and i['tlvName'] == 'door']
select_at(e, doors[0]) if doors else None
e.call(cmd='game_hide')
e.call(cmd='ping'); time.sleep(0.4)
win(e, 'levels_ring_tree_and_door')
# an unknown level: kept as typed, in red
try:
    e.call(cmd='click_tree_item', target='@visible:treeWidget', row_text='Next Level')
    e.call(cmd='set_value', target='propertyEditor_Next Level', value='atlantis')
except RuntimeError as err: print('no door row', err)
e.call(cmd='ping'); time.sleep(0.4)
win(e, 'levels_unknown_level_red')
e.call(cmd='click', target='action_undo')
# the game node: its level cells; the unknown one is red
e.call(cmd='click_tree_item', target='modTreeWidget', column=0, row_text='Game', double_click=True)
e.call(cmd='set_value', target='gameTabs', value=1)
e.call(cmd='ping'); time.sleep(0.4)
win(e, 'levels_game_node_unknown_red')
# rename beta to delta with alpha's path open: the door, the tree and the game config follow
e.call(cmd='mod_level', op='rename', **{'from': 'beta', 'to': 'delta'})
e.call(cmd='ping'); time.sleep(0.4)
win(e, 'levels_after_rename')
e.close()
