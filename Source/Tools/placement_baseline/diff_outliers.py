"""Lists the rows of a dump_diff text file that are outside the agreed rule: x, scale, facing, animation, on-line and frame-1 on-line identical; y within
a tolerance (default 3/32: the quantisation of the longest rays, which cut the hit by up to length/256 and so move y by up to 0.12 for a 30 long ray).
usage: diff_outliers.py <diff.txt> [tolerance]  prints one line per outlier, and a per type count of rows inside the rule."""
import ast
import collections
import sys


def main():
    path = sys.argv[1]
    tol = float(sys.argv[2]) if len(sys.argv) > 2 else 3.0 / 32.0
    inside = collections.Counter()
    outliers = []
    for line in open(path):
        if '(' not in line or ') {' not in line or line.startswith(' '):
            continue
        head, _, rest = line.partition(' (')
        key = '(' + rest[:rest.index(') {') + 1]
        fields = ast.literal_eval(rest[rest.index(') {') + 2:])
        kind = head.strip()
        ok = True
        why = []
        for name, (old, new) in fields.items():
            if name in ('y', 'frame1_y'):
                if abs(float(new) - float(old)) > tol:
                    ok = False
                    why.append('%s %s -> %s' % (name, old, new))
            else:
                ok = False
                why.append('%s %s -> %s' % (name, old, new))
        if ok:
            inside[kind] += 1
        else:
            outliers.append((kind, key, why))
    for kind, count in sorted(inside.items()):
        print('inside the rule  %-34s %d' % (kind, count))
    for kind, key, why in outliers:
        print('OUTSIDE          %-34s %s  %s' % (kind, key, '; '.join(why)))
    print('outliers: %d' % len(outliers))


main()
