#!/usr/bin/env python3
"""core_guard.py [tree]: the bot's sources lie where the layout has them (bot_layout.py). The core (all of Source/relive_lib/Bot but what old_code.txt lists) may include of the old
code ONLY what ALLOWED names (map, world reading, Goap, Pilot, Checkpoint, Ask), and keeps the limits of new code: functions up to 60
lines, files up to 300, actions up to 40, no level/path/id/coordinate numbers named in the core. Exit 1 on any failure."""
import os, re, sys
import numbers_guard # (what the old code holds of numbers and margins)
from bot_layout import Layout

ALLOWED = {
    'World/World.hpp', 'World/GameView.hpp', 'World/NavGraph.hpp', 'World/AbeState.hpp', 'World/MoveProbe.hpp', 'World/MovesTable.hpp', 'World/GameSide.hpp', 'Planner/Goap.hpp',
    'Planner/StepKinds.hpp', 'Planner/Profile.hpp', 'Moves/Pilot.hpp', 'Ask/Checkpoint.hpp', 'Ask/AskTypes.hpp', 'Ask/Oracle.hpp', 'Ask/AskDesk.hpp', 'Ask/LinePlayer.hpp',
    'Ask/StartSearch.hpp',
}
MAX_FILE, MAX_FUNC = 300, 60
MAX_CORE = 26000 # the core both games share: the bots before it grew past 100,000 lines a rule at a time. Raised by the user only
MAX_EXODDUS = 20000 # what only Exoddus needs, on top (the user, 26 Dec 2026): its side of the seam and the actions only it offers. A bound, not an aim
PLACES = (r'rupture_?farms|stock_?yards|monsaic|paramonia|scrabania|board_?room' # a rule for one place is no rule
          r'|necrum|mudomo|mudanchee|fee_?co|barracks|bone_?werkz|brewery|\bmines\b|eMines\b') # (Exoddus' places too)
GAME = r'GetGameType|GameType::|Game::eA[oe]\b|\bAO::|AliveLibA[OE]/' # nor a rule for one game: what differs is an answer of the game's side (Bot/World/GameSide.hpp)
root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..', '..'))
layout = Layout(root)
bad = layout.faults()
total = 0
classes = {} # name -> the file it is a class of: two of one name are one to the linker, and which of their members it keeps is luck
for rel in layout.core:
    f = os.path.basename(rel)
    lines = open(os.path.join(layout.lib, rel), errors='replace').read().split('\n')
    if rel not in layout.exoddus:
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
        m = re.match(r'\s*#include\s+"([^"]+)"', l)
        what = os.path.normpath(os.path.join(os.path.dirname(rel), m.group(1))).replace(os.sep, '/') if m else ''
        taken = what[len('Bot/'):] if what in layout.old else ''
        if taken and taken not in ALLOWED:
            bad.append('%s:%d includes %s (of the old code, not a part taken as it is)' % (rel, n, taken))
        if taken in ('World/World.hpp', 'World/GameView.hpp') and f not in ('WorldView.cpp', 'WorldViewPlaces.cpp', 'WorldViewSligs.cpp', 'WorldViewMudokons.cpp', 'WorldViewThrow.cpp', 'WorldViewHunters.cpp', 'WorldViewBeast.cpp', 'WorldViewGlukkons.cpp', 'WorldViewLifts.cpp', 'WorldViewSingers.cpp', 'WorldViewAir.cpp', 'WorldViewNaked.cpp', 'SligBody.cpp', 'SligBody.hpp', 'GamePort.cpp', 'Host.cpp', 'Maps.cpp'):
            bad.append('%s:%d includes %s: only WorldView.cpp reads the world' % (rel, n, taken))
        if what.startswith('Bot/') and what.endswith('.cpp'):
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
for p in [os.path.join(layout.lib, f) for f in layout.core + [o for o in layout.of_old if o.startswith(('Bot/World/Read', 'Bot/Ask/'))]]:
    for n, l in enumerate(open(p, errors='replace').read().split('\n'), 1):
        if re.search(RAW, l.split('//')[0]):
            bad.append('%s:%d a motion or a brain by its number' % (os.path.relpath(p, root), n))
exoddus = 0
for f in sorted(layout.exoddus):
    n = len(open(os.path.join(layout.lib, f), errors='replace').read().split('\n')) if os.path.isfile(os.path.join(layout.lib, f)) else 0
    exoddus += n
    if n > MAX_FILE:
        bad.append('%s: %d lines (limit %d)' % (f, n, MAX_FILE))
if exoddus > MAX_EXODDUS:
    bad.append('what only Exoddus needs has %d lines (limit %d)' % (exoddus, MAX_EXODDUS))
if total > MAX_CORE:
    bad.append('the core has %d lines (limit %d)' % (total, MAX_CORE))
for b in bad:
    print('core_guard:', b)
print('core_guard: %s, %d lines, %d more only for Exoddus' % ('FAILED, %d' % len(bad) if bad else 'ok', total, exoddus))
numbers = numbers_guard.main([root])
sys.exit(1 if bad or numbers else 0)
