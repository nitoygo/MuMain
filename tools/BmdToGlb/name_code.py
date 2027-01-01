"""Names the bones and meshes C++ code reaches by number, where the code shows which models it runs for.

  python -I tools/BmdToGlb/name_code.py report <file.cpp>...   # every bone number: the name it can take, or why not
  python -I tools/BmdToGlb/name_code.py write <file.cpp>...    # rewrite the ones that can take a name
  python -I tools/BmdToGlb/name_code.py verify [<file.cpp>...] # every name in code is on the models it reaches (all files)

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
import bisect, json, os, re, sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, 'tests'))
from cpp_text import code_and_source, code_only  # noqa: E402
from name_data import model_names, name_for  # noqa: E402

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
    effects = effect_codes()
    # A model's parts (a slot or an effect type it opens with it) are models of their own.
    for model in models + [part for model in models for part in model.get('parts', [])]:
        slot, file = model.get('slot') or effects.get(model.get('effect')), model.get('file')
        if not file or not slot:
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


def effect_codes():
    """{effect type name: its MODEL_ code} from Data/Effects/EffectTypes.json."""
    types = json.load(open(os.path.join(DATA, 'Effects', 'EffectTypes.json'), encoding='utf-8'))
    found = {}
    def walk(node):
        if isinstance(node, dict):
            if isinstance(node.get('name'), str) and isinstance(node.get('code'), str):
                found[node['name']] = node['code']
            for v in node.values():
                walk(v)
        elif isinstance(node, list):
            for v in node:
                walk(v)
    walk(types)
    return found


def empty_slot(value, values, by_slot):
    """Whether a slot is a monster model slot no data opens a file into: every monster model is opened from its
    Models.json entry (Data::Monsters::ModelLoader::Open) or an AccessModel call, so a slot with neither stays empty,
    no object is drawn with it, and code for it never runs."""
    first, end = values.get('MODEL_MONSTER01'), values.get('MODEL_MONSTER_END')
    return first is not None and end is not None and first <= value < end and value not in by_slot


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
        chain = guarded_returns(body)
        if chain:
            return world_test(' || '.join(f'({c})' for c in chain), values, depth + 1, exact, qualified)
        returns = re.findall(r'\breturn\s+([^;]+);', body)
        if len(returns) == 1:
            return world_test(returns[0], values, depth + 1, exact, qualified)
    return None


def guarded_returns(body):
    """The conditions of a body `if (A) return true; else if (B) return true; ... return false;` (braces or not), or
    None: the function returns A || B || ..."""
    conds, rest = [], body.strip()
    while True:
        m = re.match(r'(?:else\s+)?if\s*\(', rest)
        if not m:
            break
        close = matching_paren(rest, m.end() - 1)
        after = re.match(r'\s*(?:\{\s*return true;\s*\}|return true;)\s*', rest[close + 1:])
        if close >= len(rest) or not after:
            return None
        conds.append(rest[m.end():close])
        rest = rest[close + 1 + after.end():]
    return conds if conds and re.fullmatch(r'return false;', rest.strip()) else None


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
        m = (re.fullmatch(r'!\s*(.+)', part) or re.fullmatch(r'(.+?)\s*==\s*false', part)
             or re.fullmatch(r'false\s*==\s*(.+)', part))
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


LABELS = re.compile(r'^(?:\s*(?:case\s+[^:;]+?|default)\s*:(?!:))+')
JUMP = re.compile(r'(\bbreak|\bcontinue|\breturn\b[^;]*|\bgoto\s+\w+)\s*;$')
_sorted_openers = {}


def flatten(code, closer, start, end):
    """code[start:end] with each block in it written short: `{ break; }` for a block that is a case's own body (no
    header but case labels) and ends in a jump, `{ }` for any other (an if's or a loop's, whose jump is not taken
    every time). A block still open at end is dropped with the rest of it."""
    key = id(closer)
    if key not in _sorted_openers:
        _sorted_openers[key] = (closer, sorted(closer))
    openers = _sorted_openers[key][1]
    out, i = [], start
    for o in openers[bisect.bisect_left(openers, start):bisect.bisect_left(openers, end)]:
        if o < i:
            continue  # inside a block already written
        out.append(code[i:o])
        if closer[o] >= end:
            return ''.join(out)
        bare = header(code, o) == ''
        out.append('{ break; }' if bare and ends_in_jump(flatten(code, closer, o + 1, closer[o])) else '{ }')
        i = closer[o] + 1
    out.append(code[i:end])
    return ''.join(out)


def ends_in_jump(text):
    """Whether flattened code ends in a statement that always leaves: a break, continue, return or goto standing
    alone (not under an if, else or loop), or a case body block that does."""
    text = text.rstrip()
    if text.endswith('}'):
        return text.endswith('{ break; }')
    m = JUMP.search(text)
    if not m:
        return False
    lead = max(text.rfind(';', 0, m.start()), text.rfind('{', 0, m.start()), text.rfind('}', 0, m.start())) + 1
    return not LABELS.sub('', text[lead:m.start()]).strip()


def case_group(code, closer, body, at):
    """The case labels a site in a switch body `body` runs under, or (None, why). A case that falls through into
    the site's group adds its labels, and so on up: the site runs for all of them."""
    plain = flatten(code, closer, body + 1, at)
    labels = list(CASE.finditer(plain))
    if not labels:
        return None, 'in a switch body without a case before it'
    found, last, end = [], len(labels) - 1, len(plain)
    while True:
        first = last
        while first > 0 and not plain[labels[first - 1].end():labels[first].start()].strip():
            first -= 1
        if re.search(r'\bdefault\s*:', plain[labels[last].end():end]):
            return None, 'under a default label'
        found = [g.group(1) for g in labels[first:last + 1]] + found
        before = plain[:labels[first].start()]
        if not before.strip() or ends_in_jump(before):
            return found, None
        if re.search(r'\bdefault\s*:', plain[labels[first - 1].end() if first else 0:labels[first].start()]):
            return None, 'a default label falls through into it'
        if first == 0:
            return None, 'code before the first case runs into it'
        last, end = first - 1, labels[first].start()


