#!/usr/bin/env python3
"""Stops new location gates from entering the bot (Source/relive_lib/Bot).

A gate is a rule that works only on a named level, path, object id or coordinate. The script counts them per
function and kind and compares with Source/relive_lib/Bot/gate_allow.tsv (file, function, kind, count).
It fails when a count is higher than listed, when a function that is not listed has one, and when a listed count
is higher than the real one (the list may only shrink: lower it in the same commit, `gate_guard.py --lower`).

Usage: gate_guard.py [--bot-dir DIR] [--allow FILE] [--show] [--lower | --init]
  (no option)  check; exit 1 on a failure
  --show       print every gate found, with its line
  --lower      rewrite the list: lowers counts and drops entries that no longer hold gates; never raises or adds
  --init       write the list from scratch from the current code (once, or after a deliberate merge)
Standard library only.
"""
import bisect
import os
import re
import sys

KINDS = ['level', 'flag', 'path', 'id', 'coord']

KIND_NAME = {
    'level': 'level enum',
    'flag': 'level flag or place-named identifier',
    'path': 'path number',
    'id': 'object id or switch number',
    'coord': 'world coordinate',
}

KIND_ADVICE = {
    'level': 'State the game fact that makes the rule needed (what is on the screen, what the object does) and test that, not the level.',
    'flag': 'Test the fact the flag stands for (a Slig on the screen, a lever in reach), not the place; a helper named for a place is the same gate.',
    'path': 'A path number says where, not why: find what the path holds that the rule needs, and ask the world view for that.',
    'id': 'An id names one object in one level: ask for the objects by what they are and what they do (kind, state, switch they work).',
    'coord': 'Read the position from the object or the map; if it is a distance, name it and derive it (speed, width, frames), do not copy a spot.',
}

PLACE = (r'(?:[Bb]rewery|[Bb]arrack|[Ff]eeco|[Zz]ulag|[Bb]onewerkz|[Nn]ecrum|[Mm]udomo|[Mm]udanchee|[Vv]ault|[Ss]ecret\d|[Ll]obby)')

# Kinds matched on text with the contents of string literals kept (`id` looks into strings), then on text with them blanked.
PATTERNS = [
    ('level', False, re.compile(r'\b(?:EReliveLevelIds|LevelIds)::e(?!Menu\b|None\b|Credits\b)\w+')),
    # a member or local named for a place, a k constant named for one, or a helper such as Zulag()
    ('flag', False, re.compile(r'\b[mk]?' + PLACE + r'\w*|\bk(?:Pens|Brew(?!\b))\w*')),
    ('path', False, re.compile(r'(?:\bmPath|\bdestPath|\bkey\.second|\bPath\(\)|\bpathId|\bmPathId)\s*(?:(?:==|!=)\s*\d+|(?:<=|>=|<|>)\s*(?!0\b)\d+)\b'
                               r'|\b\d+\s*(?:==|!=)\s*(?:mPath|destPath|key\.second|Path\(\))')),
    ('id', False, re.compile(r'\b(?:mId|mSpawner|mLever|mSwitch|mTarget|mMud|mPortal|mSlig|mOrb|mDoor|mSwitchId|mTlvId|id|sw)\s*(?:==|!=)\s*\d{2,}\b'
                             r'|\bSwitch\(\s*(?!(?:255|256|1000|800000)\b)\d{2,}\b|\bFind\(\s*\d{3,}\s*\)|\bMud\(\s*(?!1000000\b)\d{3,}\s*\)')),
    ('id', True, re.compile(r'(?:\bfind|\brfind|==|!=)\s*\(?\s*"[^"\n]*#\d+')),
    # a position compared with a literal: mX >= 1975, 600 <= y, std::abs(c.mY - 340) > 5; not a distance between two things
    ('coord', False, re.compile(r'\bm(?:X|Y|X1|X2|Y1|Y2)\s*(?:==|!=|<=|>=|<|>)\s*-?\d{3,}\b'
                                r'|\b\d{3,}\s*(?:<=|>=|<|>)\s*[\w.>()-]*\bm[XY]\b'
                                r'|\babs\(\s*[\w.>()\[\]-]*\b(?:m[XY]\d?|[xy])\s*-\s*\d{3,}\s*\)'
                                r'|\bCentreX\(\)\s*(?:<=|>=|<|>)\s*\d{3,}'
                                r'|\b[xy]\s*(?:<=|>=|<|>)\s*-?\d{3,}\b'
                                r'|\{\s*-?\d{3,4}\s*,\s*-?\d{3,4}\b')),
]


