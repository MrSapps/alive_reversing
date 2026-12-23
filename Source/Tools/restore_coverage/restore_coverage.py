#!/usr/bin/env python3
"""restore_coverage.py <Source dir> [out file]

For every game object class with a save state (a VGetSaveState / GetSaveState of its own), both games: which members does play WRITE, and where do they
show up. StateHash = a few generic fields (position, velocity, health, motions, animation frame ...) + the bytes of the object's save state, so a member
that is in neither is invisible to every save/restore sweep. Three lists per class:
  NEITHER          written in play, not in the save state, not a generic hashed field   (the dangerous ones: neither saved nor noticed)
  HASHED_NOT_SAVED a generic hashed field the save state doesn't carry                  (the restore must set it some other way)
  SAVED_NOT_WRITTEN is not listed: a member that is saved but never written in play is a constant.
Members of pure drawing or resources (polys, animations, palettes, shadows, sound handles) are named with the reason and left out of NEITHER.
It is a text scan (names, not the compiler): a member saved through a helper whose body isn't the class's VGetSaveState shows up as NEITHER and must be
looked at; every row says where the write is, to read it quickly.
"""
import os, re, sys, collections

GENERIC = {  # StateHash.cpp HashObject: what it hashes of an object without its save state
    'mXPos', 'mYPos', 'mVelX', 'mVelY', 'mCurrentPath', 'mCurrentLevel', 'mSpriteScale', 'mHealth', 'BaseAliveGameObjectLastLineYPos',
    'mCurrentMotion', 'mPreviousMotion', 'mNextMotion', 'mGameObjectFlags', 'mUpdateDelay',
}
DRAWING_TYPES = re.compile(r'\b(Poly_\w+|Prim_\w+|Animation\w*|AnimResource|PalResource|Pal\w*|Shadow|OrderingTable|ResourceManager|TextureCache|Layer|Camera\w*|Font\w*|PSX_RECT|SfxPlayer|SoundEntry|CaptureTime)\b')
DRAWING_NAMES = re.compile(r'(Poly|Anim|Pal|Shadow|Font|Sound|Sfx|Channel|Texture|Prim|Gradient|Light|Flicker|RGB|Colour|Color|Glow|Frame)', re.I)
WRITE = r'(?:\s*\[[^\]]*\])*(?:\s*(?:\.|->)\s*\w+(?:\s*\[[^\]]*\])*)*\s*(?:=(?!=)|\+=|-=|\*=|/=|\|=|&=|\^=|<<=|>>=|\+\+|--)'
SKIP_FUNCS = re.compile(r'^(~?\w+::~?\w+$)')  # replaced below per class

def read(p):
    try:
        return open(p, errors='replace').read()
    except OSError:
        return ''

def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group(0)), s, flags=re.S)
    return re.sub(r'//[^\n]*', '', s)

def match_brace(s, i):
    d = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == '{':
            d += 1
        elif c == '}':
            d -= 1
            if d == 0:
                return i
        i += 1
    return n - 1

class Cls:
    def __init__(self, name, game, header, body, bases):
        self.name, self.game, self.header, self.body, self.bases = name, game, header, body, bases
        self.members = collections.OrderedDict()  # name -> type text
        self.inline_funcs = []  # (funcname, body)

def parse_class_body(c):
    s = c.body
    i = 0
    stmt = ''
    n = len(s)
    depth = 0
    while i < n:
        ch = s[i]
        if ch == '{':
            j = match_brace(s, i)
            inner = s[i + 1:j]
            head = stmt.strip()
            if '(' in head and '=' not in head.split('(')[0]:
                m = re.search(r'(~?\w+)\s*\(', head)
                c.inline_funcs.append((m.group(1) if m else '?', inner))
                stmt = ''
            elif re.match(r'^(enum|struct|class|union)\b', head):
                stmt += ' {}'
            else:
                stmt += ' {}'  # brace initialiser
            i = j + 1
            continue
        if ch == ';':
            add_member(c, stmt)
            stmt = ''
        elif ch == ':' and re.search(r'\b(public|private|protected)\s*$', stmt):
            stmt = ''
        else:
            stmt += ch
        i += 1