def subject(expr, index=None):
    """('type', object) for o->Type / c->Object.Type, ('monster', character) for c->MonsterIndex, ('type', '=Type')
    for the model index `index` a drawn model is `&Models[index]` of, else None."""
    expr = expr.strip()
    if index and expr == index:
        return 'type', '=' + index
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


def equalities(cond, index=None):
    """(subject, [labels]) for `A == X || A == Y ...`, or None."""
    parts = [p.strip() for p in re.split(r'\|\|', cond)]
    found = None
    labels = []
    for part in parts:
        part = part.strip()
        while part.startswith('(') and part.endswith(')'):
            part = part[1:-1].strip()
        m = re.fullmatch(r'(.+?)\s*==\s*(\w+(?:\s*\+\s*\w+)?)', part)
        if not m:
            return None
        s = subject(m.group(1), index)
        if s is None or (found and s != found):
            return None
        found = s
        labels.append(m.group(2))
    return found, labels


def model_test(cond, index=None):
    """(subject, [labels]) of an if's model test: equalities (`equalities`), a range `A >= X && A <= Y` (one label
    `X..Y`), or either joined by && to tests of other things, which only narrow it; else None."""
    cond = ' '.join(cond.split())
    while cond.startswith('(') and cond.endswith(')') and matching_paren(cond, 0) == len(cond) - 1:
        cond = cond[1:-1].strip()
    parts = [p.strip() for p in split_top(cond, '&&')]
    tests = [p for p in parts if mentions_model(p, index)]
    if len(parts) == 1 or len(split_top(cond, '||')) > 1:
        return equalities(cond, index)
    if len(tests) == 1:
        return model_test(tests[0], index)
    bounds = {}
    for part in tests:
        while part.startswith('(') and part.endswith(')') and matching_paren(part, 0) == len(part) - 1:
            part = part[1:-1].strip()
        m = re.fullmatch(r'(.+?)\s*(>=|<=)\s*(\w+(?:\s*\+\s*\d+)?)', part)
        s = subject(m.group(1), index) if m else None
        if s is None or m.group(2) in bounds or bounds.get('subject', s) != s:
            return None
        bounds[m.group(2)], bounds['subject'] = m.group(3), s
    if len(bounds) == 3:
        return bounds['subject'], [f"{bounds['>=']}..{bounds['<=']}"]
    return None


