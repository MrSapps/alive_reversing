#!/usr/bin/env python3
"""Keeps the bot's new shape small and readable (Source/relive_lib/Bot; the plan: build-bot/research/clean_bot_plan.md).

New code (every file that Bot/shape_allow.tsv does not list as 'old') has hard limits:
  - a function of at most 60 lines, a file of at most 300 lines, a class of at most 12 data members;
  - no game check (IsAe, GameType), no profile check (SavesMudokons, mProfile, Ending::), no level id, no text compared;
  - an action file (a .cpp in a folder under Actions/) does not mention Bridge, and includes no other action's file.
  - in an action (Actions/*.cpp) `AbeCell() ==` or `!=` only with a // comment on the same line saying why it is no question of the walk (Walk::HasArrivedAt is that question);
  Bridge.* is the one file that exists only for the time the old tasks live beside the actions: it may compare text, nothing more.
Old files (listed there with kind 'old') have counts that may only fall, kept in Bot/shape_allow.tsv: lines of each function over
1,000 lines, game checks, profile checks, text compares, and the data members of class Bot.

Usage: shape_guard.py [--bot-dir DIR] [--allow FILE] [--lower | --init [--new FILE ...]]   (no option: check, exit 1 on a failure)
Standard library only.
"""
import os
import re
import sys

import gate_guard

MAX_FUNCTION, MAX_FILE, MAX_MEMBERS, BIG_FUNCTION = 60, 300, 12, 1000
GAME = re.compile(r'\bIsAe\(\)|\bmIsAe\b|\bGameType\b|\bNavInput::mIsAe\b|\.mIsAe\b')
PROFILE = re.compile(r'\bSavesMudokons\(\)|\bmProfile\b|\bEnding::e\w+')
LEVEL = re.compile(r'\b(?:EReliveLevelIds|LevelIds)::e\w+')
TEXT = re.compile(r'(?:==|!=)\s*"|"\s*(?:==|!=)|\.(?:find|rfind|compare)\(\s*"|\bstrcmp\(')
CELL = re.compile(r'\bAbeCell\(\)\s*(?:==|!=)')
CONTROL = re.compile(r'^\s*(?:if|for|while|switch|catch|else|do|try)\b')
SCOPE = re.compile(r'\b(?:class|struct|enum|union|namespace)\b')
MEMBER = re.compile(r'^\s*(?:[\w:<>,*&\s]+?)\s+m[A-Z]\w*(?:\[[^\]]*\])?\s*(?:=[^;]*|\{[^;]*\})?;', re.M)


def is_new(rel, old_files):
    """New code is every file that the allow list does not name as old: a new file is strict from its first line."""
    return rel not in old_files


def is_action_file(rel):
    return rel.startswith('Actions/') and rel.count('/') >= 2 and rel.endswith('.cpp')


def functions(nostr):
    """[(name, first line, last line)] of every function body, found by braces: a body opens where the text since the last ; { }
    is a call-like header that is not a control statement or a scope; nothing inside a function body is looked at."""
    out, depth_stack, i, n = [], [], 0, len(nostr)
    line, last_end = 1, 0
    while i < n:
        c = nostr[i]
        if c == '\n':
            line += 1
        elif c in ';}':
            last_end = i + 1
            if c == '}' and depth_stack:
                depth_stack.pop()
        elif c == '{':
            header = nostr[last_end:i]
            h = ' '.join(header.split())
            is_fn = ')' in h and '(' in h and not SCOPE.search(h) and not CONTROL.match(h) and (h.rstrip().endswith(')') or re.search(r'\)\s*(?:\s*(?:const|override|final|noexcept|->[^;{]*|:[^;{]*))*$', h))
            if is_fn:
                start, depth, j, ln = line, 1, i + 1, line
                while j < n and depth:
                    ch = nostr[j]
                    depth += (ch == '{') - (ch == '}')
                    ln += (ch == '\n')
                    j += 1
                name = re.findall(r'([~\w:]+)\s*\(', h)
                out.append((name[0] if name else '?', start, ln))
                i, line, last_end = j, ln, j
                continue
            depth_stack.append(c)
            last_end = i + 1
        i += 1
    return out


def class_members(nostr):
    """{class name: data member count} for the class and struct bodies of a text"""
    out = {}
    for m in re.finditer(r'\b(?:class|struct)\s+(\w+)[^;{]*\{', nostr):
        depth, j = 1, m.end()
        while j < len(nostr) and depth:
            depth += (nostr[j] == '{') - (nostr[j] == '}')
            j += 1
        body = nostr[m.end():j - 1]
        flat = body
        while True:  # (function bodies and initialisers out, the inner ones first: only what the class holds itself)
            inner = re.sub(r'\{[^{}]*\}', ' ', flat)
            if inner == flat:
                break
            flat = inner
        out[m.group(1)] = len(MEMBER.findall(flat + ';'))
    return out


def read(path):
    with open(path, encoding='utf-8', errors='replace') as fh:
        return fh.read()


def files(bot_dir):
    for root, _, names in os.walk(bot_dir):
        for f in sorted(names):
            if f.endswith('.cpp') or f.endswith('.hpp'):
                yield os.path.relpath(os.path.join(root, f), bot_dir).replace(os.sep, '/')


