"""Names the bones and meshes C++ code reaches by number, where the code shows which models it runs for.

  python -I tools/BmdToGlb/name_code.py report <file.cpp>...   # every bone number: the name it can take, or why not
  python -I tools/BmdToGlb/name_code.py write <file.cpp>...    # rewrite the ones that can take a name

A site is `o->BoneTransform[20]` or `b->Bones[20]`, or the mesh of `b->RenderMesh(3, ...)`, where `b` is
`&Models[o->Type]` in its function (or a parameter every caller passes so). The models it runs
for come from the condition around it: a `case` group of a `switch` on `o->Type` or `c->MonsterIndex`, or an
`if (o->Type == MODEL_X || ...)` block; conditions on other things inside are passed through. Monster and NPC models
are found through Data/Monsters/Monsters.json and Models.json. The number becomes `b->FindBoneOrRoot("name")` only when
name_data.name_for finds one name for it on every one of those models (and none where the number reaches nothing);
a mesh becomes `b->FindMesh("name")`, and so does a blend mesh argument of the same number;
everything else stays and the report says why. The game looks the name up in the model it draws, so a later model
with the bones in another order keeps the same bone.
"""
import json, os, re, sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests'))
from cpp_text import code_and_source, code_only  # noqa: E402
from name_data import name_for  # noqa: E402

DATA = os.path.join(ROOT, 'src', 'bin', 'Data')
ENUM_FILE = os.path.join(ROOT, 'src', 'source', 'Core', 'Globals', '_enum.h')
DEFINE_FILE = os.path.join(ROOT, 'src', 'source', 'Core', 'Globals', '_define.h')
WORLD_FILE = os.path.join(ROOT, 'src', 'source', 'World', 'MapInfra', 'MapManager.h')

SITE = re.compile(r'\b(\w+)->(?:(BoneTransform|Bones)\s*\[\s*(\d+)\s*\]|(RenderMesh)\s*\(\s*(\d+)\s*(?=,)'
                  r'|(StreamMesh)\s*=\s*(\d+)(?=\s*;))'
                  r'|(?<![\w>.])(BoneTransform)\s*\[\s*(\d+)\s*\]')
POSED = re.compile(r'\b(\w+)->Animation\s*\(\s*BoneTransform\b')
CASE = re.compile(r'\bcase\s+([^:;]+?)\s*:(?!:)')
CONTROL = re.compile(r'^(?:else\s+)?(if|switch|for|while)\s*\((.*)\)$', re.S)


# ---------------------------------------------------------------- enum values and the models behind them

def enum_values():
    """Every enumerator of _enum.h, and the integer constants of _define.h it uses, whose value is arithmetic on
    numbers and earlier names."""
    values = {}
    define = open(DEFINE_FILE, encoding='utf-8', errors='replace').read()
    for name, expr in re.findall(r'^\s*#define\s+(\w+)\s+([^\n/]+)', define, re.M):
        value = evaluate(expr, values)
        if value is not None:
            values[name] = value
    for name, expr in re.findall(r'\bconstexpr\s+(?:int|unsigned|short|std::\w+)\s+(\w+)\s*=\s*([^;]+);',
                                 code_only(define)):
        value = evaluate(expr, values)
        if value is not None:
            values[name] = value
    code = ''.join(code_only(active(open(f, encoding='utf-8', errors='replace').read())) for f in (ENUM_FILE, WORLD_FILE))
    for body in re.findall(r'\benum\b[^{;]*\{(.*?)\}', code, re.S):
        current = -1
        for entry in body.split(','):
            m = re.fullmatch(r'(\w+)(?:\s*=\s*(.+))?', entry.strip(), re.S)
            if not m:
                continue
            if m.group(2) is None:
                current = None if current is None else current + 1
            else:
                current = evaluate(m.group(2), values)
            if current is not None:
                values[m.group(1)] = current
    return values


def active(text):
    """The text with the lines of #ifdef/#ifndef blocks the build leaves out blanked (a macro is on when any header
    of src/source #defines it)."""
    defined = set()
    for root, _, files in os.walk(os.path.join(ROOT, 'src', 'source')):
        for f in files:
            if f.endswith('.h'):
                defined |= set(re.findall(r'^\s*#define\s+(\w+)', open(os.path.join(root, f), encoding='utf-8',
                                                                     errors='replace').read(), re.M))
    out, stack = [], []
    for line in text.split('\n'):
        m = re.match(r'\s*#(ifdef|ifndef|if|else|endif)\b\s*(\w*)', line)
        if m:
            kind, name = m.groups()
            if kind in ('ifdef', 'ifndef'):
                stack.append((name in defined) == (kind == 'ifdef'))
            elif kind == 'if':
                stack.append(True)  # shortcut: an #if expression is taken as on; _enum.h has none
            elif kind == 'else' and stack:
                stack[-1] = not stack[-1]
            elif kind == 'endif' and stack:
                stack.pop()
            out.append('')
            continue
        out.append(line if all(stack) else '')
    return '\n'.join(out)


def evaluate(expr, values):
    """An integer expression of numbers, known names, + - * / and parentheses; None otherwise."""
    def known(m):
        word = m.group(0)
        if re.fullmatch(r'0[xX][0-9a-fA-F]+|\d+', word):
            return str(int(word, 0))
        return str(values[word]) if word in values else '?'
    text = re.sub(r'\b\w+\b', known, expr.strip())
    if not re.fullmatch(r'[\d\s+\-*/()]+', text):
        return None
    try:
        return int(eval(text.replace('/', '//'), {'__builtins__': {}}))
    except (SyntaxError, ZeroDivisionError):
        return None


