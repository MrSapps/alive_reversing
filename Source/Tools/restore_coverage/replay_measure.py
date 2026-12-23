#!/usr/bin/env python3
"""replay_measure.py: does a restored world play on exactly as the world it was saved from?

  replay_measure.py --binary <relive> --data <game data dir> --game ao|ae --level <name> --path <n> --camera <n>
                    [--at 60] [--frames 300] [--mode memory|file|both] [--inputs <replay file>] [--full] [--work <dir>] [--raw]

Two runs from the same camera (the engine's own `start`): the control plays --at + --frames frames; the other plays --at frames, then the
world is saved and loaded back (memory: restore_at, the engine's quicksave in memory; file: save_world then load_world through a file),
and plays on --frames frames. Both log StateHash every frame (hash_log). The second column of a line is the whole hash, the third leaves
out the order of the animations (which differs between runs and changes nothing in play): that one is compared, for each of the --frames
frames after the restore. Prints "equal over N frames" or the first frame that differs; with --full the parts of that frame
(which object, which part) are printed as well. --raw adds -hash_raw: the memory of every object is hashed too, which also shows members
no save state carries. Exit status 0 when equal.
"""
import argparse, gzip, os, re, subprocess, sys


def script(args, restore_lines, hashfile):
    lines = ['timeout 6000000', 'start %s %d %d' % (args.level, args.path, args.camera), 'wait_until in_game', 'draw 0', 'wait_frames 5']
    if args.inputs:
        lines.append('replay %s' % args.inputs)
    lines.append('hash_log %s%s' % (hashfile, ' full' if args.full else ''))
    lines.append('wait_frames %d' % args.at)
    lines += restore_lines
    lines.append('wait_frames %d' % args.frames)
    lines.append('quit')
    return '\n'.join(lines) + '\n'


def play(args, name, text):
    p = os.path.join(args.work, name + '.txt')
    open(p, 'w').write(text)
    cmd = [os.path.abspath(args.binary), '-AO' if args.game == 'ao' else '-AE', '-automation=' + p, '-renderer=null', '-null_audio', '-max_fps=0']
    if args.raw:
        cmd.append('-hash_raw')
    env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy')
    r = subprocess.run(cmd, cwd=args.data, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=args.timeout)
    out = r.stdout.decode(errors='replace')
    open(os.path.join(args.work, name + '.out'), 'w').write(out)
    return r.returncode, out


def load(path):
    frames = []
    cur = None
    for l in open(path, errors='replace'):
        m = re.match(r'^(\d+) ([0-9a-f]{16}) ([0-9a-f]{16})$', l)
        if m:
            cur = [int(m.group(1)), m.group(2), m.group(3), []]
            frames.append(cur)
        elif cur is not None:
            cur[3].append(l.rstrip('\n'))
    return frames


def compare(args, a, b, label):
    last_a = {f[0]: f for f in a}
    last_b = {f[0]: f for f in b}
    first = args.at + 1
    checked = 0
    for fr in range(first, first + args.frames):
        if fr not in last_a or fr not in last_b:
            continue
        checked += 1
        x, y = last_a[fr], last_b[fr]
        if x[2] != y[2]:
            print('%s: DIFFERENT at frame %d (%d frames after the restore), %d frames compared' % (label, fr, fr - args.at, checked))
            if args.full:
                import difflib
                for l in list(difflib.unified_diff(x[3], y[3], lineterm='', n=0))[:40]:
                    print('   ', l[:200])
            return False
    if checked == 0:
        print('%s: NOTHING COMPARED (no frame after %d in both logs): the run ended early, see %s' % (label, args.at, args.work))
        return False
    print('%s: equal over %d frames after the restore' % (label, checked))
    return True


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--binary', required=True)
    ap.add_argument('--data', required=True)
    ap.add_argument('--game', choices=['ao', 'ae'], required=True)
    ap.add_argument('--level', required=True)
    ap.add_argument('--path', type=int, required=True)
    ap.add_argument('--camera', type=int, required=True)
    ap.add_argument('--at', type=int, default=60)
    ap.add_argument('--frames', type=int, default=300)
    ap.add_argument('--mode', choices=['memory', 'file', 'both'], default='both')
    ap.add_argument('--inputs')
    ap.add_argument('--full', action='store_true')
    ap.add_argument('--raw', action='store_true')
    ap.add_argument('--work', default='replay_measure_work')
    ap.add_argument('--timeout', type=int, default=900)
    args = ap.parse_args()
    os.makedirs(args.work, exist_ok=True)
    args.work = os.path.abspath(args.work)
    ok = True
    ctl_hash = os.path.join(args.work, 'control.hash')
    rc, out = play(args, 'control', script(args, [], ctl_hash))
    if rc != 0 or not os.path.exists(ctl_hash):
        print('control run failed (exit %d), see %s/control.out' % (rc, args.work))
        return 2
    control = load(ctl_hash)
    modes = ['memory', 'file'] if args.mode == 'both' else [args.mode]
    for mode in modes:
        h = os.path.join(args.work, mode + '.hash')
        if mode == 'memory':
            lines = ['restore_at %d' % args.at]
        else:
            f = os.path.join(args.work, 'world.json')
            lines = ['save_world ' + f, 'load_world ' + f]
        rc, out = play(args, mode, script(args, lines, h))
        if rc != 0 or not os.path.exists(h):
            print('%s run failed (exit %d), see %s/%s.out' % (mode, rc, args.work, mode))
            ok = False
            continue
        ok = compare(args, control, load(h), mode) and ok
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
