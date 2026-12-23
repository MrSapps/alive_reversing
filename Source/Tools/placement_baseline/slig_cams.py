#!/usr/bin/env python3
"""cameras that have an object of a class, from a spawn dump: prints level:path:cam, at most N per level. usage: slig_cams.py <dump dir> <class substring> [per level]"""
import csv, glob, os, sys
per = int(sys.argv[3]) if len(sys.argv) > 3 else 2
out = []
for f in sorted(glob.glob(os.path.join(sys.argv[1], '*.tsv'))):
    n = 0
    seen = set()
    for r in csv.DictReader(open(f), delimiter='\t'):
        if sys.argv[2] in r['class'] and r['tlv_type'] == sys.argv[2].lower() or (sys.argv[2].lower() == r['tlv_type']):
            c = '%s:%s:%s' % (r['level'], r['path'], r['camera'])
            if c not in seen and n < per:
                seen.add(c); out.append(c); n += 1
print(' '.join(out))