def model_files(values):
    """{model slot value: [files]} and {monster number: [files]} from the monster data."""
    models = json.load(open(os.path.join(DATA, 'Monsters', 'Models.json'), encoding='utf-8'))['models']
    by_slot, slot_file = {}, {}
    for model in models:
        slot, file = model['slot'], model.get('file')
        if not file:
            continue
        slot_file[slot] = file
        value = evaluate(f'MODEL_MONSTER01 + {slot}' if slot.startswith('MONSTER_MODEL_') else slot, values)
        if value is not None:
            by_slot.setdefault(value, set()).add(file)
    by_monster = defaultdict(set)
    for group in json.load(open(os.path.join(DATA, 'Monsters', 'Monsters.json'), encoding='utf-8'))['monsters']:
        for number in group.get('numbers', []):
            slots = [number.get('model', group.get('model'))]
            for kind in ('randomVariants', 'mapVariants'):
                slots += [v.get('model') for v in group.get(kind, []) + number.get(kind, [])]
            for slot in slots:
                if slot in slot_file:
                    by_monster[number['number']].add(slot_file[slot])
                elif slot:
                    by_monster[number['number']].add(None)  # a model with no file: not resolvable
    for value, files in access_model_files(values).items():
        by_slot.setdefault(value, set()).update(files)
    return by_slot, by_monster


ACCESS_MODEL = re.compile(r'\bAccessModel\s*\(')
LOOP = re.compile(r'\bfor\s*\(\s*int\s+(\w+)\s*=\s*([^;]+);\s*(\w+)\s*(<=?)\s*([^;]+);\s*(?:\+\+\s*\w+|\w+\s*\+\+)\s*\)')


def data_slot_ranges(values):
    """The slot ranges AccessModel calls in code don't tell the whole story of: map objects (each world loads its
    numbered files there), items (the item model table) and player bodies (PlayerBodyModels). None is read."""
    ranges = []
    if 'MODEL_WORLD_OBJECT' in values and 'MAX_WORLD_OBJECTS' in values:
        ranges.append((values['MODEL_WORLD_OBJECT'], values['MAX_WORLD_OBJECTS']))  # world_object_file answers them
    if 'MODEL_ITEM' in values and 'MAX_ITEM' in values:
        ranges.append((values['MODEL_ITEM'], values['MODEL_ITEM'] + values['MAX_ITEM']))
    if 'MODEL_BODY_HELM' in values and 'MODEL_BODY_BOOTS' in values and 'MODEL_BODY_NUM' in values:
        ranges.append((values['MODEL_BODY_HELM'], values['MODEL_BODY_BOOTS'] + values['MODEL_BODY_NUM']))
    return ranges


def loop_range(code, at, var, values):
    """The values `var` takes at position `at`, when `at` is in the body of a `for (int var = A; var < B; ++var)`
    with A and B known; None otherwise."""
    for m in reversed(list(LOOP.finditer(code, 0, at))):
        if m.group(1) != var or m.group(3) != var:
            continue
        body = m.end()
        while body < len(code) and code[body].isspace():
            body += 1
        if code.startswith('{', body):
            depth, end = 0, body
            for end in range(body, len(code)):
                depth += {'{': 1, '}': -1}.get(code[end], 0)
                if depth == 0:
                    break
        else:
            end = code.find(';', body)
        if not body <= at <= end:
            continue
        first, last = evaluate(m.group(2), values), evaluate(m.group(5), values)
        if first is None or last is None:
            return None
        return range(first, last + 1 if m.group(4) == '<=' else last)
    return None


def access_model_files(values):
    """{slot value: {files}} from every AccessModel call in src/source whose slot is known (access_model_calls). A
    slot loaded in several places gets every file: a name must fit them all. An Override copy of a file is added."""
    excluded = data_slot_ranges(values)
    out = defaultdict(set)
    for root, _, names in os.walk(os.path.join(ROOT, 'src', 'source')):
        for f in names:
            if not f.endswith('.cpp'):
                continue
            text = open(os.path.join(root, f), encoding='utf-8', errors='replace').read()
            if 'AccessModel' not in text:
                continue
            for slot, file in access_model_calls(active(text), values, excluded):
                out[slot].add(file)
                if os.path.exists(os.path.join(ROOT, 'src', 'bin', 'Override', file)):
                    out[slot].add(f'Override/{file}')
    return out


def access_model_calls(text, values, excluded):
    """(slot value, file) of each `AccessModel(SLOT, L"dir", L"name"[, index])` call in a source text whose slot is
    a constant, or `BASE + i` inside a counted `for` over i (the index then evaluated per i), and outside the
    excluded ranges. The file is the one AccessModel opens (GetModelFileName: name, the index with a leading 0 below
    10, .glb). A call that passes names from data is skipped: its slots are in data_slot_ranges or Models.json."""
    code, source = code_and_source(text)
    for m in ACCESS_MODEL.finditer(code):
        close = matching_paren(code, m.end() - 1)
        args = [a.strip() for a in split_top(source[m.end():close], ',')]
        if len(args) < 3:
            continue
        strings = [re.fullmatch(r'L"([^"]*)"', a) for a in args[1:3]]
        if not all(strings):
            continue
        folder, name = (s.group(1).replace('\\\\', '/') for s in strings)
        index = args[3] if len(args) > 3 else '-1'
        loops = {v for v in re.findall(r'\b[a-z]\w*\b', args[0] + ' ' + index) if v not in values}
        env = [{}]
        if loops:
            if len(loops) != 1:
                continue
            var = loops.pop()
            span = loop_range(code, m.start(), var, values)
            if span is None:
                continue
            env = [{var: i} for i in span]
        for bound in env:
            slot = evaluate(args[0], {**values, **bound})
            i = evaluate(index, {**values, **bound})
            if slot is None or i is None or any(a <= slot < b for a, b in excluded):
                continue
            yield slot, f'{folder}{name}{"" if i == -1 else f"{i:02d}" if i < 10 else i}.glb'


