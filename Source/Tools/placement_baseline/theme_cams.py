#!/usr/bin/env python3
"""Stage 10: one camera for every (themed type, level, theme) the spawn dump has, so compare_shots.py sees every themed type in every theme and level.
usage: theme_cams.py <dump dir of a game, with its <game>_<level>.tsv> -> prints level:path:camera ..., and the cover to stderr"""
import csv, glob, os, sys

TYPES = {'lift_point', 'trap_door', 'slam_door', 'foot_switch', 'lever', 'pull_ring_rope', 'falling_item'}
chosen = {}
for f in sorted(glob.glob(os.path.join(sys.argv[1], '*.tsv'))):
    with open(f) as fh:
        for row in csv.DictReader(fh, delimiter='\t'):
            if row['tlv_type'] not in TYPES or '/' not in row['anim']:
                continue
            key = (row['tlv_type'], row['level'], row['anim'].split('/')[0])
            chosen.setdefault(key, '%s:%s:%s' % (row['level'], row['path'], row['camera']))
cams = []
for key, cam in sorted(chosen.items()):
    if cam not in cams:
        cams.append(cam)
for key, cam in sorted(chosen.items()):
    sys.stderr.write('%s %s %s -> %s\n' % (key[0], key[1], key[2], cam))
print(' '.join(cams))
