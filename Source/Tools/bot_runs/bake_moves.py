#!/usr/bin/env python3
"""bake_moves.py <work folder of probe_moves.py> <out.inc>: the table of what the game did with each hop, step off a floor and running jump from each cell of
every path, as Bot/World/MovesTable.cpp takes it in. The first line of a path: path <level>/<path> <hash of what lies where in it>. Then a line for all the
moves that end alike: <h|o|r><l|r><f|b> <y> <take-off, from where he stands> <s: stands, p: pulls himself up, d: dies, u: no end of it was seen>
[<x> <y>, from where he stands, <f|b> <turns>] : <x>[*<cells one after the other>]..."""
import glob
import os
import re
import sys

MOVE = re.compile(r"(hop|off|runjump) (left|right) (-?\d+),(-?\d+) (half|full) -> ([a-z ]+?) (-?\d+),(-?\d+) (half|full) turns (\d+) takes off (-?\d+)$")
ENDS = {"stands": "s", "pulls up": "p", "dies": "d"}
SCALE = {"half": "b", "full": "f"}
STEP = {"b": 13, "f": 25}  # NavGraph::GridStep
LITERAL = 15000  # one compiler takes no longer one


def rows(xs, step):
    """Those x as <first>*<how many>, a step apart."""
    out = []
    for x in sorted(set(xs)):
        if out and x == out[-1][0] + out[-1][1] * step:
            out[-1][1] += 1
        else:
            out.append([x, 1])
    return " ".join(str(x) if n == 1 else f"{x}*{n}" for x, n in out)


def table(text):
    """The lines of one path's file, the ones that end alike as one."""
    lines = text.splitlines()
    alike = {}
    for line in lines[1:]:
        m = MOVE.match(line)
        if not m:
            continue
        x, y, to_x, to_y, turns, takes_off = (int(m[i]) for i in (3, 4, 7, 8, 10, 11))
        end = ENDS.get(m[6], "u")
        key = [m[1][0] + m[2][0] + SCALE[m[5]], y, takes_off - x, end]
        key += [to_x - x, to_y - y, SCALE[m[9]], turns] if end in "sp" else []
        alike.setdefault(tuple(key), []).append(x)
    return [lines[0]] + [" ".join(map(str, key)) + " : " + rows(xs, STEP[key[0][2]]) for key, xs in alike.items()]


def literals(lines):
    piece = ""
    for line in lines:
        if len(piece) + len(line) > LITERAL:
            yield piece
            piece = ""
        piece += line + "\n"
    yield piece


def main(work, out):
    count = 0
    with open(out, "w") as o:
        for name in sorted(glob.glob(os.path.join(work, "*.txt"))):
            with open(name) as f:
                text = f.read()
            if not text.startswith("path "):
                raise SystemExit(f"{name}: its first line does not name a path")
            count += 1
            o.writelines(f'R"m({piece})m",\n' for piece in literals(table(text)))
    print(f"{count} paths, {os.path.getsize(out)} bytes")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