_folders = None


def world_object_path(value, world, values):
    """The file a map object slot opens in a world (Data/Object<folder>/Object<slot+1>), whether or not it is
    there, or None. Lorencia loads its objects by their own names, so it has none here."""
    global _folders
    if _folders is None:
        maps = json.load(open(os.path.join(DATA, 'Maps', 'Maps.json'), encoding='utf-8'))['maps']
        _folders = {m: e['filesFolder'] for e in maps if 'filesFolder' in e for m in e['maps']}
    first, end = values.get('MODEL_WORLD_OBJECT'), values.get('MAX_WORLD_OBJECTS')
    if first is None or end is None or not first <= value < end or world == 0:
        return None
    return f'Data/Object{_folders.get(world, world + 1)}/Object{value - first + 1:02d}.glb'


def world_object_files(value, worlds, values, exists=None):
    """The files a map object slot loads across the worlds a site runs in, or None. A world whose folder has no file
    for the slot is left out: a world change releases every object model and loads each slot's file only if it is
    there (CMapManager::LoadWorldObjects), so the slot is empty in that world and a draw of it reaches nothing. A world
    the slot opens no numbered file in (Lorencia) leaves the file unknown, and so does a slot no world has a file for.
    An Override copy counts as the file, as it does for AccessModel."""
    exists = exists or (lambda file: os.path.exists(os.path.join(ROOT, 'src', 'bin', file)))
    paths = [world_object_path(value, w, values) for w in sorted(worlds or ())]
    if not paths or None in paths:
        return None
    files = {copy for file in paths for copy in (file, f'Override/{file}') if exists(copy)}
    return files or None


def world_test(expr, values, depth=0, exact=False, cls=None):
    """The worlds a condition holds in, when it holds only in some worlds (else None): `WorldActive == WD_X` joined
    by ||, a range `>= A && <= B`, a conjunction with other tests (which only narrow it), or a call of a
    no-argument function returning such a test. With exact, only a test that holds in every one of those worlds
    (no other conjunct) answers. An unqualified call is of class cls's own function."""
    expr = ' '.join(expr.split())
    expr = re.sub(r'\s*\?\s*true\s*:\s*false$', '', expr)
    expr = re.sub(r'\s*==\s*true$', '', expr)
    while expr.startswith('(') and expr.endswith(')') and matching_paren(expr, 0) == len(expr) - 1:
        expr = expr[1:-1].strip()
    if depth > 4:
        return None
    alternatives = split_top(expr, '||')
    if len(alternatives) > 1:
        worlds = set()
        for part in alternatives:
            w = world_test(part, values, depth, exact, cls)
            if w is None:
                return None
            worlds |= w
        return worlds
    conjuncts = split_top(expr, '&&')
    if len(conjuncts) > 1:
        low = high = None
        found = None
        for part in conjuncts:
            part = part.strip()
            m = re.fullmatch(r'[\w.>-]*WorldActive\s*(>=|<=)\s*(\w+)', part)
            if m and evaluate(m.group(2), values) is not None:
                if m.group(1) == '>=':
                    low = evaluate(m.group(2), values)
                else:
                    high = evaluate(m.group(2), values)
                continue
            w = world_test(part, values, depth, exact, cls)
            if w is not None:
                found = w if found is None else found & w
            elif exact:
                return None
        if low is not None and high is not None:
            span = set(range(low, high + 1))
            found = span if found is None else found & span
        return found
    m = re.fullmatch(r'[\w.>-]*WorldActive\s*==\s*(\w+)', expr) or re.fullmatch(r'(\w+)\s*==\s*[\w.>-]*WorldActive', expr)
    if m:
        value = evaluate(m.group(1), values)
        return None if value is None else {value}
    m = re.fullmatch(r'(?:(\w+)::|[\w.>-]*(?:\.|->))?(\w+)\(\)', expr)
    if m:
        qualified = m.group(1) or (cls if re.fullmatch(r'\w+\(\)', expr) else None)
        body = ' '.join((function_body(m.group(2), qualified) or '').split())
        guarded = re.fullmatch(r'if \((.*)\) \{? ?return true; \}? ?return false;', body)
        if guarded:
            return world_test(guarded.group(1), values, depth + 1, exact, qualified)
        returns = re.findall(r'\breturn\s+([^;]+);', body)
        if len(returns) == 1:
            return world_test(returns[0], values, depth + 1, exact, qualified)
    return None


def split_top(expr, op):
    """expr split at `op` outside parentheses."""
    parts, depth, start, i = [], 0, 0, 0
    while i < len(expr):
        ch = expr[i]
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
        elif depth == 0 and expr.startswith(op, i):
            parts.append(expr[start:i])
            start = i + len(op)
            i += len(op)
            continue
        i += 1
    return parts + [expr[start:]]


_bodies = {}