def mentions_model(text, index=None):
    """Whether a condition may test which model an object has, or the model index `index` itself. A worn item's type
    (`c->BodyPart[i].Type`, `c->Weapon[i].Type`) is not the model drawn: it is a test of other things."""
    text = re.sub(r'\b(?:BodyPart|Weapon)\s*\[[^\]]*\]\s*\.\s*Type\b', 'Item', text)
    if index and re.search(r'(?<![\w>.])' + re.escape(index) + r'\b', text):
        return True
    return re.search(r'(->|\.)(Type|MonsterIndex)\b', text) is not None


NO_CONDITION = ('no model condition in its function', 'no model condition around it')


def caller_context(code, closer, func, obj, depth=0):
    """The model condition of a function that has none of its own, from its callers: every call passes the object in
    `obj`'s place as a plain name, and runs under a condition on that name's type (or, a few calls up, its callers
    do). The function runs for the union of their labels. None when a use is not such a call."""
    head = header(code, func)
    m = re.search(r'(\w+)\s*\(', head)
    names = params(head)
    if not m or obj not in names or depth > 3:
        return None
    labels, calls = [], 0
    for use_path, use in uses(m.group(1)):
        use_code, use_closer = parsed(use_path)
        caller = function_start(use_code, use_closer, use.start())
        if not caller:
            continue  # the definition or a declaration
        if not re.match(r'\s*\(', use_code[use.end():]):
            return None  # passed as a function pointer, or stored
        open_at = use_code.index('(', use.end())
        args = [' '.join(a.split()) for a in split_args(use_code[open_at + 1:matching_paren(use_code, open_at)])]
        if len(args) != len(names) or not re.fullmatch(r'\w+', args[names.index(obj)]):
            return None
        arg = args[names.index(obj)]
        found = context(use_code, use_closer, use.start())
        if found[0] is None and found[1] in NO_CONDITION:
            found = caller_context(use_code, use_closer, caller, arg, depth + 1) or (None, '')
        if found[0] != 'type' or found[1] != arg:
            return None
        labels += found[2]
        calls += 1
    return ('type', obj, labels) if calls else None


def context(code, closer, at, index=None):
    """(kind, owner, labels) of the model condition a site runs under, or (None, why). With `index`, a test of that
    model index is a model condition too (owner '=index')."""
    stack = enclosing(code, closer, at)
    # A braceless if/else right before the site's statement.
    start = max(code.rfind(';', 0, at), code.rfind('{', 0, at), code.rfind('}', 0, at)) + 1
    statement = code[start:at]
    if re.search(r'\b(if|else)\b', statement) and mentions_model(statement, index):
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
            s = subject(cond, index)
            labels, why = case_group(code, closer, brace, at)
            if s is not None:
                if labels is None:
                    return None, why
                return s[0], s[1], labels
            continue
        if keyword == 'if':
            eq = model_test(cond, index)
            if eq is not None:
                return eq[0][0], eq[0][1], eq[1]
            if mentions_model(cond, index):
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

def object_of(path, code, closer, where, at, model_var):
    """The object whose model `model_var` is at `at` (`model_var = &Models[o->Type]` in its function, or a parameter
    every caller passes so), or None."""
    bound = binding(code, where, at, model_var)
    bm = re.fullmatch(r'&Models\[(\w+)->Type\]', bound or '')
    obj = bm.group(1) if bm else None
    if bound is None and model_var in params(header(code, where)):
        # A parameter: the object whose model every caller passes in it.
        obj = next((o for o in re.findall(r'\bOBJECT\s*\*\s*(\w+)\s*[,)]', header(code, where))
                    if model_of(path, code, closer, where, model_var, o)), None)
    return obj


