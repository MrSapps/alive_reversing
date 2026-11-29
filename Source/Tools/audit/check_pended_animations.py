#!/usr/bin/env python3
"""Every animation the game code asks for, against the files a conversion from scratch wrote.

usage: check_pended_animations.py <AE data dir> <AO data dir>
       check_pended_animations.py --convert <relive binary> <AE original game dir> <AO original game dir> <work dir>

The data dirs hold relive_data/<game>/animations (the converter's output). With --convert, the original game dirs are copied to <work dir>/ae and
<work dir>/ao WITHOUT any relive_data, the binary converts each (relive -convert, under a memory cap), and then the check runs on those.

What it checks: every AnimId that game code passes to PendAnimation / LoadAnimation / PendAnimationBy... (not the conversion code, the tools or the tests) has
a converted file, found by the name AnimRecName gives it (the table at the end of data_conversion/AnimConversionInfo.cpp), in any animation folder of either
game. An id that is only converted under a theme (falling items, lifts, doors...) must be asked for through its themed id, as the objects do: asking for
the id the original had finds no file, and the engine aborts when it loads the camera (found by a conversion from scratch: Factory::ExplosionSetAE asked
for AE_FallingRock_Falling after the converter had moved it under falling_items/Rock/FallingItem_Falling).
Exit status 1 if anything is missing; the lines say file:line, the id, the name looked for.
"""
import os, re, shutil, subprocess, sys

SRC = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))


def convert(binary, ae_orig, ao_orig, work):
    out = []
    for game, orig, flag in (('ae', ae_orig, []), ('ao', ao_orig, ['-AO'])):
        dst = os.path.join(work, game)
        shutil.rmtree(dst, ignore_errors=True)
        shutil.copytree(orig, dst, symlinks=True)
        shutil.rmtree(os.path.join(dst, 'relive_data'), ignore_errors=True)
        env = dict(os.environ, SDL_VIDEO_DRIVER='offscreen', SDL_AUDIO_DRIVER='dummy', ASAN_OPTIONS='detect_leaks=0')
        r = subprocess.run(['systemd-run', '--user', '--scope', '-q', '-p', 'MemoryMax=3G', '-p', 'MemorySwapMax=0', os.path.abspath(binary)] + flag + ['-convert'], cwd=dst, env=env,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if r.returncode != 0:
            sys.exit('conversion of %s failed (%d)' % (game, r.returncode))
        out.append(dst)
    return out


def names_table():
    text = open(os.path.join(SRC, 'relive_lib/data_conversion/AnimConversionInfo.cpp')).read()
    return dict(re.findall(r'\{AnimId::(\w+),\s*"(\w+)"\}', text))


def converted_names(data_dirs, games):
    found = set()
    for data, game in zip(data_dirs, games):
        root = os.path.join(data, 'relive_data', game, 'animations')
        for dirpath, _, files in os.walk(root):
            for f in files:
                if f.endswith('.json') and not f.endswith('.packed.json'):
                    found.add(f[:-5])
    return found


def asked_for():
    rx = re.compile(r'(?:PendAnimation\w*|LoadAnimation\w*)\(\s*(?:\w+::)?AnimId::(\w+)')
    result = []
    skip = ('data_conversion', 'Tools', 'tests')
    for dirpath, dirs, files in os.walk(SRC):
        dirs[:] = [d for d in dirs if d not in skip]
        for f in files:
            if f.endswith('.cpp'):
                p = os.path.join(dirpath, f)
                for n, line in enumerate(open(p, errors='replace'), 1):
                    if line.lstrip().startswith('//'):
                        continue
                    for m in rx.finditer(line):
                        result.append((os.path.relpath(p, SRC), n, m.group(1)))
    return result


def main():
    args = sys.argv[1:]
    if args and args[0] == '--convert':
        dirs = convert(*args[1:5])
    elif len(args) == 2:
        dirs = [os.path.abspath(a) for a in args]
    else:
        sys.exit(__doc__)
    names = names_table()
    have = converted_names(dirs, ('ae', 'ao'))
    missing = 0
    seen = set()
    for path, line, anim in asked_for():
        name = names.get(anim)
        if name is None:
            print('%s:%d %s has no name in the table' % (path, line, anim))
            missing += 1
        elif name not in have:
            if (path, anim) not in seen:
                print('%s:%d %s: no converted file named %s' % (path, line, anim, name))
                seen.add((path, anim))
            missing += 1
    print('%d requests checked against %d converted names, %d missing' % (len(asked_for()), len(have), missing))
    sys.exit(1 if missing else 0)


main()