def function_body(name, cls=None):
    """The body of the one no-argument bool function of that name in src/source, or None. A function of one map
    parameter that stands for WorldActive when left out (`if (iMap == -1) iMap = WorldActive;`) reads as one
    testing WorldActive. With cls, the function of that class (`cls::name`)."""
    key = (name, cls)
    if key not in _bodies:
        found = []
        for path, use in uses(name):
            code, closer = parsed(path)
            owner = (re.escape(cls) + r'::') if cls else r'(?:\w+::)*'
            m = re.compile(r'\bbool\s+' + owner + name + r'\s*\(\s*(?:int\s+(\w+)\s*)?\)\s*(?:const)?\s*\{').search(
                code, max(0, use.start() - 80), use.end() + 40)
            if m and m.end() - 1 in closer:
                body = code[m.end():closer[m.end() - 1]]
                if m.group(1):
                    param = m.group(1)
                    default = re.compile(r'^\s*if\s*\(\s*' + param + r'\s*==\s*-1\s*\)\s*\{?\s*' + param +
                                         r'\s*=\s*(?:this->)?WorldActive\s*;\s*\}?')
                    if not default.match(body):
                        continue
                    body = re.sub(r'\b' + param + r'\b', 'WorldActive', default.sub('', body, count=1))
                found.append(body)
        _bodies[key] = found[0] if len(set(found)) == 1 else None
        if cls and not found:
            _bodies[key] = function_body(name)  # not the class's own: a free function of that name
    return _bodies[key]


def worlds_around(code, closer, at, values):
    """The worlds a site can run in, from the world tests of the ifs around it and the early returns before it in
    its function (`if (!X) return ...;` keeps X's worlds, `if (X) return ...;` drops them), or None when nothing
    limits them."""
    worlds = None
    dropped = set()
    func = function_start(code, closer, at)
    owner = re.search(r'(\w+)::~?\w+\s*\(', header(code, func)) if func else None
    cls = owner.group(1) if owner else None
    for brace in enclosing(code, closer, at):
        if brace == func:
            break
        m = CONTROL.match(header(code, brace))
        if m and m.group(1) == 'if':  # an else if's block, too, runs only where its own test holds
            w = world_test(m.group(2), values, cls=cls)
            if w is not None:
                worlds = w if worlds is None else worlds & w
    if func:
        for m in re.finditer(r'\bif\s*\(', code[func:at]):
            open_at = func + m.end() - 1
            if enclosing(code, closer, open_at)[0] != func or code[:func + m.start()].rstrip().endswith('else'):
                continue  # inside a block, or an else if: the code after it is also reached through the chain
            close = matching_paren(code, open_at)
            if not re.match(r'\s*(?:\{\s*)?return\b[^;]*;', code[close + 1:]):
                continue
            w = none_of(code[open_at + 1:close], values, cls)
            if w is not None:
                worlds = w if worlds is None else worlds & w
            else:
                dropped |= world_test(code[open_at + 1:close], values, exact=True, cls=cls) or set()
    return None if worlds is None else worlds - dropped


def none_of(cond, values, cls=None):
    """The worlds an early return's condition leaves (`!X`, `X == false`, joined by &&: the code goes on only in
    a world one of them holds in), or None."""
    worlds = set()
    for part in split_top(' '.join(cond.split()), '&&'):
        part = part.strip()
        m = re.fullmatch(r'!\s*(.+)', part) or re.fullmatch(r'(.+?)\s*==\s*false', part)
        w = world_test(m.group(1), values, cls=cls) if m else None
        if w is None:
            return None
        worlds |= w
    return worlds


# ---------------------------------------------------------------- what the code says about a site

def blocks(code):
    """For each '{', the position of its '}', and for each position the stack of '{' around it, computed lazily."""
    opener = {}
    stack = []
    for i, ch in enumerate(code):
        if ch == '{':
            stack.append(i)
        elif ch == '}' and stack:
            opener[i] = stack.pop()
    closer = {o: c for c, o in opener.items()}
    return closer


def header(code, brace):
    """The statement text right before a '{' (from the previous ';', '{' or '}')."""
    start = max(code.rfind(';', 0, brace), code.rfind('{', 0, brace), code.rfind('}', 0, brace)) + 1
    end = code[:brace].rstrip()
    if end.endswith(')') and code[start:brace].count('(') < code[start:brace].count(')'):
        # A for header: its own ';' are inside the parentheses, so the statement starts before their '('.
        depth, at = 0, len(end) - 1
        while at > 0:
            depth += {')': 1, '(': -1}.get(code[at], 0)
            if depth == 0:
                break
            at -= 1
        start = max(code.rfind(';', 0, at), code.rfind('{', 0, at), code.rfind('}', 0, at)) + 1
    head = ' '.join(code[start:brace].split())
    return re.sub(r'^(?:(?:case\s+[^:]+?|default)\s*:(?!:)\s*)+', '', head)


_openers = {}


def enclosing(code, closer, at):
    """The '{' positions around `at`, innermost first."""
    key = id(closer)
    if key not in _openers:
        _openers[key] = (closer, sorted(closer, reverse=True))
    return [o for o in _openers[key][1] if o < at < closer[o]]


