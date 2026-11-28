#!/usr/bin/env python3
"""Stage 10: the spawn dump names an animation "<theme>/<name>" now. Checks every row that differs from the baseline only in its 'anim' field: the old name, mapped by
kAnimRecConversionInfo (old id -> theme, new name), is the new one. Usage: theme_anim_check.py <AnimConversionInfo.cpp> <diff_*.txt>..."""
import re, sys, ast

rec = {}
for m in re.finditer(r'\{ AnimId::(\w+), EAnimGroup::\w+, \{"(\w+)", AnimId::(\w+) \}', open(sys.argv[1]).read()):
    rec[m.group(1)] = (m.group(2), m.group(3))
names = {}
for m in re.finditer(r'\{AnimId::(\w+), "(\w+)"\}', open(sys.argv[1]).read()):
    names[m.group(1)] = m.group(2)

bad = 0
checked = 0
other = 0
for path in sys.argv[2:]:
    for line in open(path):
        i = line.rfind(") {'")
        if i < 0 or "'anim'" not in line:
            continue
        try:
            fields = ast.literal_eval(line[i + 2:].strip())
        except Exception:
            continue
        if set(fields) != {'anim'}:
            other += 1
            print("OTHER FIELDS", line.strip()[:200])
            continue
        if not isinstance(fields['anim'], tuple):
            continue
        old, new = fields['anim']
        checked += 1
        if old in rec:
            theme, newid = rec[old]
            want = theme + "/" + names[newid]
        else:
            # an animation that is not themed by id (doors: Door_Closed) keeps its name, the theme is in front
            want = None
        ok = (new == want) if want else (new.split("/")[-1] == old)
        if not ok:
            bad += 1
            print("MISMATCH", old, new, "want", want)
print("checked", checked, "bad", bad, "other", other)
sys.exit(1 if bad or other else 0)
