"""A markdown table, one row per (TLV type / class), from the .summary and .txt of dump_diff runs: rows, identical rows, rows that differ, the largest y change
and the rows outside the agreed rule (see diff_outliers.py). usage: diff_type_table.py <game label> <diff.summary> <diff.txt> [tolerance] [<type prefix>=<tolerance> ...]
A ray of length L cuts the game's hit y by up to L/256, and the level has the line's own y: so a type with a long ray gets its own tolerance."""
import ast
import re
import sys


def main():
    label, summary, text = sys.argv[1], sys.argv[2], sys.argv[3]
    tol = 3.0 / 32.0
    per_type = {}
    for arg in sys.argv[4:]:
        if '=' in arg:
            name, value = arg.split('=')
            per_type[name] = float(value)
        else:
            tol = float(arg)
    outside = {}
    for line in open(text):
        if ') {' not in line or line.startswith(' '):
            continue
        head, _, rest = line.partition(' (')
        fields = ast.literal_eval(rest[rest.index(') {') + 2:])
        limit = next((v for k, v in per_type.items() if head.strip().startswith(k)), tol)
        bad = [n for n, (a, b) in fields.items() if (n not in ('y', 'frame1_y')) or abs(float(b) - float(a)) > limit]
        if bad:
            outside.setdefault(head.strip(), []).append(bad)
    cur = None
    rows = []
    for line in open(summary):
        m = re.match(r'^([a-z_0-9]+/\S+)\s+rows\s+(\d+) identical\s+(\d+) differ\s+(\d+)\s+fields (\{.*\})', line)
        if m:
            cur = {'type': m.group(1), 'rows': int(m.group(2)), 'identical': int(m.group(3)), 'differ': int(m.group(4)),
                   'fields': ast.literal_eval(m.group(5)), 'dy': 0.0, 'dx': 0.0}
            rows.append(cur)
            continue
        m = re.match(r'^\s+(dy|dx): (\{.*\})', line)
        if m and cur:
            d = ast.literal_eval(m.group(2))
            if d:
                cur[m.group(1)] = max(abs(k) for k in d)
    print('| %s type / class | rows | identical | differ | largest y change | largest x change | outside the rule |' % label)
    print('|---|---|---|---|---|---|---|')
    for r in rows:
        print('| %s | %d | %d | %d | %s | %s | %d |' % (r['type'], r['rows'], r['identical'], r['differ'], ('%.4f' % r['dy']) if r['dy'] else '-', ('%.0f' % r['dx']) if r['dx'] else '-', len(outside.get(r['type'], []))))


main()