def case_group(code, closer, body, at):
    """The case labels a site in a switch body `body` runs under, or (None, why)."""
    # The direct statements of the body before `at`: blocks closed before it, and a nested block still open around it
    # (an inner switch's own case labels), are blanked.
    plain = list(code[body + 1:at])
    for o in closer:
        if body < o < at:
            for k in range(o - body, min(closer[o], at) - body):
                if 0 <= k < len(plain):
                    plain[k] = ' '
    plain = ''.join(plain)
    labels = list(CASE.finditer(plain))
    if not labels:
        return None, 'in a switch body without a case before it'
    group = [labels[-1]]
    for prev in reversed(labels[:-1]):
        if plain[prev.end():group[0].start()].strip():
            break
        group.insert(0, prev)
    if re.search(r'\bdefault\s*:', plain[group[-1].end():]):
        return None, 'under a default label'
    before = plain[:group[0].start()].rstrip()
    if before and not re.search(r'(\bbreak|\bcontinue|\breturn\b[^;]*|\bgoto\s+\w+)\s*;$', before) and not before.endswith('}'):
        return None, 'a case above falls through into it'
    if before.endswith('}') and not re.search(r'(\bbreak|\bcontinue|\breturn\b[^;]*)\s*;\s*\}$', before):
        return None, 'a case above may fall through into it'
    return [g.group(1) for g in group], None


def subject(expr):
    """('type', object) for o->Type / c->Object.Type, ('monster', character) for c->MonsterIndex, else None."""
    expr = expr.strip()
    m = re.fullmatch(r'(\w+)->Type', expr)
    if m:
        return 'type', m.group(1)
    m = re.fullmatch(r'(\w+)(?:->|\.)Object\.Type', expr)
    if m:
        return 'type', f'&{m.group(1)}->Object'
    m = re.fullmatch(r'(\w+)->MonsterIndex', expr)
    if m:
        return 'monster', m.group(1)
    return None


def equalities(cond):
    """(subject, [labels]) for `A == X || A == Y ...`, or None."""
    parts = [p.strip() for p in re.split(r'\|\|', cond)]
    found = None
    labels = []
    for part in parts:
        part = part.strip()
        while part.startswith('(') and part.endswith(')'):
            part = part[1:-1].strip()
        m = re.fullmatch(r'(.+?)\s*==\s*(\w+(?:\s*\+\s*\d+)?)', part)
        if not m:
            return None
        s = subject(m.group(1))
        if s is None or (found and s != found):
            return None
        found = s
        labels.append(m.group(2))
    return found, labels


def mentions_model(text):
    return re.search(r'(->|\.)(Type|MonsterIndex)\b', text) is not None


def context(code, closer, at):
    """(kind, owner, labels) of the model condition a site runs under, or (None, why)."""
    stack = enclosing(code, closer, at)
    # A braceless if/else right before the site's statement.
    start = max(code.rfind(';', 0, at), code.rfind('{', 0, at), code.rfind('}', 0, at)) + 1
    statement = code[start:at]
    if re.search(r'\b(if|else)\b', statement) and mentions_model(statement):
        return None, 'under an if without braces that tests the model'
    for brace in stack:
        # An else (or else if) only narrows the models of the conditions around its chain, so reading those, or the
        # else if's own test, gives every model it can run for and maybe more: a name holding for all of them holds.
        head = header(code, brace)
        m = CONTROL.match(head)
        if not m:
            if head.endswith(')') or head.endswith('const') or head.endswith('noexcept'):
                return None, 'no model condition in its function'
            continue
        keyword, cond = m.groups()
        if keyword == 'switch':
            s = subject(cond)
            labels, why = case_group(code, closer, brace, at)
            if s is not None:
                if labels is None:
                    return None, why
                return s[0], s[1], labels
            continue
        if keyword == 'if':
            eq = equalities(cond)
            if eq is not None:
                return eq[0][0], eq[0][1], eq[1]
            if mentions_model(cond):
                return None, f'a model test it can not read: if ({cond})'
    return None, 'no model condition around it'


def binding(code, start, at, name):
    """The last `name = ...;` (or `T* name = ...;`) between start and at; a call of a function of this file that
    returns its parameter's model (`return b;` with `b = &Models[o->Type]`) reads as that model."""
    last = None
    for m in re.finditer(r'(?<![\w>.])' + re.escape(name) + r'\s*=(?!=)\s*([^;]+);', code[start:at]):
        last = ' '.join(m.group(1).split())
    call = re.fullmatch(r'(\w+)\((\w+)\)', last or '')
    if call:
        definition = re.search(r'\bBMD\s*\*\s*' + call.group(1) + r'\s*\(\s*\w+\s*\*\s*(\w+)\s*\)\s*\{', code)
        if definition:
            body_start = definition.end() - 1
            body = code[body_start:code.find('\n}', body_start)]
            returns = re.findall(r'\breturn\s+(\w+)\s*;', body)
            param = definition.group(1)
            if returns and all(binding(code, body_start, body_start + len(body), r) == f'&Models[{param}->Type]'
                               for r in returns):
                return f'&Models[{call.group(2)}->Type]'
    return last


def function_start(code, closer, at):
    for brace in reversed(enclosing(code, closer, at)):
        head = header(code, brace)
        if not CONTROL.match(head) and re.search(r'\)\s*(const)?\s*(noexcept)?\s*$', head):
            return brace
    return 0


def params(head):
    """The parameter names of a function header, in order."""
    inside = head[head.index('(') + 1:head.rindex(')')] if '(' in head else ''
    return [re.findall(r'(\w+)\s*(?:=[^,]*)?$', p.strip())[0] if re.findall(r'(\w+)\s*(?:=[^,]*)?$', p.strip())
            else '' for p in split_args(inside)]


def split_args(text):
    out, depth, cur = [], 0, ''
    for ch in text:
        if ch in '([{<':
            depth += 1
        elif ch in ')]}>':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    return out + ([cur] if cur.strip() else [])


_files = {}


def parsed(path):
    """(code, closer) of a source file, read once."""
    key = os.path.normcase(os.path.abspath(path))
    if key not in _files:
        code = code_only(open(path, encoding='utf-8', errors='replace', newline='').read())
        _files[key] = (code, blocks(code))
    return _files[key]