def add_member(c, stmt):
    t = stmt.strip()
    if not t or re.match(r'^(using|typedef|friend|static|enum|struct|class|union|template|virtual|public|private|protected|return|namespace)\b', t):
        return
    head = re.split(r'=', t, 1)[0]
    if '(' in head:
        return
    m = re.search(r'(\w+)\s*(?:\[[^\]]*\]\s*)*(?:=.*|\{\}.*)?$', head.strip().rstrip('}').rstrip('{').strip() if False else head.strip())
    m = re.search(r'(\w+)\s*(?:\[[^\]]*\]\s*)*$', head.strip().replace('{}', '').strip())
    if not m:
        return
    name = m.group(1)
    typ = head.strip()[:m.start()].strip()
    if not typ or name in ('const', 'override', 'final'):
        return
    c.members[name] = typ

def find_classes(src, game_of):
    classes = {}
    for root in game_of:
        for dp, dn, fn in os.walk(os.path.join(src, root)):
            for f in fn:
                if not f.endswith('.hpp'):
                    continue
                p = os.path.join(dp, f)
                s = strip_comments(read(p))
                for m in re.finditer(r'\b(?:class|struct)\s+(\w+)\s*(?:final\s*)?(?::\s*([^{;]*))?\{', s):
                    name = m.group(1)
                    i = m.end() - 1
                    j = match_brace(s, i)
                    bases = re.findall(r'(?:public|protected|private)?\s*(?:::)?(?:\w+::)*(\w+)', m.group(2) or '')
                    bases = [b for b in bases if b not in ('public', 'private', 'protected', 'virtual')]
                    c = Cls(name, game_of[root], p, s[i + 1:j], bases)
                    classes.setdefault((game_of[root], name), c)
    return classes

def functions_of(text, cname):
    """(funcname, body) for every X::Y(...) { ... } definition of the class in a cpp text"""
    out = []
    for m in re.finditer(r'(?:^|\n)[^\n;{}]*?\b' + re.escape(cname) + r'::(~?\w+)\s*\(', text):
        k = m.end()
        # skip the parameter list
        d = 1
        while k < len(text) and d:
            d += (text[k] == '(') - (text[k] == ')')
            k += 1
        # up to the body: an initialiser list may sit between
        while k < len(text) and text[k] not in '{;':
            k += 1
        if k < len(text) and text[k] == '{':
            e = match_brace(text, k)
            out.append((m.group(1), text[k + 1:e]))
    return out

INIT_NAME = re.compile(r'^(Set\w*State|\w*Init\w*|Create\w*|Load\w*|Make\w*|Reset\w*|Setup\w*)$')
NOT_PLAY = {'CreateFromSaveState', 'VPostRestore', 'VPostRestoreFromTlv', 'RestoreFromSaveState', 'VGetSaveState', 'GetSaveState', 'VScreenChanged', 'Init', 'Create', 'VNotStateMemory'}

