#!/usr/bin/env python3
"""Makes the small paths the switch link and door target tests use from converted AE data: Source/Tools/editor/tests/fixtures/switches/path.json (the path "feeco_depot 3") and other/path.json ("feeco_depot 4").
usage: make_switch_fixture.py <AE data dir (has relive_data in it)>"""
import copy, json, os, sys, glob
data = sys.argv[1]
lv = os.path.join(data, 'relive_data', 'ae', 'levels')
out = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', 'editor', 'tests', 'fixtures', 'switches'))
tmpl = {}
for f in glob.glob(lv + '/*/*/path.json'):
    for c in json.load(open(f))['map']['cameras']:
        for o in c['map_objects']:
            tmpl.setdefault(o['tlv_type'], o)
base = json.load(open(os.path.join(lv, 'feeco_depot/3/path.json')))
n = [0x0A000000]
def obj(kind, x, y, w=24, h=24, **kw):
    o = copy.deepcopy(tmpl[kind])
    n[0] += 8
    o['base']['id'] = {'guid': '{%08X-00000000-00000000-00000000}' % n[0]}
    o['base']['top_left_x'] = x; o['base']['top_left_y'] = y
    o['base']['bottom_right_x'] = x + w; o['base']['bottom_right_y'] = y + h
    o.update(kw)
    return o
def path(pid, cams):
    m = copy.deepcopy(base)
    m['map']['path_id'] = pid
    m['map']['x_size'] = 2; m['map']['y_size'] = 1
    m['map']['collisions'] = m['map']['collisions'][:2]
    m['map']['cameras'] = [{'id': pid * 100 + i, 'name': name, 'x': i, 'y': 0, 'map_objects': objs} for i, (name, objs) in enumerate(cams)]
    return m
# Path 3: camera "1" and camera "2"
cam1 = [
 obj('lever', 100, 200, switch_id=12, action='set_true'),
 obj('multi_switch_controller', 200, 100, input_switch_id_1=12, input_switch_id_2=13, input_switch_id_3=1, input_switch_id_4=1, input_switch_id_5=1, input_switch_id_6=1, output_switch_id=20, action='toggle'),
 obj('foot_switch', 150, 220, switch_id=13, action='set_true'),
 obj('foot_switch', 170, 220, switch_id=30, action='set_true'),
 obj('door', 300, 200, door_id=1, switch_id=12, next_level='feeco_depot', next_path=3, next_camera=2, target_door_id=7),
 obj('door', 330, 200, door_id=2, switch_id=0, next_level='feeco_depot', next_path=4, next_camera=5, target_door_id=3),
 obj('door', 360, 200, door_id=4, switch_id=0, next_level='feeco_depot', next_path=77, next_camera=1, target_door_id=1),
 obj('door', 20, 150, door_id=5, switch_id=0, next_level='feeco_depot', next_path=3, next_camera=2, target_door_id=99),
 obj('well_local', 500, 200, other_well_id=5),
 obj('status_light', 60, 80, input_switch_id=99, linked_status_light_switch_id_1=1, linked_status_light_switch_id_2=1, linked_status_light_switch_id_3=1, linked_status_light_switch_id_4=1, linked_status_light_switch_id_5=1),
]
cam2 = [
 obj('door', 400, 200, door_id=7, switch_id=20, next_level='feeco_depot', next_path=3, next_camera=1, target_door_id=1),
 obj('well_express', 450, 200, switch_id=0, on_dest_level='feeco_depot', on_dest_path=3, on_dest_camera=1, on_other_well_id=5, off_dest_level='feeco_depot', off_dest_path=3, off_dest_camera=1, off_other_well_id=5),
]
json.dump(path(3, [('1', cam1), ('2', cam2)]), open(os.path.join(out, 'path.json'), 'w') if os.makedirs(out, exist_ok=True) is None else None, indent=1, sort_keys=True)
os.makedirs(os.path.join(out, 'other'), exist_ok=True)
other = [('5', [obj('door', 40, 200, door_id=3, switch_id=0, next_level='feeco_depot', next_path=3, next_camera=1, target_door_id=2)]), ('6', [])]
json.dump(path(4, other), open(os.path.join(out, 'other', 'path.json'), 'w'), indent=1, sort_keys=True)
print('written', out)