_sources = None


def sources():
    global _sources
    if _sources is None:
        _sources = [os.path.join(r, f) for r, _, fs in os.walk(os.path.join(ROOT, 'src', 'source'))
                    for f in fs if f.endswith(('.cpp', '.h', '.inl'))]
    return _sources


_uses = {}
_raw = {}


def uses(name):
    """Every (path, match) where `name` appears in code of src/source, member calls (`->name(`, `.name(`) included:
    a virtual is reached through its base's name, and a call of another class's method of that name is only one more
    caller to check."""
    if name in _uses:
        return _uses[name]
    found = _uses[name] = []
    pattern = re.compile(r'(?<![\w])' + name + r'\b')
    for path in sources():
        if path not in _raw:
            _raw[path] = open(path, encoding='utf-8', errors='replace').read()
        if name not in _raw[path]:
            continue
        code, _ = parsed(path)
        found += [(path, m) for m in pattern.finditer(code)]
    return found


_model_of = {}


def model_of(path, code, closer, func, model_var, obj, depth=0, pattern='&Models[{}->Type]', following=None):
    """Whether a function's parameter `model_var` is always pattern.format(obj) (by default &Models[obj->Type]): every
    call, in any file, passes a value bound so, or its own caller's parameter that is (followed up the callers). A
    function whose name is used other than in a call (a function pointer) can't be followed. A caller already being
    followed (a dispatcher calling the virtual of its own name) adds no new way in, so it holds."""
    key = (os.path.normcase(path), func, model_var, obj, pattern)
    if following is None:
        # Only a whole answer is kept: one found while a caller up the chain was assumed to hold may not stand alone.
        if key not in _model_of:
            _model_of[key] = model_of(path, code, closer, func, model_var, obj, depth, pattern, set())
        return _model_of[key]
    if key in following:
        return True
    following = following | {key}
    head = header(code, func)
    m = re.search(r'(\w+)\s*\(', head)
    names = params(head)
    inside = head[head.index('(') + 1:head.rindex(')')] if '(' in head else ''
    required = sum(1 for p in split_args(inside) if p.strip() and '=' not in p)
    if not m or model_var not in names or obj not in names:
        return False
    name = m.group(1)
    calls = 0
    for use_path, use in uses(name):
        use_code, use_closer = parsed(use_path)
        caller = function_start(use_code, use_closer, use.start())
        after = use_code[use.end():use.end() + 1]
        if not caller:
            continue  # the definition or a declaration
        if not re.match(r'\s*\(', use_code[use.end():]):
            return False  # passed as a function pointer, or stored
        open_at = use_code.index('(', use.end())
        args = [' '.join(a.split()) for a in split_args(use_code[open_at + 1:matching_paren(use_code, open_at)])]
        if not required <= len(args) <= len(names):
            continue  # another function of that name: this one can't take that many arguments
        arg_b, arg_o = args[names.index(model_var)], args[names.index(obj)]
        if not re.fullmatch(r'\w+', arg_b) or not re.fullmatch(r'\w+', arg_o):
            return False
        bound = binding(use_code, caller, use.start(), arg_b)
        if bound != pattern.format(arg_o) and not (
                bound is None and model_of(use_path, use_code, use_closer, caller, arg_b, arg_o, depth + 1, pattern,
                                                  following)):
            return False
        calls += 1
    return calls > 0


def matching_paren(code, open_at):
    depth = 0
    for i in range(open_at, len(code)):
        if code[i] == '(':
            depth += 1
        elif code[i] == ')':
            depth -= 1
            if depth == 0:
                return i
    return len(code)


# ---------------------------------------------------------------- sites