def check_new(rel, text, nostr, failures):
    if text.count('\n') + 1 > MAX_FILE:
        failures.append('%s: %d lines, a file has at most %d' % (rel, text.count('\n') + 1, MAX_FILE))
    for name, a, b in functions(nostr):
        if b - a + 1 > MAX_FUNCTION:
            failures.append('%s:%d: %s has %d lines, a function has at most %d' % (rel, a, name, b - a + 1, MAX_FUNCTION))
    for cls, count in class_members(nostr).items():
        if count > MAX_MEMBERS:
            failures.append('%s: class %s has %d data members, at most %d' % (rel, cls, count, MAX_MEMBERS))
    for what, pattern in (('a game check', GAME), ('a profile check', PROFILE), ('a level id', LEVEL)):
        for m in pattern.finditer(nostr):
            failures.append('%s:%d: %s (%s) in new code' % (rel, nostr.count('\n', 0, m.start()) + 1, what, m.group(0)))
    if not rel.startswith('Actions/Bridge'):
        for m in TEXT.finditer(text):
            failures.append('%s:%d: text compared in new code' % (rel, text.count('\n', 0, m.start()) + 1))
    if is_action_file(rel):
        for m in re.finditer(r'\bBridge\b|#include\s+"[^"]*(?:Use|Items|Mudokons|Sligs|Slogs|Scrabs|Paramites|Fleeches)/[^"]*"', text):
            failures.append('%s:%d: an action file mentions %s' % (rel, text.count('\n', 0, m.start()) + 1, m.group(0)))
    check_cell_questions(rel, text, failures)


def check_cell_questions(rel, text, failures):
    if not (rel.startswith('Actions/') and rel.endswith('.cpp')):
        return
    for number, line in enumerate(text.split('\n'), 1):
        if CELL.search(line) and '//' not in line:
            failures.append('%s:%d: AbeCell() compared in an action with no comment saying why it is no question of the walk (Walk::HasArrivedAt)' % (rel, number))


def counts_old(rel, text, nostr):
    c = {}
    for kind, pattern, src in (('game', GAME, nostr), ('profile', PROFILE, nostr), ('text', TEXT, text)):
        k = len(pattern.findall(src))
        if k:
            c[(kind, rel, '-')] = k
    for name, a, b in functions(nostr):
        if b - a + 1 > BIG_FUNCTION:
            c[('lines', rel, name)] = b - a + 1
    if rel == 'Bot.hpp':
        c[('members', rel, 'Bot')] = class_members(nostr).get('Bot', 0)
    return c


def scan(bot_dir, old_files=frozenset()):
    failures, counts = [], {}
    for rel in files(bot_dir):
        text = read(os.path.join(bot_dir, rel))
        _, nostr = gate_guard.strip(text)
        if is_new(rel, old_files):
            check_new(rel, text, nostr, failures)
        else:
            counts.update(counts_old(rel, text, nostr))
    return failures, counts


def read_allow(path):
    allow = {}
    if os.path.exists(path):
        for raw in read(path).splitlines():
            if raw.strip() and not raw.startswith('#'):
                p = raw.split('\t')
                allow[(p[0], p[1], p[2])] = int(p[3])
    return allow


def write_allow(path, counts):
    with open(path, 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('# Written by Source/Tools/bot_runs/shape_guard.py (--init, --lower). It can only shrink: see the script.\n')
        fh.write('# kind (old, game, profile, text, lines, members)\tfile\tfunction\tcount\n')
        for k in sorted(counts):
            fh.write('\t'.join(list(k) + [str(counts[k])]) + '\n')


def main(argv):
    here = os.path.dirname(os.path.abspath(__file__))
    bot_dir = os.path.join(here, '..', '..', 'relive_lib', 'Bot')
    allow_path = None
    mode = 'check'
    args = list(argv[1:])
    new_files = set()
    while args:
        a = args.pop(0)
        if a == '--bot-dir':
            bot_dir = args.pop(0)
        elif a == '--allow':
            allow_path = args.pop(0)
        elif a == '--new':
            new_files.add(args.pop(0))
        elif a in ('--lower', '--init'):
            mode = a
    allow_path = allow_path or os.path.join(bot_dir, 'shape_allow.tsv')
    allow = read_allow(allow_path)
    old_files = {k[1] for k in allow if k[0] == 'old'}
    if mode == '--init':
        # every file there is now is old (its counts may only fall), except the ones named with --new
        old_files = {f for f in files(bot_dir) if f not in new_files}
    failures, counts = scan(bot_dir, old_files)
    for f in old_files:
        counts[('old', f, '-')] = 0
    if mode == '--init':
        write_allow(allow_path, counts)
        print('wrote %d counts' % len(counts))
        return 0
    if mode == '--lower':
        write_allow(allow_path, {k: min(v, allow[k]) for k, v in counts.items() if k in allow})
        return 0
    for k, v in sorted(counts.items()):
        if v > allow.get(k, 0):
            failures.append('%s %s %s: %d, at most %d allowed (the count may only fall)' % (k[0], k[1], k[2], v, allow.get(k, 0)))
    for k, v in sorted(allow.items()):
        if k not in counts or counts[k] < v:
            failures.append('%s %s %s: allowed %d but it is %d now: lower the list (shape_guard.py --lower)' % (k[0], k[1], k[2], v, counts.get(k, 0)))
    for f in failures:
        print(f)
    print('shape_guard: %d failures' % len(failures))
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
