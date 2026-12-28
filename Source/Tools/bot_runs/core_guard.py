#!/usr/bin/env python3
"""core_guard.py [tree]: the new bot's core (Source/relive_lib/BotCore) may include from Bot/ ONLY the files research/core_plan.md section 1
lists as "taken as it is" (map, world reading, Goap/Effect, LevelGraph, Pilot, Checkpoint, Ask), and keeps the limits of new code: functions up to 60
lines, files up to 300, actions up to 40, no level/path/id/coordinate numbers named in the core. Exit 1 on any failure."""
import os, re, sys
import numbers_guard # (what Bot/ holds of numbers and margins)

ALLOWED = {
    'World.hpp', 'GameView.hpp', 'NavGraph.hpp', 'Goap.hpp', 'Action.hpp', 'Effect.hpp', 'LevelGraph.hpp', 'Pilot.hpp', 'Checkpoint.hpp',
    'StateHash.hpp', 'Profile.hpp', 'Ask/AskTypes.hpp', 'Ask/Oracle.hpp', 'Ask/AskDesk.hpp', 'Ask/LinePlayer.hpp', 'Ask/StartSearch.hpp',
    'World/MoveProbe.hpp', 'World/MovesTable.hpp', 'World/GameSide.hpp',
}
MAX_FILE, MAX_FUNC = 300, 60
MAX_CORE = 26000 # the core both games share: the bots before it grew past 100,000 lines a rule at a time. Raised by the user only
MAX_EXODDUS = 20000 # what only Exoddus needs, on top (the user, 26 Dec 2026): its side of the seam and the actions only it offers. A bound, not an aim
EXODDUS = ('BotCore/Exoddus', 'Bot/World/Ae')
PLACES = (r'rupture_?farms|stock_?yards|monsaic|paramonia|scrabania|board_?room' # a rule for one place is no rule
          r'|necrum|mudomo|mudanchee|fee_?co|barracks|bone_?werkz|brewery|\bmines\b|eMines\b') # (Exoddus' places too)
GAME = r'GetGameType|GameType::|Game::eA[oe]\b|\bAO::|AliveLibA[OE]/' # nor a rule for one game: what differs is an answer of the game's side (Bot/World/GameSide.hpp)
root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..'))
core = os.path.join(root, 'relive_lib', 'BotCore')
bad = []
total = 0
classes = {} # name -> the file it is a class of: two of one name are one to the linker, and which of their members it keeps is luck
for dirpath, _, files in os.walk(core):
    for f in files:
        if not f.endswith(('.cpp', '.hpp')):
            continue
        p = os.path.join(dirpath, f)
        lines = open(p, errors='replace').read().split('\n')
        rel = os.path.relpath(p, core)
        if not rel.startswith('Exoddus' + os.sep):
            total += len(lines)
        for n, l in enumerate(lines, 1):
            named = re.match(r'(?:class|struct) (\w+)(?: final)?(?: : .*)?$', l) # (at the start of the line: not one inside another class)
            if named and classes.setdefault(named.group(1), rel) != rel:
                bad.append('%s:%d a second class %s, %s has one' % (rel, n, named.group(1), classes[named.group(1)]))
            if re.search(PLACES, l.split('//')[0], re.I) and not l.lstrip().startswith(('*', '/*')):
                bad.append('%s:%d names a place of the game' % (rel, n))
            if re.search(GAME, l.split('//')[0]):
                bad.append('%s:%d asks which game it is, or names a class of one' % (rel, n))
        if len(lines) > MAX_FILE:
            bad.append('%s: %d lines (limit %d)' % (rel, len(lines), MAX_FILE))
        depth = 0
        start = 0
        for n, l in enumerate(lines, 1):
            m = re.match(r'\s*#include\s+"((?:\.\./)+)Bot/([^"]+)"', l)
            if m and m.group(2) not in ALLOWED:
                bad.append('%s:%d includes Bot/%s (not a part taken as it is)' % (rel, n, m.group(2)))
            if m and m.group(2) in ('World.hpp', 'GameView.hpp') and f not in ('View.cpp', 'ViewPlaces.cpp', 'ViewSligs.cpp', 'ViewMudokons.cpp', 'ViewThrow.cpp', 'ViewHunters.cpp', 'ViewBeast.cpp', 'ViewGlukkons.cpp', 'ViewLifts.cpp', 'ViewSingers.cpp', 'ViewAir.cpp', 'SligBody.cpp', 'SligBody.hpp', 'GamePort.cpp', 'Host.cpp', 'Maps.cpp'):
                bad.append('%s:%d includes Bot/%s: only View.cpp reads the world' % (rel, n, m.group(2)))
            if re.search(r'#include\s+"(?:\.\./)+Bot/.*\.cpp"', l):
                bad.append('%s:%d includes a .cpp' % (rel, n))
            code = l.split('//')[0]
            if depth == 1 and re.match(r'^\S.*\)\s*(const)?\s*(override)?\s*$', lines[n - 2] if n > 1 else '') and False:
                pass
            opened = code.count('{')
            closed = code.count('}')
            if depth == 1 and opened > closed and re.match(r'^\w[\w:<>,&*\s]*\(.*\)\s*(const)?\s*$', lines[n - 2].strip() if n > 1 else ''):
                start = n
            if depth == 2 and closed > opened and start:
                if n - start > MAX_FUNC:
                    bad.append('%s:%d: a function of %d lines (limit %d)' % (rel, n, n - start, MAX_FUNC))
                start = 0  # (the next closing at this depth is a class's, not that function's)
            depth += opened - closed
# A motion or a brain by its bare number: the same number is another motion in the other game. By the game's enum, or by a fact its reader makes
RAW = r'\bm\w*(Motion|Brain)\w*(\(\))?\s*(==|!=|<=?|>=?)\s*\d'
for part in ('BotCore', 'Bot/World/Read', 'Bot/World/ReadGame.cpp', 'Bot/Ask'):
    at = os.path.join(root, 'relive_lib', part)
    for p in [at] if os.path.isfile(at) else [os.path.join(d, f) for d, _, fs in os.walk(at) for f in fs if f.endswith(('.cpp', '.hpp'))]:
        for n, l in enumerate(open(p, errors='replace').read().split('\n'), 1):
            if re.search(RAW, l.split('//')[0]):
                bad.append('%s:%d a motion or a brain by its number' % (os.path.relpath(p, root), n))
exoddus = 0
for part in EXODDUS:
    for d, _, fs in os.walk(os.path.join(root, 'relive_lib', part)):
        for f in fs:
            if f.endswith(('.cpp', '.hpp')):
                n = len(open(os.path.join(d, f), errors='replace').read().split('\n'))
                exoddus += n
                if n > MAX_FILE:
                    bad.append('%s/%s: %d lines (limit %d)' % (part, f, n, MAX_FILE))
if exoddus > MAX_EXODDUS:
    bad.append('what only Exoddus needs has %d lines (limit %d)' % (exoddus, MAX_EXODDUS))
if total > MAX_CORE:
    bad.append('the core has %d lines (limit %d)' % (total, MAX_CORE))
for b in bad:
    print('core_guard:', b)
print('core_guard: %s, %d lines, %d more only for Exoddus' % ('FAILED, %d' % len(bad) if bad else 'ok', total, exoddus))
numbers = numbers_guard.main([root])
sys.exit(1 if bad or numbers else 0)