def sites(path, values, by_slot, by_monster):
    text = open(path, encoding='utf-8', errors='replace', newline='').read()
    code = code_only(text)
    closer = blocks(code)
    for m in SITE.finditer(code):
        owner, field = m.group(1), m.group(2) or m.group(4) or m.group(6) or 'posed'
        number = int(m.group(3) or m.group(5) or m.group(7) or m.group(9))
        line = code.count('\n', 0, m.start()) + 1
        where = function_start(code, closer, m.start())
        if field == 'posed':
            # The shared BoneTransform array holds the pose of the model that last posed into it in this function.
            before = list(POSED.finditer(code, where, m.start())) if where else []
            models = {p.group(1) for p in POSED.finditer(code, where, closer.get(where, where))} if where else set()
            if not before or len(models) != 1:
                yield m, line, None, 'BoneTransform not posed by one model before it in its function'
                continue
            owner = before[-1].group(1)
        if field == 'BoneTransform':
            model_var = next((v for v in re.findall(r'\bBMD\s*\*\s*(\w+)\s*=', code[where:m.start()])
                              if binding(code, where, m.start(), v) == f'&Models[{owner}->Type]'), None)
            if model_var is None:
                model_var = next((v for v in re.findall(r'\bBMD\s*\*\s*(\w+)\s*[,)]', header(code, where))
                                  if model_of(path, code, closer, where, v, owner)), None)
            if model_var is None:
                yield m, line, None, f'no BMD* bound to &Models[{owner}->Type] in its function'
                continue
            obj = owner
        else:
            model_var = owner
            bound = binding(code, where, m.start(), owner)
            bm = re.fullmatch(r'&Models\[(\w+)->Type\]', bound or '')
            obj = bm.group(1) if bm else None
            if bound is None and owner in params(header(code, where)):
                # A parameter: the object whose model every caller passes in it.
                obj = next((o for o in re.findall(r'\bOBJECT\s*\*\s*(\w+)\s*[,)]', header(code, where))
                            if model_of(path, code, closer, where, owner, o)), None)
            if obj is None:
                yield m, line, None, f'{owner} is not &Models[o->Type] in its function'
                continue
        found = context(code, closer, m.start())
        if found[0] is None:
            yield m, line, None, found[1]
            continue
        kind, subject_owner, labels = found
        if kind == 'type' and subject_owner not in (obj,):
            yield m, line, None, f'the condition tests {subject_owner}, the bones are {obj}\'s'
            continue
        if kind == 'monster':
            bound = binding(code, where, m.start(), obj)
            if bound != f'&{subject_owner}->Object' and not (
                    bound is None and model_of(path, code, closer, where, obj, subject_owner, pattern='&{}->Object')):
                yield m, line, None, f'{obj} is not &{subject_owner}->Object'
                continue
        files = set()
        worlds = None
        for label in labels:
            value = evaluate(label, values)
            table = by_slot if kind == 'type' else by_monster
            if value is not None and value not in table and kind == 'type':
                # A map object: its file is the world's numbered object, for each world the site can run in.
                worlds = worlds_around(code, closer, m.start(), values) if worlds is None else worlds
                objects = world_object_files(value, worlds, values)
                if objects:
                    files |= objects
                    continue
            if value is None or value not in table:
                files = None
                why = f'{label}: no model file known for it'
                break
            files |= table[value]
        if files is None:
            yield m, line, None, why
            continue
        if None in files:
            yield m, line, None, f'{"/".join(labels)}: a model of it has no file'
            continue
        name, why = name_for('mesh' if field in ('RenderMesh', 'StreamMesh') else 'bone', number, sorted(files))
        yield m, line, (name, model_var) if name else None, why or ''


def rename_mesh(text, m, expr):
    """RenderMesh's mesh argument becomes expr, and so does its blend mesh (the fourth) when it is the same number."""
    code = code_only(text)
    open_at = code.index('(', m.start(4))
    close = matching_paren(code, open_at)
    spans, start = [], open_at + 1
    for arg in split_args(code[open_at + 1:close]):
        spans.append((start, start + len(arg)))
        start += len(arg) + 1
    if len(spans) >= 4 and code[spans[3][0]:spans[3][1]].strip() == m.group(5):
        lead = len(code[spans[3][0]:spans[3][1]]) - len(code[spans[3][0]:spans[3][1]].lstrip())
        at = spans[3][0] + lead
        text = text[:at] + expr + text[at + len(m.group(5)):]
    return text[:m.start(5)] + expr + text[m.end(5):]


def self_check():
    code = code_only("""
void Draw(CHARACTER* c, OBJECT* o)
{
    switch (o->Type)
    {
    case MODEL_A:
    case MODEL_B:
        if (c->CheckAttackTime(3)) { X(o->BoneTransform[1]); }
        break;
    case MODEL_C:
        Y();
    case MODEL_D:
        X(o->BoneTransform[2]);
        break;
    }
    if (o->Type == MODEL_E || o->Type == MODEL_F) { X(o->BoneTransform[3]); }
    if (o->Type == MODEL_G) { } else { X(o->BoneTransform[4]); }
    if (o->Type == MODEL_I) { for (int i = 0; i < 2; i++) { X(o->BoneTransform[6]); } }
    switch (o->Type)
    {
    case MODEL_H:
        switch (o->CurrentAction)
        {
        case ACTION_A:
            X(o->BoneTransform[5]);
            break;
        }
        break;
    }
}
""")
    closer = blocks(code)
    at = [m.start() for m in SITE.finditer(code)]
    assert context(code, closer, at[0]) == ('type', 'o', ['MODEL_A', 'MODEL_B']), context(code, closer, at[0])
    assert context(code, closer, at[1]) == (None, 'a case above falls through into it'), context(code, closer, at[1])
    assert context(code, closer, at[2]) == ('type', 'o', ['MODEL_E', 'MODEL_F']), context(code, closer, at[2])
    assert context(code, closer, at[3])[0] is None, context(code, closer, at[3])
    assert context(code, closer, at[4]) == ('type', 'o', ['MODEL_I']), context(code, closer, at[4])
    assert context(code, closer, at[5]) == ('type', 'o', ['MODEL_H']), context(code, closer, at[5])
    assert evaluate('(MODEL_X + 2) * 3', {'MODEL_X': 1}) == 9 and evaluate('MODEL_Y + 1', {}) is None
    drawn = 'b->RenderMesh(2, RENDER_TEXTURE, a, 2, 1.f); b->RenderMesh(3, F, a, 4, 1.f);'
    first, second = list(SITE.finditer(drawn))
    assert rename_mesh(drawn, first, 'X')[:44] == 'b->RenderMesh(X, RENDER_TEXTURE, a, X, 1.f);', rename_mesh(drawn, first, 'X')
    assert rename_mesh(drawn, second, 'Y').endswith('b->RenderMesh(Y, F, a, 4, 1.f);')
    w = {'WD_A': 3, 'WD_B': 5, 'WD_C': 7}
    assert world_test('gMapManager.WorldActive == WD_A || WD_B == gMapManager.WorldActive', w) == {3, 5}
    assert world_test('(WorldActive >= WD_A && WorldActive <= WD_B) ? true : false', w) == {3, 4, 5}
    assert world_test('WorldActive == WD_C && o->Live', w) == {7}
    assert world_test('WorldActive == WD_C || o->Live', w) is None
    assert none_of('WorldActive == WD_A == false && !(WorldActive == WD_B)', w) == {3, 5}
    assert none_of('!(WorldActive == WD_A) && o->Live', w) is None
    assert world_test('WorldActive == WD_C && o->Live', w, exact=True) is None
    loads = r'''
void Open(int count)
{
    gLoadData.AccessModel(MODEL_A, L"Data\\Skill\\", L"Storm");
    for (int i = 0; i < 2; i++)
        gLoadData.AccessModel(MODEL_B + i, L"Data\\Skill\\", L"Stone", i + 9);
    for (int i = 0; i < count; i++)
        gLoadData.AccessModel(MODEL_C + i, L"Data\\Skill\\", L"Far", i + 1);
    gLoadData.AccessModel(MODEL_ITEM + 3, L"Data\\Item\\", L"Sword");
    gLoadData.AccessModel(slot, folder.c_str(), name.c_str());
}
'''
    found = sorted(access_model_calls(loads, {'MODEL_A': 1, 'MODEL_B': 4, 'MODEL_C': 8, 'MODEL_ITEM': 20}, [(20, 30)]))
    assert found == [(1, 'Data/Skill/Storm.glb'), (4, 'Data/Skill/Stone09.glb'), (5, 'Data/Skill/Stone10.glb')], found
    slots = {'MODEL_WORLD_OBJECT': 0, 'MAX_WORLD_OBJECTS': 256}
    on_disk = {'Data/Object70/Object38.glb', 'Data/Object71/Object38.glb'}.__contains__
    assert world_object_files(37, {69, 70, 71}, slots, on_disk) == {'Data/Object70/Object38.glb',
                                                                   'Data/Object71/Object38.glb'}
    assert world_object_files(37, {0, 69}, slots, on_disk) is None  # Lorencia opens no numbered file
    assert world_object_files(37, {71}, slots, on_disk) is None  # no world has the file
    assert world_object_files(300, {69}, slots, on_disk) is None  # not a map object slot
    assert world_object_files(37, {71}, slots, {'Override/Data/Object72/Object38.glb'}.__contains__) == {
        'Override/Data/Object72/Object38.glb'}  # an Override copy fills the slot
    check_callers()