def fixed_model_files(code, where, at, model_var, values, by_slot):
    """For `model_var = &Models[SLOT]` with a constant slot: (its files, None), or (None, why) when no file is known
    for the slot; None when model_var is not bound to a constant slot. No condition is needed: that model is drawn."""
    m = re.fullmatch(r'&Models\[([^\]]+)\]', binding(code, where, at, model_var) or '')
    value = evaluate(m.group(1), values) if m else None
    if value is None:
        return None
    if value in by_slot:
        return sorted(by_slot[value]), None
    return None, f'{m.group(1)}: no model file known for it'


def index_of(path, code, closer, where, at, model_var, values):
    """The model index `model_var` is the model of at `at`: Type for `model_var = &Models[Type]` with Type no constant,
    or for a parameter every caller passes so together with Type in the function's int parameter; else None."""
    bound = binding(code, where, at, model_var)
    m = re.fullmatch(r'&Models\[(\w+)\]', bound or '')
    if m:
        return m.group(1) if evaluate(m.group(1), values) is None else None
    if bound is None and model_var in params(header(code, where)):
        return next((i for i in re.findall(r'\bint\s+(\w+)\s*[,)=]', header(code, where))
                     if model_of(path, code, closer, where, model_var, i, pattern='&Models[{}]')), None)
    return None


_style_users = []


def style_files(path, code, closer, where):
    """A render style written in code (an entry `{"name", Function}` of a style table in its file, the function not
    called directly) draws the models of the items and effect types whose renderStyle names it: (their files, None)
    or (None, why); None for a function that is no such style."""
    m = re.search(r'(\w+)\s*\(', header(code, where)) if where else None
    if not m:
        return None
    if path not in _raw:
        _raw[path] = open(path, encoding='utf-8', errors='replace').read()
    entry = re.search(r'\{\s*"(\w+)"\s*,\s*' + re.escape(m.group(1)) + r'\s*\}', _raw[path])
    if not entry:
        return None
    for use_path, use in uses(m.group(1)):
        use_code, use_closer = parsed(use_path)
        if function_start(use_code, use_closer, use.start()) and re.match(r'\s*\(', use_code[use.end():]):
            return None  # called directly too: its models are not only the style's
    if not _style_users:
        import look_parts
        _style_users.append(look_parts.find_users())
    files = {file for _, file, _ in _style_users[0].get(('renderStyle', entry.group(1)), [])}
    if not files or None in files:
        return None, f'render style {entry.group(1)}: no model, or one without a file, draws it'
    return sorted(files), None


def draw_files(path, code, closer, where, at, model_var, values, by_slot, by_monster):
    """(the model files `model_var` can be at `at`, None), or (None, why): the model of an object (object_of) under
    its condition, a constant slot's, the model of an index under a condition on it, or a code render style's."""
    obj = object_of(path, code, closer, where, at, model_var)
    if obj is not None:
        return site_files(path, code, closer, where, at, obj, values, by_slot, by_monster)
    fixed = fixed_model_files(code, where, at, model_var, values, by_slot)
    if fixed is not None:
        return fixed
    index = index_of(path, code, closer, where, at, model_var, values)
    if index is not None:
        return site_files(path, code, closer, where, at, '=' + index, values, by_slot, by_monster)
    style = style_files(path, code, closer, where)
    if style is not None:
        return style
    return None, f'{model_var} is not &Models[o->Type] in its function'


