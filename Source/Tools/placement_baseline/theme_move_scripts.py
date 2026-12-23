#!/usr/bin/env python3
"""Stage 10 follow-up: for one lever and one lift of every theme of a game (from the spawn dump), a script that does something with it: Abe one grid left of the lever pulls it
(`hold action`), Abe standing on the lift's platform rides it (`hold down`, then `hold up`). Run them with compare_scripts.py.
usage: theme_move_scripts.py <game ae|ao> <dump dir (<game>_<level>.tsv)> <out script dir>"""
import csv, glob, os, sys

game, dump, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
seen = set()
for f in sorted(glob.glob(os.path.join(dump, '*.tsv'))):
    for r in csv.DictReader(open(f), delimiter='\t'):
        if r['scale'] != '1.00' or '/' not in r['anim']:
            continue
        theme = r['anim'].split('/')[0]
        if r['tlv_type'] == 'lever' and r['class'].endswith('Lever') and ('lever', theme) not in seen:
            seen.add(('lever', theme))
            x, y = int(float(r['x'])) - 25, int(float(r['y']))
            if game == 'ao':
                y += 38  # AO's lever is placed at the top of its rectangle: Abe stands at its bottom (the rectangle is 38 high at full scale)
            body = 'start %s %s %s %d %d\nwait_frames 30\nscreenshot {B}_a.png\nhold action 3\nwait_frames 8\nscreenshot {B}_b.png\nwait_frames 40\nscreenshot {B}_c.png\nquit\n' % (r['level'], r['path'], r['camera'], x, y)
            open(os.path.join(out, 'lever_%s_%s_%s.txt' % (game, r['level'], theme)), 'w').write(body)
        if r['tlv_type'] == 'lift_point' and r['class'].endswith('LiftPoint') and ('lift', theme) not in seen:
            seen.add(('lift', theme))
            x, y = int(float(r['x'])), int(float(r['y']))
            body = 'start %s %s %s %d %d\nwait_frames 30\nscreenshot {B}_a.png\nhold down 60\nwait_frames 20\nscreenshot {B}_b.png\nhold up 60\nwait_frames 20\nscreenshot {B}_c.png\nquit\n' % (r['level'], r['path'], r['camera'], x, y)
            open(os.path.join(out, 'lift_%s_%s_%s.txt' % (game, r['level'], theme)), 'w').write(body)
print(sorted(seen))
