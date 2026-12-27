#!/usr/bin/env python3
"""probe_moves.py <program> <game folder> <ao|ae> <work folder> [jobs] [level[/path]...]: the game makes every move from every cell of every path once
(the script command bot_moves, Bot/World/MoveProbe.hpp). For each path <work folder>/<level>_<path>.txt: what came of the moves, .nav: the map.
Each path begins at its first camera; where the game does not come through from there, at the next. bake_moves.py makes the table of it."""
import json
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

NOT_PLAYED = ("menu", "credits")
SECONDS = 1500


def paths(data, game):
    """(level, path, its cameras) of each path that is played."""
    levels = os.path.join(data, "relive_data", game, "levels")
    for level in sorted(os.listdir(levels)):
        for path in sorted((p for p in os.listdir(os.path.join(levels, level)) if p.isdigit()), key=int):
            if level not in NOT_PLAYED:
                with open(os.path.join(levels, level, path, "path.json")) as f:
                    yield level, path, sorted(int(c["name"]) for c in json.load(f)["map"]["cameras"] if c["name"])


def play(program, data, game, script, log):
    command = [program] + (["-AO"] if game == "ao" else []) + ["-automation=" + script, "-renderer=null", "-null_audio", "-max_fps=0"]
    scope = ["systemd-run", "--user", "--scope", "-q", "-p", "MemoryMax=2G", "-p", "MemorySwapMax=0", "nice", "-n", "19"]
    with open(log, "w") as out:
        try:
            return subprocess.run(scope + command, cwd=data, env={**os.environ, "SDL_VIDEO_DRIVER": "offscreen", "SDL_AUDIO_DRIVER": "dummy"}, stdout=out, stderr=out, timeout=SECONDS).returncode
        except subprocess.TimeoutExpired:
            return "too long"


def probe(program, data, game, work, level, path, cameras):
    base = os.path.join(work, f"{level}_{path}")
    ends = []
    for camera in cameras:
        with open(base + ".script", "w") as f:
            f.write(f"timeout 9000000\nstart {level} {path} {camera}\nwait_until in_game\ndraw 0\nwait_frames 30\nbot_nav_dump {base}.nav\nbot_moves {base}.txt\nquit\n")
        ends.append(play(program, data, game, base + ".script", base + ".log"))
        if ends[-1] == 0 and os.path.exists(base + ".txt"):
            with open(base + ".txt") as f:
                return f"{level}/{path}: camera {camera}, {sum(1 for _ in f)} moves"
    return f"{level}/{path}: NOT MEASURED, from each of {len(cameras)} cameras it ended with {ends}"


def main(program, data, game, work, *rest):
    program, work = os.path.abspath(program), os.path.abspath(work)
    jobs = int(rest[0]) if rest else 2
    wanted = rest[1:]
    os.makedirs(work, exist_ok=True)
    todo = [p for p in paths(data, game) if not wanted or p[0] in wanted or f"{p[0]}/{p[1]}" in wanted]
    with ThreadPoolExecutor(jobs) as pool:
        said = list(pool.map(lambda p: probe(program, data, game, work, *p), todo))
    print("\n".join(said))
    missing = [s for s in said if "NOT MEASURED" in s]
    print(f"{len(said) - len(missing)} of {len(said)} paths measured")
    return 1 if missing else 0


if __name__ == "__main__":
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