def check_callers():
    """model_of on a made-up source set: a hook reached through its base's virtual and a dispatcher of its own name,
    beside another class's hook of that name taking more arguments, holds; one called with another object's model
    does not."""
    global _sources
    fake = {
        'selfcheck_a.cpp': """
bool Base::Hook(OBJECT* o, BMD* b) { return false; }
bool MapA::Hook(OBJECT* o, BMD* b) { X(o->BoneTransform[1]); return true; }
bool Process::Hook(OBJECT* o, BMD* b) { return base->Hook(o, b); }
bool Other::Hook(CHARACTER* c, OBJECT* o, BMD* b) { return false; }
void Draw(CHARACTER* c, OBJECT* o) { BMD* b = &Models[o->Type]; proc.Hook(o, b); g_Other.Hook(c, o, b); }
bool Lone(OBJECT* o, BMD* b) { X(o->BoneTransform[2]); return true; }
void Bad(OBJECT* o, OBJECT* p) { BMD* b = &Models[p->Type]; Lone(o, b); }
"""}
    saved = _sources
    _sources = [os.path.join(ROOT, name) for name in fake]
    for name, text in fake.items():
        path = os.path.join(ROOT, name)
        _raw[path] = text
        code = code_only(text)
        _files[os.path.normcase(os.path.abspath(path))] = (code, blocks(code))
    try:
        path = _sources[0]
        code, closer = parsed(path)
        hook = function_start(code, closer, code.index('o->BoneTransform[1]'))
        lone = function_start(code, closer, code.index('o->BoneTransform[2]'))
        assert model_of(path, code, closer, hook, 'b', 'o')
        assert not model_of(path, code, closer, lone, 'b', 'o')
    finally:
        _sources = saved
        for name in fake:
            path = os.path.join(ROOT, name)
            _raw.pop(path, None)
            _files.pop(os.path.normcase(os.path.abspath(path)), None)
        _uses.clear()
        _model_of.clear()


def main(argv):
    if len(argv) < 2 or argv[0] not in ('report', 'write'):
        print(__doc__)
        return 2
    self_check()
    values = enum_values()
    by_slot, by_monster = model_files(values)
    total = named = 0
    for path in argv[1:]:
        found = list(sites(path, values, by_slot, by_monster))
        total += len(found)
        if argv[0] == 'report':
            for m, line, result, why in found:
                print(f'{path}:{line}: {m.group(0)} -> ' + (f'"{result[0]}"' if result else f'stays: {why}'))
        text = open(path, encoding='utf-8', errors='replace', newline='').read()
        for m, line, result, why in reversed(found):
            if result:
                named += 1
                name, model_var = result
                if m.group(4):
                    text = rename_mesh(text, m, f'{model_var}->FindMesh("{name}")')
                elif m.group(6):
                    text = text[:m.start(7)] + f'static_cast<char>({model_var}->FindMesh("{name}"))' + text[m.end(7):]
                else:
                    g = 3 if m.group(3) else 9
                    text = text[:m.start(g)] + f'{model_var}->FindBoneOrRoot("{name}")' + text[m.end(g):]
        if argv[0] == 'write':
            open(path, 'w', encoding='utf-8', newline='').write(text)
    print(f'{named} of {total} bone and mesh numbers can take a name' + (' (written)' if argv[0] == 'write' else ''))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
