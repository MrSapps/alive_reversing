import sys, os, json, shutil, time; sys.path.insert(0, '.'); from tl import *
# The game node and the switch field: screenshots in <build>/shots/game_*.png, on the game_config.json the converter wrote into the data copy (relive_data/<game>/game_config.json: the shipped
# one), in a throwaway mod (SCRATCH/gamemod_<game>) that the editor opens at start (last_open_mod_dir). The mod has the Glukkon/well/portal fixture path.
def run(game, tag):
    mod = os.path.join(SCRATCH, 'gamemod_' + game)
    shutil.rmtree(mod, ignore_errors=True)
    os.makedirs(os.path.join(mod, 'levels/mines/1'))
    json.dump({'name': 'Game Demo ' + game.upper(), 'author': 'tour', 'target_game': game.upper()}, open(os.path.join(mod, 'modinfo.json'), 'w'))
    shutil.copy(os.path.join(ROOT, 'Source/Tools/editor/tests/fixtures/game/path.json'), os.path.join(mod, 'levels/mines/1/path.json'))
    json.dump({'paths': [{'path_id': '1'}]}, open(os.path.join(mod, 'levels/mines/level_info.json'), 'w'))
    cfg = json.load(open(os.path.join(DATA[game], 'relive_data', game, 'game_config.json')))
    if 'beat_a' not in cfg['global_switches']: cfg['global_switches'].append('beat_a')
    json.dump(cfg, open(os.path.join(mod, 'game_config.json'), 'w'), indent=1)
    open(os.path.join(SCRATCH, 'relive-editor.ini'), 'w').write('[General]\nlast_open_mod_dir=%s\n' % mod)
    e = Ed(game, tag)
    time.sleep(1.0)
    e.call(cmd='resize_window', width=1900, height=1150)
    e.call(cmd='click_tree_item', target='modTreeWidget', column=0, row_text='Game', double_click=True)
    e.call(cmd='ping'); time.sleep(0.5)
    for i, name in enumerate(['switches', 'rules', 'flow', 'level_select', 'demos', 'movies', 'endings']):
        e.call(cmd='set_value', target='gameTabs', value=i)
        if i == 0: e.call(cmd='set_value', target='gameSwitchList', value=cfg['global_switches'][0])
        if i == 1:
            try: e.call(cmd='game_select_rule', row=2); win(e, 'fb3_story_rules_while_in'); e.call(cmd='game_select_rule', row=3)
            except Exception: pass
        if i == 6: e.call(cmd='game_select_ending', row=0)
        win(e, 'game_%s_%s' % (game, name))
    # the switch field on a path: the dock goes away when the tree selects the path and the path has the focus
    e.call(cmd='open_path', path=os.path.join(mod, 'levels/mines/1/path.json'))
    e.items = e.call(cmd='get_scene_items')['items']
    e.call(cmd='links', mode='all')
    g = [i for i in e.items if i['kind'] == 'map_object' and i['tlvName'] == 'glukkon'][0]
    select_at(e, g)
    e.call(cmd='click_tree_item', target='@visible:treeWidget', row_text='Done Switch')
    e.call(cmd='set_value', target='propertyEditor_Done Switch', value='beat_a')
    e.call(cmd='click_tree_item', target='@visible:treeWidget', row_text='Done Switch')
    e.call(cmd='click_tree_item', target='modTreeWidget', column=0, row_text='Path 1')
    e.call(cmd='focus', target='modTreeWidget'); e.call(cmd='focus', target='@visible:graphicsView')
    win(e, 'game_%s_switch_field' % game)
    e.shot('game_%s_switch_field_view' % game, '@visible:graphicsView', g['xpos'] + 60, g['ypos'], 3.0, 1000, 600)
    e.close()

for game, tag in ((('ae', 'tgame_ae'),) if os.environ.get('TOUR_ONLY_AE') else (('ae', 'tgame_ae'), ('ao', 'tgame_ao'))):
    run(game, tag)