def main():
    src = sys.argv[1]
    outp = sys.argv[2] if len(sys.argv) > 2 else None
    game_of = {'AliveLibAO': 'AO', 'AliveLibAE': 'AE', 'relive_lib': 'SHARED'}
    classes = find_classes(src, game_of)
    for c in classes.values():
        parse_class_body(c)
    texts = {}
    for g, root in (('AO', 'AliveLibAO'), ('AE', 'AliveLibAE'), ('SHARED', 'relive_lib')):
        t = ''
        for dp, dn, fn in os.walk(os.path.join(src, root)):
            if '/tests' in dp or '/Bot' in dp or '/Tools' in dp:
                continue
            for f in fn:
                if f.endswith('.cpp'):
                    t += '\n' + strip_comments(read(os.path.join(dp, f)))
        texts[g] = t

    def lookup(game, name):
        return classes.get((game, name)) or classes.get(('SHARED', name))

    def all_members(game, c, seen=None):
        res = collections.OrderedDict()
        seen = seen or set()
        if c.name in seen:
            return res
        seen.add(c.name)
        for b in c.bases:
            bc = lookup(game, b)
            if bc:
                for k, v in all_members(game, bc, seen).items():
                    res.setdefault(k, (v[0], v[1]))
        for k, v in c.members.items():
            res[k] = (v, c.name)
        return res

    def chain(game, c, seen=None):
        res = [c]
        seen = seen or set()
        for b in c.bases:
            bc = lookup(game, b)
            if bc and bc.name not in seen:
                seen.add(bc.name)
                res += chain(game, bc, seen)
        return res

    report = []
    summary = collections.defaultdict(list)
    for game in ('AO', 'AE'):
        text = texts[game] + texts['SHARED']
        saveclasses = []
        for m in re.finditer(r'(\w+)::(?:V)?GetSaveState\s*\(', texts[game]):
            if m.group(1) not in saveclasses and (game, m.group(1)) in classes:
                saveclasses.append(m.group(1))
        for cname in sorted(saveclasses):
            c = classes[(game, cname)]
            members = all_members(game, c)
            ch = chain(game, c)
            saved_ids = set()
            written = {}  # member -> where
            for k in ch:
                scope = texts[k.game] if k.game != 'SHARED' else texts['SHARED']
                funcs = functions_of(scope + texts[game], k.name) + k.inline_funcs
                for fname, body in funcs:
                    if fname in ('VGetSaveState', 'GetSaveState') and k is c:
                        saved_ids |= set(re.findall(r'\b\w+\b', body))
                    elif fname in ('VGetSaveState', 'GetSaveState'):
                        saved_ids |= set(re.findall(r'\b\w+\b', body))
                    if k is not c:
                        continue
                    if fname in NOT_PLAY or INIT_NAME.match(fname) or fname in (k.name, '~' + k.name):
                        continue
                    for mem in members:
                        if mem in written:
                            continue
                        if re.search(r'(?<![\w.>])' + re.escape(mem) + WRITE, body) or re.search(r'(?:\+\+|--)\s*' + re.escape(mem) + r'\b', body):
                            written[mem] = k.name + '::' + fname
            neither, hns = [], []
            drawing = []
            for mem, (typ, owner) in members.items():
                if mem not in written:
                    continue
                if mem in saved_ids or mem in GENERIC:
                    continue
                if DRAWING_TYPES.search(typ):
                    drawing.append((mem, typ, written[mem]))
                else:
                    neither.append((mem, typ, owner, written[mem]))
            names = {k.name for k in ch}
            hashed_generic = set()
            if 'BaseAnimatedWithPhysicsGameObject' in names:
                hashed_generic |= {'mXPos', 'mYPos', 'mVelX', 'mVelY', 'mCurrentPath', 'mCurrentLevel', 'mSpriteScale'}
            if 'BaseAliveGameObject' in names:
                hashed_generic |= {'mHealth', 'BaseAliveGameObjectLastLineYPos', 'mCurrentMotion', 'mPreviousMotion', 'mNextMotion'}
            for g in sorted(hashed_generic):
                if g in members and g not in saved_ids:
                    hns.append(g)
            report.append((game, cname, neither, hns, drawing, len(members)))
            for mem, typ, owner, where in neither:
                summary[(game, cname)].append(mem)
    lines = []
    lines.append('# restore coverage (text scan; see the head of restore_coverage.py). Per class: NEITHER = written in play, not in the save state, not a generic hashed field')
    tot = {'AO': 0, 'AE': 0}
    for game, cname, neither, hns, drawing, nm in report:
        tot[game] += len(neither)
    lines.append('# members in NEITHER: AO %d, AE %d' % (tot['AO'], tot['AE']))
    for game, cname, neither, hns, drawing, nm in report:
        lines.append('')
        lines.append('%s %s  (%d members)  NEITHER %d  HASHED_NOT_SAVED %d  drawing/resource %d' % (game, cname, nm, len(neither), len(hns), len(drawing)))
        for mem, typ, owner, where in neither:
            lines.append('  NEITHER  %-34s %-26s of %-28s written in %s' % (mem, typ[:26], owner, where))
        for g in hns:
            lines.append('  HASHED_NOT_SAVED  %s' % g)
        for mem, typ, where in drawing:
            lines.append('  drawing  %-34s %s' % (mem, typ[:40]))
    text = '\n'.join(lines) + '\n'
    if outp:
        open(outp, 'w').write(text)
    print('\n'.join(lines[:2]))
    print('classes: %d (AO %d, AE %d)' % (len(report), sum(1 for r in report if r[0] == 'AO'), sum(1 for r in report if r[0] == 'AE')))

if __name__ == '__main__':
    main()