LITERAL = re.compile(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
PREPROCESSOR = re.compile(r'^[ \t]*#(?:[^\n]*\\\n)*[^\n]*', re.M)


def blank(m):
    return re.sub(r'[^\n]', ' ', m.group(0))


def strip(text):
    """Returns (code, nostr): the text with comments blanked, and the same with string and char literals emptied.
    Both keep every newline and every offset."""
    def comment_only(m):
        t = m.group(0)
        return blank(m) if t.startswith('/') else t

    def literal_body(m):
        t = m.group(0)
        if t.startswith('/'):
            return blank(m)
        return t[0] + re.sub(r'[^\n]', ' ', t[1:-1]) + t[-1]
    return LITERAL.sub(comment_only, text), LITERAL.sub(literal_body, text)


FUNC_NAME = re.compile(r'([\w:~]+)\s*\(')
SCOPE = re.compile(r'\b(namespace|struct|class|union|enum)\b(?:\s+class)?\s+(\w+)')
VAR_NAME = re.compile(r'(\w+)\s*(?:\[[^\]]*\]\s*)*=\s*(?:\[.*)?$', re.S)
CONTROL = re.compile(r'^\s*(?:\}\s*)?(?:if|else|for|while|switch|do|try|catch|return)\b')
DELIMS = re.compile(r'[{};]')


def functions(nostr):
    """Returns a sorted list of (offset, name): from this offset on, code belongs to the named function."""
    flat = PREPROCESSOR.sub(blank, nostr)
    marks = [(0, '(file scope)')]
    stack = []  # (name, is_function)
    cur = '(file scope)'
    last = 0
    for m in DELIMS.finditer(flat):
        c = m.group(0)
        i = m.start()
        if c == '{':
            h = re.sub(r'\s+', ' ', flat[last:i]).strip()
            in_func = bool(stack) and stack[-1][1]
            name, is_func = cur, in_func
            if not in_func:
                outer = stack[-1][0] if stack else ''
                sm = SCOPE.search(h)
                if sm and '(' not in h[:sm.start()] and ('(' not in h or sm.group(1) in ('struct', 'class')):
                    name = (outer + '::' if outer and outer != '(file scope)' else '') + sm.group(2)
                    is_func = False
                elif '(' in h and not CONTROL.match(h):
                    pre = h[:h.find('(')]
                    eq = VAR_NAME.search(pre) if '[' in pre else None
                    fm = FUNC_NAME.search(h)
                    if eq:
                        name = eq.group(1)
                    elif fm:
                        name = fm.group(1)
                        if '::' not in name and outer and outer != '(file scope)':
                            name = outer + '::' + name
                    is_func = True
                elif '=' in h:
                    vm = VAR_NAME.search(h)
                    name = vm.group(1) if vm else cur
                    is_func = True
                else:
                    name = outer or '(file scope)'
            stack.append((name, is_func))
        elif c == '}':
            if stack:
                stack.pop()
            name = stack[-1][0] if stack else '(file scope)'
        if c != ';' and name != cur:
            marks.append((i, name))
            cur = name
        last = m.end()
    return marks


DECLARATION = re.compile(r'^(?:(?:static|extern|inline|constexpr)\s+)*[\w:<>,*&\s]+?\(.*\)\s*(?:const\s*)?(?:noexcept\s*)?;$', re.S)


def in_declaration(nostr, pos):
    """True when pos lies in a function declaration at file scope (`static bool Zulag(const X& x);`): a statement that starts in
    column 0, ends with ';' and holds no '=' (a variable) and no call-only text. A declaration says a function exists, it decides nothing."""
    a = max(nostr.rfind(';', 0, pos), nostr.rfind('{', 0, pos), nostr.rfind('}', 0, pos)) + 1
    b = nostr.find(';', pos)
    if b < 0:
        return False
    stmt = nostr[a:b + 1]
    lines = [l for l in stmt.split('\n') if l.strip()]
    if not lines or lines[0][0] in ' \t' or '=' in stmt or 'return' in stmt:
        return False
    return bool(DECLARATION.match(stmt.strip()))


class Hit:
    def __init__(self, file, line, fn, kind, text):
        self.file, self.line, self.fn, self.kind, self.text = file, line, fn, kind, text


DIFFERENCE = re.compile(r'[-+*/](?!>)\s*[\w.>\[\]()-]*$')


VALUE_LIST = re.compile(r'(?<!:):\s*$|\w*(?:Speed|Frame|Width)\w*(?:\[[^\]]*\])*\s*=\s*$')


def scan_text(name, text):
    code, nostr = strip(text)
    marks = functions(nostr)
    offs = [m[0] for m in marks]
    starts = [0]
    for m in re.finditer('\n', text):
        starts.append(m.end())
    lines = text.split('\n')
    hits = []
    seen = set()
    for kind, in_strings, rx in PATTERNS:
        for m in rx.finditer(code if in_strings else nostr):
            if (kind, m.start()) in seen:
                continue
            if kind == 'coord' and m.group(0).startswith('{') and VALUE_LIST.search(nostr[max(0, m.start() - 60):m.start()]):
                continue  # values to try in a range-for, or a table of speeds, frames or widths
            if kind == 'coord' and not m.group(0).startswith('{') and DIFFERENCE.search(nostr[max(0, m.start() - 80):m.start()]):
                continue  # a distance between two things (a.mY - b.mY <= 150), not a place
            if in_declaration(nostr, m.start()):
                continue
            seen.add((kind, m.start()))
            ln = bisect.bisect_right(starts, m.start())
            fn = marks[bisect.bisect_right(offs, m.start()) - 1][1]
            hits.append(Hit(name, ln, fn, kind, lines[ln - 1].strip()[:110]))
    hits.sort(key=lambda h: (h.line, h.kind))
    return hits


def scan_dir(bot_dir):
    hits = []
    for root, dirs, files in sorted(os.walk(bot_dir)):
        dirs.sort()
        for f in sorted(files):
            if f.endswith('.cpp') or f.endswith('.hpp'):
                name = os.path.relpath(os.path.join(root, f), bot_dir).replace(os.sep, '/')
                with open(os.path.join(root, f), encoding='utf-8', errors='replace') as fh:
                    hits += scan_text(name, fh.read())
    return hits


def counts_of(hits):
    c = {}
    for h in hits:
        k = (h.file, h.fn, h.kind)
        c[k] = c.get(k, 0) + 1
    return c


def read_allow(path):
    allow = {}
    notes = {}
    if not os.path.exists(path):
        return allow, notes
    with open(path, encoding='utf-8') as fh:
        for raw in fh:
            if not raw.strip() or raw.startswith('#'):
                continue
            p = raw.rstrip('\n').split('\t')
            allow[(p[0], p[1], p[2])] = int(p[3])
            if len(p) > 4:
                notes[(p[0], p[1], p[2])] = p[4]
    return allow, notes


def write_allow(path, counts, notes):
    with open(path, 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('# Written by Source/Tools/bot_runs/gate_guard.py (--init, --lower). It can only shrink: see the script.\n')
        fh.write('# file\tfunction\tkind (level, flag, path, id, coord)\tcount\tnote (optional: why a gate stays for good)\n')
        for k in sorted(counts):
            row = list(k) + [str(counts[k])]
            if k in notes:
                row.append(notes[k])
            fh.write('\t'.join(row) + '\n')


def check(hits, allow, bot_label='Bot'):
    """Returns a list of message strings; empty when the code and the list agree."""
    msgs = []
    counts = counts_of(hits)
    by_key = {}
    for h in hits:
        by_key.setdefault((h.file, h.fn, h.kind), []).append(h)
    for k in sorted(counts):
        have, listed = counts[k], allow.get(k, 0)
        if have > listed:
            what = 'new function with' if listed == 0 else 'more'
            msgs.append('%s/%s, %s: %s %s gate(s), %d now, %d allowed.' % (bot_label, k[0], k[1], what, KIND_NAME[k[2]], have, listed))
            for h in by_key[k]:
                msgs.append('    %s/%s:%d  %s' % (bot_label, h.file, h.line, h.text))
            msgs.append('    Instead: ' + KIND_ADVICE[k[2]])
    for k in sorted(allow):
        have = counts.get(k, 0)
        if have < allow[k]:
            msgs.append('stale entry: %s, %s, %s is listed %d, now %d. The list can only shrink: run `python3 Source/Tools/bot_runs/gate_guard.py --lower` and commit '
                        'gate_allow.tsv with this change.' % (k[0], k[1], k[2], allow[k], have))
    return msgs


def main(argv):
    here = os.path.dirname(os.path.abspath(__file__))
    bot_dir = os.path.normpath(os.path.join(here, '..', '..', 'relive_lib', 'Bot'))
    allow_path = None
    mode = 'check'
    i = 1
    while i < len(argv):
        a = argv[i]
        if a == '--bot-dir':
            i += 1
            bot_dir = argv[i]
        elif a == '--allow':
            i += 1
            allow_path = argv[i]
        elif a in ('--show', '--lower', '--init'):
            mode = a[2:]
        else:
            print(__doc__)
            return 2
        i += 1
    allow_path = allow_path or os.path.join(bot_dir, 'gate_allow.tsv')
    hits = scan_dir(bot_dir)
    counts = counts_of(hits)
    allow, notes = read_allow(allow_path)
    if mode == 'show':
        for h in hits:
            print('%s:%d\t%s\t%s\t%s' % (h.file, h.line, h.fn, h.kind, h.text))
        return 0
    if mode == 'init':
        write_allow(allow_path, counts, notes)
        print('wrote %d entries, %d gates' % (len(counts), sum(counts.values())))
        return 0
    if mode == 'lower':
        new = {}
        for k, v in allow.items():
            if counts.get(k, 0) > 0:
                new[k] = min(v, counts[k])
        write_allow(allow_path, new, notes)
        raised = [k for k in counts if counts[k] > allow.get(k, 0)]
        print('lowered: %d gates listed (was %d)' % (sum(new.values()), sum(allow.values())))
        if raised:
            print('not listed, still a failure: %d function/kind pairs' % len(raised))
        return 0
    msgs = check(hits, allow)
    if msgs:
        print('Bot gate guard: location gates are not allowed to grow.')
        print('\n'.join(msgs))
        return 1
    print('Bot gate guard ok: %s' % ', '.join('%s %d' % (k, sum(v for kk, v in counts.items() if kk[2] == k)) for k in KINDS))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