def site_files(path, code, closer, where, at, obj, values, by_slot, by_monster):
    """(the model files a draw of obj's model at `at` can reach, None), or (None, why) when the code doesn't show
    them: the models of the condition around it (or its callers'), each model's file, map objects per world. An obj
    '=Type' is the model of the index Type: the condition tests Type itself."""
    index = obj[1:] if obj.startswith('=') else None
    found = context(code, closer, at, index)
    if found[0] is None and found[1] in NO_CONDITION and index is None:
        found = caller_context(code, closer, where, obj) or found
    if found[0] is None:
        return None, found[1]
    kind, subject_owner, labels = found
    if kind == 'type' and subject_owner not in (obj,):
        drawn = f'&Models[{obj[1:]}]' if obj.startswith('=') else f"{obj}'s model"
        return None, f'the condition tests {subject_owner}, the draw is of {drawn}'
    if kind == 'monster':
        bound = binding(code, where, at, obj)
        if bound != f'&{subject_owner}->Object' and not (
                bound is None and model_of(path, code, closer, where, obj, subject_owner, pattern='&{}->Object')):
            return None, f'{obj} is not &{subject_owner}->Object'
    files = set()
    worlds = None
    expanded = []
    for label in labels:
        low, _, high = label.partition('..')
        first, last = evaluate(low, values), evaluate(high, values) if high else None
        if high and first is not None and last is not None:
            expanded += [str(v) for v in range(first, last + 1)]
        else:
            expanded.append(label)
    if kind == 'type':
        live = [label for label in expanded
                if evaluate(label, values) is None or not empty_slot(evaluate(label, values), values, by_slot)]
        expanded = live or expanded
    for label in expanded:
        value = evaluate(label, values)
        table = by_slot if kind == 'type' else by_monster
        if value is not None and value not in table and kind == 'type':
            # A map object: its file is the world's numbered object, for each world the site can run in.
            worlds = worlds_around(code, closer, at, values) if worlds is None else worlds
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
        return None, why
    if None in files:
        return None, f'{"/".join(labels)}: a model of it has no file'
    return sorted(files), None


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
            files, why = site_files(path, code, closer, where, m.start(), owner, values, by_slot, by_monster)
        else:
            model_var = owner
            files, why = draw_files(path, code, closer, where, m.start(), owner, values, by_slot, by_monster)
        if files is None:
            yield m, line, None, why
            continue
        name, why = name_for('mesh' if field in ('RenderMesh', 'StreamMesh') else 'bone', number, sorted(files))
        yield m, line, (name, model_var) if name else None, why or ''


def lacking_models(name, named):
    """The files of named ([(file, its part or bone names)]) that lack name though they have as many as the lowest
    place name has on the others: a model with fewer never had one there, and nothing was drawn on it by number
    either. With no file that has it, all lack it."""
    at = [own.index(name) for _, own in named if name in own]
    return [f for f, own in named if name not in own and (not at or len(own) > min(at))]


NAMED = re.compile(r'\b(\w+)->(FindMesh|FindBoneOrRoot)\s*\(\s*"([^"\\]*)"\s*\)')


