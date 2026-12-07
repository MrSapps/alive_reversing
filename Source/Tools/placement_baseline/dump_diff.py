#!/usr/bin/env python3
"""Diffs two spawn dump directories (run_spawn_dump.py): the baseline and a dump of converted data. Measurement only.

usage: dump_diff.py <baseline dir> <new dir> <out file> [<game>]
Rows are matched by (level, start camera, TLV id, object id). Compared: x, y, scale, facing, anim, on_line, and the frame-1 state. The TLV
rectangle itself is expected to differ for a type that is baked, so it is not compared. Prints, per TLV type: rows, identical rows, and
for the differing ones which fields differ, with the distribution of dx and dy.
"""
import collections
import glob
import os
import sys

FIELDS = ['x', 'y', 'scale', 'facing', 'anim', 'on_line', 'frame1', 'frame1_x', 'frame1_y', 'frame1_on_line']


def load(directory, game):
    rows = {}
    for f in sorted(glob.glob(os.path.join(directory, (game + '_' if game else '') + '*.tsv'))):
        with open(f) as fh:
            header = fh.readline().rstrip('\n').split('\t')
            for line in fh:
                r = dict(zip(header, line.rstrip('\n').split('\t')))
                rows[(r['level'], r['path'], r['camera'], r['tlv_id'], r['object_id'])] = r
    return rows


def num(v):
    try:
        return float(v)
    except ValueError:
        return None


def main():
    base_dir, new_dir, out = sys.argv[1:4]
    game = sys.argv[4] if len(sys.argv) > 4 else ''
    a = load(base_dir, game)
    b = load(new_dir, game)
    lines = []
    per_type = collections.defaultdict(lambda: collections.Counter())
    dist = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    detail = []
    only_a = [k for k in a if k not in b]
    only_b = [k for k in b if k not in a]
    for k, ra in a.items():
        rb = b.get(k)
        if rb is None:
            continue
        t = ra['tlv_type'] + '/' + ra['class']
        per_type[t]['rows'] += 1
        diff = [f for f in FIELDS if ra[f] != rb[f]]
        if not diff:
            per_type[t]['identical'] += 1
            continue
        per_type[t]['differ'] += 1
        for f in diff:
            per_type[t]['field_' + f] += 1
        for f in ('x', 'y', 'frame1_x', 'frame1_y'):
            if f in diff and num(ra[f]) is not None and num(rb[f]) is not None:
                dist[t][f][round(num(rb[f]) - num(ra[f]), 4)] += 1
        detail.append((t, k, {f: (ra[f], rb[f]) for f in diff}))
    lines.append('rows in the baseline %d, in the new dump %d; only in the baseline %d, only in the new %d' % (len(a), len(b), len(only_a), len(only_b)))
    for t, c in sorted(per_type.items()):
        if c['differ']:
            lines.append('%-40s rows %5d identical %5d differ %5d  fields %s' % (t, c['rows'], c['identical'], c['differ'], {k[6:]: v for k, v in c.items() if k.startswith('field_')}))
            for f, d in dist[t].items():
                lines.append('      d%s: %s' % (f, dict(sorted(d.items()))))
    lines.append('types with every row identical: %d' % sum(1 for c in per_type.values() if not c['differ']))
    with open(out, 'w') as f:
        f.write('\n'.join(lines) + '\n\nDETAIL (type, key, fields: baseline -> new)\n')
        for t, k, d in sorted(detail, key=lambda x: (x[0], x[1])):
            f.write('%s %s %s\n' % (t, k, d))
        if only_a:
            f.write('\nONLY IN BASELINE\n' + '\n'.join(str(k) for k in only_a[:200]) + '\n')
        if only_b:
            f.write('\nONLY IN NEW\n' + '\n'.join(str(k) for k in only_b[:200]) + '\n')
    print('\n'.join(lines))


main()
