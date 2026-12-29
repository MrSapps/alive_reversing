#!/usr/bin/env python3
"""bake_moves.py <work folder of probe_moves.py> <out.inc>: the table of what the game did with each hop, step off a floor and running jump from each cell of
every path, with the climbs that lead somewhere, a turn round and some cells of each gait, as Bot/World/MovesTable.cpp takes it in.
The first line of a path: path <level>/<path> <hash of what lies where in it>. Then a line for all the moves that end alike:
<h: hop, o: step off, r: running jump, u: up, d: down, t: turn, n: run, w: walk, s: sneak, e: into a well, g: with its switch on, c: crouched and rolled off a floor's end, l: a hop that
hung, with his hands let go, x: off a floor's end at a run><l|r><f|b> <y> <take-off (of a gait: where he goes; of a roll or a run off: the end cell), from where he stands>
<s: stands, p: pulls himself up, d: dies, o: he went off the path's screens, n: the game does not let it begin (no screen there, he can not stand in the cell, down does not crouch him, the roll does not leave the floor),
u: no end of it was seen> [<x> <y>, from where he stands, <f|b> <turns>[ <x> <y>: where he came down, when he stood elsewhere]]
: <x>[*<cells one after the other>]..."""
import glob
import os
import re
import sys

MOVE = re.compile(r"(\w+) (left|right) (-?\d+),(-?\d+) (half|full) -> ([a-z ]+?) (-?\d+),(-?\d+) (half|full) turns (\d+) takes off (-?\d+)(?: lands (-?\d+),(-?\d+))?$")
KINDS = {"hop": "h", "off": "o", "runjump": "r", "up": "u", "down": "d", "turn": "t", "run": "n", "walk": "w", "sneak": "s", "well": "e", "wellon": "g", "rolloff": "c", "hoplet": "l", "runoff": "x"}
ENDS = {"stands": "s", "pulls up": "p", "dies": "d", "off the screens": "o", "no screen there": "n", "does not begin": "n", "cannot stand there": "n"}
CROSSES = ("hop", "off", "runjump", "rolloff", "hoplet", "runoff")
GAITS = ("turn", "run", "walk", "sneak")
CLIMB = 20  # so far up or down it was a climb: a key held where there is nothing to climb leaves him where he is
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
    once = {}
    for line in lines[1:]:
        m = MOVE.match(line)
        if not m:
            continue
        x, y, to_x, to_y, turns, takes_off = (int(m[i]) for i in (3, 4, 7, 8, 10, 11))
        end = "s" if m[1] in ("down", "rolloff") and m[6] == "is at" else ENDS.get(m[6], "u")
        if m[6] == "cannot stand there" and takes_off != x and m[1] in ("rolloff", "runoff"):
            end = "u"  # (where the run-up begins, not in the end cell: nothing is said of that end)
        if (m[1] in ("up", "down") and (end not in "sp" or abs(to_y - y) < CLIMB)) or (m[1] in GAITS and (end != "s" or to_x != takes_off)):
            continue
        key = [KINDS[m[1]] + m[2][0] + SCALE[m[5]], y, takes_off - x, end]
        key += [to_x - x, to_y - y, SCALE[m[9]], turns] if end in "sp" else []
        key += [int(m[12]) - x, int(m[13]) - y] if end == "s" and m[12] and m[1] in CROSSES and int(m[12]) != to_x else []
        if m[1] in GAITS:
            of = (key[0], takes_off - x)  # (nothing about it is of the one floor: the quickest, for a wait of his is none of it)
            if of in once and once[of][0] <= turns:
                continue
            alike.pop(once[of][1], None) if of in once else None
            once[of] = (turns, tuple(key))
            alike[tuple(key)] = [x]
            continue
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