def verify(path, values, by_slot, by_monster):
    """(line, call, name, files that lack it, files) of each FindMesh("x") / FindBoneOrRoot("x") in a source file
    whose models are known (site_files) and some of which have no such part or bone, though they have as many as the
    place the name has on the others. A draw whose models all lack the name draws nothing; one where only some lack
    it draws nothing on those: a renamed part, or a remaster that dropped it."""
    text = open(path, encoding='utf-8', errors='replace', newline='').read()
    code, source = code_and_source(text)
    closer = blocks(code)
    for m in NAMED.finditer(source):
        if code[m.start():m.end(1)] != m.group(1):
            continue  # in a comment
        where = function_start(code, closer, m.start())
        files, _ = draw_files(path, code, closer, where, m.start(), m.group(1), values, by_slot, by_monster)
        if not files:
            continue
        kind = 0 if m.group(2) == 'FindMesh' else 1
        named = [(f, names[kind]) for f, names in ((f, model_names(f)) for f in files) if names is not None]
        lacking = lacking_models(m.group(3), named)
        if lacking:
            yield code.count('\n', 0, m.start()) + 1, m.group(2), m.group(3), lacking, files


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
    assert context(code, closer, at[1]) == ('type', 'o', ['MODEL_C', 'MODEL_D']), context(code, closer, at[1])
    assert context(code, closer, at[2]) == ('type', 'o', ['MODEL_E', 'MODEL_F']), context(code, closer, at[2])
    assert context(code, closer, at[3])[0] is None, context(code, closer, at[3])
    assert context(code, closer, at[4]) == ('type', 'o', ['MODEL_I']), context(code, closer, at[4])
    assert context(code, closer, at[5]) == ('type', 'o', ['MODEL_H']), context(code, closer, at[5])
    cases = code_only("""
void Draw(OBJECT* o)
{
    switch (o->Type)
    {
    case MODEL_A:
    {
        Y();
        return;
    }
    case MODEL_B:
        if (o->Live)
            break;
    case MODEL_C:
    {
        X(o->BoneTransform[1]);
        break;
    }
    case MODEL_D:
        if (o->Live) { return; }
    case MODEL_E:
        X(o->BoneTransform[2]);
        break;
    default:
        Y();
    case MODEL_F:
        X(o->BoneTransform[3]);
        break;
    }
    if ((o->Type >= MODEL_A && o->Type <= MODEL_C) && o->Live) { X(o->BoneTransform[4]); }
    if (WorldActive == WD_A && o->Type == MODEL_G) { X(o->BoneTransform[5]); }
    if (o->Type == MODEL_G || o->Live && o->Type == MODEL_H) { X(o->BoneTransform[6]); }
    if (c->BodyPart[BODYPART_BOOTS].Type == MODEL_I && o->Type == MODEL_J + MONSTER_K) { X(o->BoneTransform[7]); }
}
""")
    closer = blocks(cases)
    at = [m.start() for m in SITE.finditer(cases)]
    assert context(cases, closer, at[0]) == ('type', 'o', ['MODEL_B', 'MODEL_C']), context(cases, closer, at[0])
    assert context(cases, closer, at[1]) == ('type', 'o', ['MODEL_D', 'MODEL_E']), context(cases, closer, at[1])
    assert context(cases, closer, at[2]) == (None, 'a default label falls through into it'), context(cases, closer, at[2])
    assert context(cases, closer, at[3]) == ('type', 'o', ['MODEL_A..MODEL_C']), context(cases, closer, at[3])
    assert context(cases, closer, at[4]) == ('type', 'o', ['MODEL_G']), context(cases, closer, at[4])
    assert context(cases, closer, at[5])[0] is None, context(cases, closer, at[5])
    assert context(cases, closer, at[6]) == ('type', 'o', ['MODEL_J + MONSTER_K']), context(cases, closer, at[6])
    fixed = code_only("void F(OBJECT* o) { BMD* b = &Models[MODEL_X + 1]; BMD* c = &Models[o->Type]; X(); }")
    assert fixed_model_files(fixed, 0, len(fixed) - 5, 'b', {'MODEL_X': 4}, {5: {'x.glb'}}) == (['x.glb'], None)
    assert fixed_model_files(fixed, 0, len(fixed) - 5, 'b', {'MODEL_X': 5}, {5: {'x.glb'}})[0] is None
    assert fixed_model_files(fixed, 0, len(fixed) - 5, 'c', {'MODEL_X': 4}, {5: {'x.glb'}}) is None
    indexed = code_only("void F(BMD* b, OBJECT* o, int Type) { BMD* c = &Models[Type]; BMD* d = &Models[MODEL_X]; "
                        "if (Type == MODEL_A && b->NumMeshs) { X(); } else if (o->Type == MODEL_B) { Y(); } Z(); }")
    indexed_closer = blocks(indexed)
    assert context(indexed, indexed_closer, indexed.index('X()'), 'Type') == ('type', '=Type', ['MODEL_A'])
    assert context(indexed, indexed_closer, indexed.index('Y()'), 'Type') == ('type', 'o', ['MODEL_B'])
    assert context(indexed, indexed_closer, indexed.index('X()'))[0] is None
    assert mentions_model('Type == MODEL_A', 'Type') and not mentions_model('Type == MODEL_A')
    assert not mentions_model('c->SubType == MODEL_A', 'Type') and not mentions_model('MyType == MODEL_A', 'Type')
    assert index_of('', indexed, None, 0, indexed.index('Z()'), 'c', {'MODEL_X': 4}) == 'Type'
    assert index_of('', indexed, None, 0, indexed.index('Z()'), 'd', {'MODEL_X': 4}) is None
    assert guarded_returns('if (A) { return true; } else if (B) return true; return false;') == ['A', 'B']
    assert guarded_returns('if (A) { return true; } Y(); return false;') is None
    assert empty_slot(5, {'MODEL_MONSTER01': 3, 'MODEL_MONSTER_END': 9}, {4: {'f.glb'}})
    assert not empty_slot(4, {'MODEL_MONSTER01': 3, 'MODEL_MONSTER_END': 9}, {4: {'f.glb'}})
    assert not empty_slot(10, {'MODEL_MONSTER01': 3, 'MODEL_MONSTER_END': 9}, {})
    short, long_, renamed = ('a', ['body']), ('b', ['body', 'glow']), ('c', ['body', 'shine'])
    assert lacking_models('glow', [short, long_]) == []  # a has no part 1: nothing drew there
    assert lacking_models('glow', [long_, renamed]) == ['c']  # c has a part 1 under another name
    assert lacking_models('gone', [short, long_]) == ['a', 'b']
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
    assert none_of('false == (WorldActive == WD_B)', w) == {5}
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
    does not. caller_context: a helper called under two case groups takes both; one also called with no condition,
    or with another object, takes none."""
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
void Helper(CHARACTER* c, OBJECT* o) { X(o->BoneTransform[3]); }
void Loose(OBJECT* o) { X(o->BoneTransform[4]); }
void Wrong(OBJECT* o) { X(o->BoneTransform[5]); }
void Caller(CHARACTER* c, OBJECT* o, OBJECT* p)
{
    switch (o->Type)
    {
    case MODEL_A:
        Helper(c, o);
        Wrong(p);
        break;
    case MODEL_B:
    case MODEL_C:
        Helper(c, o);
        Loose(o);
        break;
    }
    Loose(o);
}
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
        helper, loose, wrong = (function_start(code, closer, code.index(f'o->BoneTransform[{n}]')) for n in (3, 4, 5))
        found = caller_context(code, closer, helper, 'o')
        assert found == ('type', 'o', ['MODEL_A', 'MODEL_B', 'MODEL_C']), found
        assert caller_context(code, closer, loose, 'o') is None
        assert caller_context(code, closer, wrong, 'o') is None
    finally:
        _sources = saved
        for name in fake:
            path = os.path.join(ROOT, name)
            _raw.pop(path, None)
            _files.pop(os.path.normcase(os.path.abspath(path)), None)
        _uses.clear()
        _model_of.clear()


def main(argv):
    if argv[:1] == ['verify'] and len(argv) == 1:
        # Every source file that names a part or bone.
        argv = argv + sorted(p for p in sources() if p.endswith('.cpp') and re.search(
            r'(FindMesh|FindBoneOrRoot)\s*\(\s*"', open(p, encoding='utf-8', errors='replace').read()))
    if len(argv) < 2 or argv[0] not in ('report', 'write', 'verify'):
        print(__doc__)
        return 2
    self_check()
    values = enum_values()
    by_slot, by_monster = model_files(values)
    if argv[0] == 'verify':
        lacking = 0
        for path in argv[1:]:
            for line, call, name, missing, files in verify(path, values, by_slot, by_monster):
                lacking += 1
                print(f'{path}:{line}: {call}("{name}") is not on {", ".join(missing)} (of {len(files)} models)')
        print(f'{lacking} named draws miss a model they reach')
        return 1 if lacking else 0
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
