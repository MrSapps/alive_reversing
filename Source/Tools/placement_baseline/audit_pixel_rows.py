#!/usr/bin/env python3
"""How many objects a placement change draws on a different pixel row (or column) than before. The renderer takes the whole number part of y (and of x * 40 / 23 in the
PC picture) after adding the animation frame's offset, which is a whole number or, at half scale, can be half of one: so a row changes when the whole number part of y
changes with an offset of 0 or of 0.5. Reads two spawn dump dirs. Measurement only.

usage: audit_pixel_rows.py <baseline dump dir> <new dump dir> <game ae|ao> <out file>
"""
import collections
import glob
import math
import os
import sys

base, new, game, out = sys.argv[1:5]


def load(d):
    rows = {}
    for f in glob.glob(os.path.join(d, game + '_*.tsv')):
        with open(f) as fh:
            header = fh.readline().rstrip('\n').split('\t')
            for line in fh:
                r = dict(zip(header, line.rstrip('\n').split('\t')))
                rows[(r['level'], r['camera'], r['tlv_id'], r['object_id'])] = r
    return rows


a, b = load(base), load(new)
counts = collections.Counter()
total = collections.Counter()
lines = []
for k, ra in a.items():
    rb = b.get(k)
    if rb is None or ra['x'] == '-' or rb['x'] == '-':
        continue
    kind = '%s/%s' % (ra['tlv_type'], ra['class'])
    total[kind] += 1
    for xs in ('', 'frame1_'):
        try:
            xa, ya, xb, yb = float(ra[xs + 'x']), float(ra[xs + 'y']), float(rb[xs + 'x']), float(rb[xs + 'y'])
        except (ValueError, KeyError):
            continue
        row = any(math.floor(ya + f) != math.floor(yb + f) for f in (0.0, 0.5))
        col = math.floor(xa * 40 / 23) != math.floor(xb * 40 / 23)
        if row or col:
            counts[(kind, 'row' if row else 'column')] += 1
            lines.append('%s %s %s %s -> %s %s' % (kind, k[0], k[2], (xa, ya), (xb, yb), xs or 'spawn'))
            break
with open(out, 'w') as f:
    f.write('\n'.join(lines) + '\n')
print('%-40s %6s %6s' % ('type/class', 'rows', 'drawn on another pixel row or column'))
for kind in sorted(total):
    n = sum(v for (kk, _), v in counts.items() if kk == kind)
    if n:
        print('%-40s %6d %6d' % (kind, total[kind], n))
print('objects drawn on another pixel row or column:', sum(counts.values()), 'of', sum(total.values()))
