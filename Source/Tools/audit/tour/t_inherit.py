import sys, os, json, shutil, time; sys.path.insert(0, '.'); from tl import *
# Inherited sections on the Game pages (fb3_game_inherited_*): a mod whose own game_config.json has only a switch of its own
mod = os.path.join(SCRATCH, 'inheritmod')
shutil.rmtree(mod, ignore_errors=True); os.makedirs(os.path.join(mod, 'levels/mines/1'))
json.dump({'name': 'Inherit Demo', 'author': 'tour', 'target_game': 'AE'}, open(os.path.join(mod, 'modinfo.json'), 'w'))
shutil.copy(os.path.join(ROOT, 'Source/Tools/editor/tests/fixtures/game/path.json'), os.path.join(mod, 'levels/mines/1/path.json'))
json.dump({'paths': [{'path_id': '1'}]}, open(os.path.join(mod, 'levels/mines/level_info.json'), 'w'))
json.dump({'version': 5, 'global_switches': ['my_switch']}, open(os.path.join(mod, 'game_config.json'), 'w'))
open(os.path.join(SCRATCH, 'relive-editor.ini'), 'w').write('[General]\nlast_open_mod_dir=%s\n' % mod)
e = Ed('ae', 'tinherit'); time.sleep(1.0)
e.call(cmd='resize_window', width=1900, height=1150)
e.call(cmd='click_tree_item', target='modTreeWidget', column=0, row_text='Game', double_click=True); e.call(cmd='ping'); time.sleep(0.5)
for i, name in ((0, 'switches'), (1, 'rules_inherited'), (4, 'demos_inherited')):
    e.call(cmd='set_value', target='gameTabs', value=i); win(e, 'fb3_game_inherited_' + name)
e.call(cmd='set_value', target='gameTabs', value=1); e.call(cmd='click', target='gameOverrideSection'); e.call(cmd='ping'); win(e, 'fb3_game_inherited_rules_overridden')
e.call(cmd='game_select_rule', row=0); win(e, 'fb3_game_inherited_rules_overridden_selected')
e.close()
