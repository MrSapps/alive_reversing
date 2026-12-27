#!/usr/bin/env python3
"""numbers_guard.py [tree] [--lower]: the numbers and margins of the old world and map code (Source/relive_lib/Bot) may only fall.
numbers_allow.tsv holds for each file how many bare numbers above 2 and how many margins it had when it was last lowered; a file with more, or
one that is not listed and has any, fails. So does one with fewer: --lower writes the lower counts down (it raises none and adds no file).
A margin is a place held against a box moved by a number, or a distance held against a number. The core (BotCore) may have none at all.
What is wanted instead: a constant or a pure function of the game's own code, a fact of the level data, or a try in the game."""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LIST = os.path.join(HERE, "numbers_allow.tsv")
NUMBER = re.compile(r"(?<![\w.])(0x[0-9A-Fa-f]+|\d+(?:\.\d+)?(?:e\d+)?)(?![\w.]*[\"'])")
MARGIN = re.compile(r"m[XY][12]\s*[-+]\s*\d|std::abs\([^;]*\)\s*(?:<=?|>=?)\s*(?:[3-9]|\d\d)")


def count(text):
    """(bare numbers above 2, lines with a margin) of one file's code; comments, strings and includes are none."""
    numbers = margins = 0
    for raw in text.split("\n"):
        if raw.lstrip().startswith("#include"):
            continue
        code = re.sub(r'"(\\.|[^"\\])*"', '""', raw).partition("//")[0]
        numbers += sum(1 for m in NUMBER.finditer(code) if float(int(m[1], 16) if m[1].startswith("0x") else m[1]) > 2)
        margins += 1 if MARGIN.search(code) else 0
    return numbers, margins


def counts(root, part):
    found = {}
    for folder, _, files in os.walk(os.path.join(root, "relive_lib", part)):
        for name in files:
            if name.endswith((".cpp", ".hpp")):
                path = os.path.join(folder, name)
                with open(path, errors="replace") as f:
                    found[os.path.relpath(path, os.path.join(root, "relive_lib")).replace(os.sep, "/")] = count(f.read())
    return found


def read_list():
    with open(LIST) as f:
        rows = [line.rstrip("\n").split("\t") for line in f if line.strip() and not line.startswith("#")]
    return {name: (int(numbers), int(margins)) for name, numbers, margins in rows}


def faults(now, core, allowed):
    """What is wrong, a line each: more than is allowed, fewer than is written down, a margin in the core."""
    bad = []
    for name in sorted(set(now) | set(allowed)):
        has, may = now.get(name, (0, 0)), allowed.get(name, (0, 0))
        for what, mine, limit in zip(("numbers", "margins"), has, may):
            if mine > limit:
                bad.append(f"{name}: {mine} {what} (limit {limit}): from the game's code, the level data or a try, not written down here")
            elif mine < limit:
                bad.append(f"{name}: {mine} {what}, {limit} are written down: run numbers_guard.py --lower")
    return bad + [f"{name}: {margins} margins in the core (none allowed)" for name, (_, margins) in sorted(core.items()) if margins]


def lower(now, allowed):
    return {name: tuple(min(a, b) for a, b in zip(now[name], may)) for name, may in allowed.items() if name in now and any(map(min, now[name], may))}


def write_list(rows):
    with open(LIST, "w") as f:
        f.write("# file\tbare numbers above 2\tmargins: numbers_guard.py. They may only fall\n")
        f.writelines(f"{name}\t{numbers}\t{margins}\n" for name, (numbers, margins) in sorted(rows.items()))


def main(arguments):
    places = [a for a in arguments if not a.startswith("--")]
    root = os.path.abspath(places[0] if places else os.path.join(HERE, "..", ".."))
    now, core, allowed = counts(root, "Bot"), counts(root, "BotCore"), read_list()
    if "--lower" in arguments:
        allowed = lower(now, allowed)
        write_list(allowed)
    bad = faults(now, core, allowed)
    for line in bad:
        print("numbers_guard:", line)
    print(f"numbers_guard: {'FAILED, %d' % len(bad) if bad else 'ok'}, {sum(n for n, _ in now.values())} numbers and {sum(m for _, m in now.values())} margins in Bot")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
