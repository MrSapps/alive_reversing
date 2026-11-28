#!/usr/bin/env python3
"""Compares every converted path.json with the original conversion's and lists every differing field (the paths' JSON, recursively), counting the differences by the path to the field.
Expected: "path_version" and the four authoring-fix objects (one side of the rectangle, a well's leaf fields). Measurement only.

usage: tree_diff.py <original data dir (has ae/ and ao/)> <converted data dir (has ae/ and ao/)>
"""
import collections, glob, json, os, re, sys

orig, conv = sys.argv[1:3]
counts = collections.Counter()
examples = {}


def walk(a, b, path, where):
    if type(a) != type(b):
        note(path, where, a, b)
    elif isinstance(a, dict):
        for k in sorted(set(a) | set(b)):
            if k not in a or k not in b:
                note(path + '/' + k, where, a.get(k), b.get(k))
            else:
                walk(a[k], b[k], path + '/' + k, where)
    elif isinstance(a, list):
        if len(a) != len(b):
            note(path + '[len]', where, len(a), len(b))
            return
        for i, (x, y) in enumerate(zip(a, b)):
            walk(x, y, path + '[]', where if not (isinstance(x, dict) and 'tlv_type' in x) else where + ' ' + x.get('base', {}).get('id', {}).get('guid', ''))
    elif a != b:
        note(path, where, a, b)


def note(path, where, a, b):
    key = re.sub(r'\[\]', '', path)
    counts[key] += 1
    examples.setdefault(key, []).append((where.strip(), a, b))


files = 0
for game in ('ae', 'ao'):
    for f in sorted(glob.glob(os.path.join(orig, game, 'relive_data', game, 'levels', '*', '*', 'path.json'))):
        g = os.path.join(conv, game, 'relive_data', game, os.path.relpath(f, os.path.join(orig, game, 'relive_data', game)))
        walk(json.load(open(f)), json.load(open(g)), '', game + ' ' + os.path.relpath(f, os.path.join(orig, game, 'relive_data', game)))
        files += 1
print(files, 'path.json files compared')
for k, v in sorted(counts.items()):
    print('%6d  %s' % (v, k))
    for e in examples[k][:6]:
        print('        ', e)
