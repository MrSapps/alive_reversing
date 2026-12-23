#!/usr/bin/env python3
"""Compares two interaction tables (placement_report.py's <game>_interaction_table.tsv): the original levels' and the placed levels'. Lists every object whose
set of positions Abe can use it from, the positions he lines up on at a door, or its exit differs, and counts the rest. Measurement only.

usage: interaction_diff.py <old table.tsv> <new table.tsv> [only type]
"""
import csv
import sys


def load(path):
    rows = {}
    with open(path) as f:
        for r in csv.DictReader(f, delimiter='\t'):
            rows[(r['level'], r['path'], r['id'])] = r
    return rows


def main():
    old, new = load(sys.argv[1]), load(sys.argv[2])
    only = sys.argv[3] if len(sys.argv) > 3 else None
    same = 0
    differing = []
    for key in sorted(old):
        if key not in new:
            differing.append((key, 'missing in the new table', '', ''))
            continue
        a, b = old[key], new[key]
        if only and a['type'] != only:
            continue
        changes = []
        for col in ('usable_xs', 'uses_from', 'lines_up_on_x', 'exit', 'door_object'):
            if a[col] != b[col]:
                changes.append((col, a[col], b[col]))
        if changes:
            differing.append((key, a['type'], a['rect'] + ' -> ' + b['rect'], changes))
        else:
            same += 1
    print('rows %d, same %d, differing %d' % (len(old), same, len(differing)))
    for key, typ, rect, changes in differing:
        print('%s %s %s' % ('/'.join(key), typ, rect))
        if changes:
            for col, x, y in (changes if isinstance(changes, list) else []):
                print('    %-14s %s  ->  %s' % (col, x, y))


main()
