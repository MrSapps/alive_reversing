#!/usr/bin/env python3
"""Stage 10: one level:path:camera:switch for every (trap door or slam door, level, theme) of a game's path jsons (the switch the object is on), so a script can throw it.
usage: theme_switch_cams.py <converted data dir of a game: has relive_data/<game>/levels>"""
import glob, json, os, sys

game = 'ao' if os.path.exists(os.path.join(sys.argv[1], 'relive_data/ao/levels')) else 'ae'
chosen = {}
for f in sorted(glob.glob(os.path.join(sys.argv[1], 'relive_data', game, 'levels/*/*/path.json'))):
    level, path = f.split('/')[-3], f.split('/')[-2]
    j = json.load(open(f))
    for cam in j['map']['cameras']:
        for o in cam['map_objects']:
            if o['tlv_type'] in ('trap_door', 'slam_door', 'falling_item') and o.get('switch_id', 0) > 1:
                chosen.setdefault((o['tlv_type'], level, o['theme']), '%s:%s:%s:%s' % (level, path, cam['id'] if False else cam['name'], o['switch_id']))
print(' '.join(sorted(set(chosen.values()))))
for k, v in sorted(chosen.items()):
    sys.stderr.write('%s %s %s -> %s\n' % (k + (v,)))
