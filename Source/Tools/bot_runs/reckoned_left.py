#!/usr/bin/env python3
"""reckoned_left.py <folder of the maps and the probe's answers (probe_moves.py)> [<another folder of answers>] [-v] [--guard]: every hop, fall and running jump of each
measured path's map (.nav, as the program itself dumps it) that the game did not make, by kind and by why. A path with no measured edge at all is counted apart.
--guard: exit 1 when one is left for another reason than those of ALLOWED: the state of a thing of the path, which the probe (Bot/World/MoveProbe) does not set.
The guard of research/realrest.md: run it after every new table (nc/realrest_guard.sh)."""
import collections, glob, os, re, sys

EDGE = re.compile(r"(?:ride )?(hop|fall|runjump) (-?\d+),(-?\d+) -> (-?\d+),(-?\d+)(.*)$")
MOVE = re.compile(r"(\w+) (left|right) (-?\d+),(-?\d+) (half|full) -> ([a-z ]+?) (-?\d+),(-?\d+) (half|full) turns (\d+) takes off (-?\d+)(?: lands (-?\d+),(-?\d+))?")
FLOOR = re.compile(r"floor\d+ (?:bg|fg) x (-?\d+)\.\.(-?\d+) y (-?\d+)(?:\.\.(-?\d+))? cells \d+( trapdoor| liftfloor)?")
RIDDEN = "ridden: the beast's own moves are not the probe's"
WELL = "into a well: where it throws him hangs on its switch"
LIFT = "a lift: its stop at one end, or its shaft under the move"
TRAP = "a trap door: at one end, under the move, or fallen through while it is open"
LEAVES = "leads out of the path: the game took him into another path (the way out itself is the map's exit)"
RUNOUT = "made, and he ran out over a trap door or a lift's floor: where he ends hangs on its state"
NOCELL = "made, and he ended where the map has no cell (research/realrest.md names each)"
ALLOWED = (RIDDEN, WELL, LIFT, TRAP, LEAVES, RUNOUT, NOCELL)
NEAR = 12  # a floor's y and where he stood on it: as verdicts of the probe's answers go


def on_floor(floors, x, y, moving):
    """A floor of the map (only one that moves: a trap door, a lift's) with that place on it."""
    return any(x1 - NEAR <= x <= x2 + NEAR and min(y1, y2) - NEAR <= y <= max(y1, y2) + NEAR and (kind or not moving) for x1, x2, y1, y2, kind in floors)


def of_the_made(got, floors):
    """Why a reckoned move stays that the game made with another end."""
    how, to_x, to_y, land_x, land_y = got
    if how == "stands" and land_x is not None and any(on_floor(floors, x, land_y, True) for x in range(min(land_x, to_x), max(land_x, to_x) + 1, NEAR)):
        return RUNOUT
    if how in ("stands", "pulls up") and not on_floor(floors, to_x, to_y, False):
        return NOCELL
    return f"made ({how}), and the reckoned one kept"


def why(kind, rest, x, y, made, floors):
    words = rest.split()
    side = "left" if "left" in words else "right"
    off = int(words[words.index("off") + 1]) if "off" in words else None
    if "ride" in words:
        return RIDDEN
    if "well" in words:
        return WELL
    if "lift" in words or "shaft" in words or "bylift" in words:
        return LIFT
    if "trap" in words or "ontrap" in words or "bytrap" in words:
        return TRAP
    rolled = kind == "fall" and ("crouched" in words or "low" in words)
    asked = "rolloff" if rolled else "hoplet" if "letsgo" in words else {"hop": "hop", "fall": "off", "runjump": "runjump"}[kind]
    got = made.get((asked, side, x, y, off if kind == "runjump" else None))
    if got is None:
        return f"never made: the probe has no {asked} from there"
    if got[0] == "leaves":
        return LEAVES
    if got[0] in ("cannot stand there", "never rests"):
        return f"no end seen: {got[0]}"
    return of_the_made(got, floors)


def answers(folders, name):
    made = {}
    for folder in folders:
        txt = os.path.join(folder, name + ".txt")
        for line in open(txt) if os.path.exists(txt) else ():
            m = MOVE.match(line)
            if m: # (a roll off is the end cell's, wherever he rolled in from; of two the one that was seen)
                x = int(m[11]) if m[1] in ("rolloff", "runoff") else int(m[3])
                key = (m[1], m[2], x, int(m[4]), int(m[11]) if m[1] == "runjump" else None)
                said = (m[6], int(m[7]), int(m[8]), int(m[12]) if m[12] else None, int(m[13]) if m[13] else None)
                made[key] = said if key not in made or made[key][0] == "cannot stand there" else made[key]
    return made


def main(folders, verbose, guard):
    total = collections.Counter(); unmeasured = collections.Counter(); paths = [0, 0]; measured = collections.Counter(); bad = []
    for nav in sorted(glob.glob(os.path.join(folders[0], "*.nav"))):
        name = os.path.basename(nav)[:-4]
        made = answers(folders, name)
        lines = open(nav).read().split("\n")
        on_table = any(" measured" in l for l in lines)
        floors = [(int(f[1]), int(f[2]), int(f[3]), int(f[4] or f[3]), f[5]) for f in filter(None, map(FLOOR.match, lines))]
        paths[0 if on_table else 1] += 1
        for e in filter(None, map(EDGE.match, lines)):
            if " measured" in e[6]:
                measured[e[1]] += 1
            elif not on_table:
                unmeasured[e[1]] += 1
            else:
                w = why(e[1], e[6], int(e[2]), int(e[3]), made, floors)
                total[(e[1], w)] += 1
                bad += [f"{name}: {e[0]} :: {w}"] if w not in ALLOWED else []
                if verbose:
                    print(name, e[0], "::", w)
    kinds = ("hop", "fall", "runjump")
    print(f"{paths[0]} paths with measured moves, {paths[1]} without ({dict(unmeasured)} reckoned there)")
    print("measured:", dict(measured))
    print("reckoned on measured paths:", {k: sum(n for (kk, _), n in total.items() if kk == k) for k in kinds})
    for w in sorted({w for _, w in total}):
        print("| " + w + " | " + " | ".join(str(total.get((k, w), 0)) for k in kinds) + " |")
    if guard and bad:
        print(f"NOT OK: {len(bad)} reckoned crossing moves are left for no reason of the list:")
        print("\n".join(bad[:40]))
        return 1
    if guard:
        print("OK: every reckoned crossing move that is left hangs on the state of a thing")
    return 0


if __name__ == "__main__":
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    if not args:
        sys.exit(__doc__)
    sys.exit(main(args, "-v" in sys.argv, "--guard" in sys.argv))
