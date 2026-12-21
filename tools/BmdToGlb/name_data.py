"""Names the meshes and bones that the shipped data gives by number (docs/glb-models.md, "Part names and roles").

  python -I tools/BmdToGlb/name_data.py report     # what would change, and the numbers that stay, with why
  python -I tools/BmdToGlb/name_data.py write      # changes the files
  python -I tools/BmdToGlb/name_data.py check      # fails while a number could be a name (ctest)

A number becomes a name only when, on every model that uses the value, the name is the part (the glTF material
of the model's mesh at that number) or the bone (the skin's joint at that number), and no other mesh or bone of the
model has that name: so the game resolves the name to exactly the number it read before. Otherwise the number stays
and the report says why. Values below 0 (none, every mesh) are words or numbers that are not meshes, and stay.

Only the number tokens change: the files keep the format the game writes them in. Re-runnable.
"""
import json, os, struct, sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import look_parts

DATA = look_parts.DATA
MAX_VERTICES = 15000  # MAX_VERTICES (ZzzBMD.h): a primitive above it is split into several meshes.
RESERVED = {'none', 'all', 'allEvenHidden'}


# ---------------------------------------------------------------- JSON with the place of each value

def scan(text):
    """{path: (start, end)} of every number in `text`; a path is a tuple of keys and indices."""
    spans = {}
    pos = 0

    def ws():
        nonlocal pos
        while pos < len(text) and text[pos] in ' \t\r\n':
            pos += 1

    def string():
        nonlocal pos
        start = pos
        pos += 1
        while text[pos] != '"':
            pos += 2 if text[pos] == '\\' else 1
        pos += 1
        return json.loads(text[start:pos])

    def value(path):
        nonlocal pos
        ws()
        c = text[pos]
        if c == '{':
            pos += 1
            ws()
            if text[pos] == '}':
                pos += 1
                return
            while True:
                ws()
                key = string()
                ws()
                pos += 1  # ':'
                value(path + (key,))
                ws()
                if text[pos] == ',':
                    pos += 1
                    continue
                pos += 1  # '}'
                return
        if c == '[':
            pos += 1
            ws()
            if text[pos] == ']':
                pos += 1
                return
            i = 0
            while True:
                value(path + (i,))
                i += 1
                ws()
                if text[pos] == ',':
                    pos += 1
                    continue
                pos += 1  # ']'
                return
        if c == '"':
            string()
            return
        start = pos
        while pos < len(text) and text[pos] not in ',]} \t\r\n':
            pos += 1
        token = text[start:pos]
        if token not in ('true', 'false', 'null'):
            spans[path] = (start, pos)

    value(())
    return spans


def replace(text, spans, changes):
    """`text` with the numbers at the paths of `changes` written as the names."""
    for path, name in sorted(changes.items(), key=lambda item: spans[item[0]][0], reverse=True):
        start, end = spans[path]
        text = text[:start] + json.dumps(name, ensure_ascii=False) + text[end:]
    return text


def get(document, path):
    for key in path:
        document = document[key]
    return document


# ---------------------------------------------------------------- the names of a model

_models = {}


def model_names(file):
    """(part names by mesh, bone names by bone) of a model file, or None when it can't be read or is split."""
    if file in _models:
        return _models[file]
    path = os.path.normpath(os.path.join(DATA, '..', file.replace('\\', '/')))
    result = None
    if os.path.exists(path) and path.endswith('.glb'):
        data = open(path, 'rb').read()
        length = struct.unpack_from('<I', data, 12)[0]
        doc = json.loads(data[20:20 + length])
        meshes = doc.get('meshes') or []
        if meshes:
            primitives = meshes[0]['primitives']
            split = any(doc['accessors'][p['attributes']['POSITION']]['count'] > MAX_VERTICES for p in primitives)
            if not split:
                parts = [doc['materials'][p['material']].get('name', '') if 'material' in p else '' for p in primitives]
                skins = doc.get('skins') or []
                bones = [doc['nodes'][j].get('name', '') for j in skins[0]['joints']] if skins else []
                result = (parts, bones)
    _models[file] = result
    return result


def name_for(kind, number, files):
    """The name that stands for `number` on every model of `files`, or (None, why)."""
    if not files:
        return None, 'no model uses it'
    names = set()
    for file in files:
        names_of = model_names(file)
        if names_of is None:
            return None, f'{file} not readable as one mesh per primitive'
        own = names_of[0] if kind == 'mesh' else names_of[1]
        if number >= len(own):
            continue  # the model has no such mesh or bone: nothing is drawn there, by number or by name
        name = own[number]
        if not name or name in RESERVED or name.isdigit():
            return None, f'{file}: {kind} {number} has no usable name ({name!r})'
        if own.count(name) != 1:
            return None, f'{file}: {name!r} names more than one {kind}'
        names.add(name)
    if not names:
        return None, f'no model has {kind} {number}'
    if len(names) > 1:
        return None, f'the models name it differently: {sorted(names)}'
    return names.pop(), None


# ---------------------------------------------------------------- the values data names meshes and bones by

MESH_SINGLE = ('glowMesh', 'hiddenMesh', 'scrollingMesh')


def look_fields(look):
    """(path in the look, kind) of each value of a look that is a mesh or a bone; lists give each entry."""
    out = []

    def single(path, value, kind):
        if isinstance(value, dict) and 'eachItem' in value:
            if 'default' in value:
                single(path + ('default',), value['default'], kind)
            return
        if isinstance(value, list):
            for i, entry in enumerate(value):
                single(path + (i,), entry, kind)
            return
        out.append((path, kind))

    for i, layer in enumerate(look.get('layers', [])):
        meshes = layer.get('meshes')
        if isinstance(meshes, dict) and 'allBut' in meshes:
            single(('layers', i, 'meshes', 'allBut'), meshes['allBut'], 'mesh')
        elif isinstance(meshes, (list, dict)):
            single(('layers', i, 'meshes'), meshes, 'mesh')
        for key in ('glowMesh', 'scrollingMesh'):
            if key in layer:
                single(('layers', i, key), layer[key], 'mesh')
        if 'hiddenMesh' in layer.get('onlyWhen', {}):
            single(('layers', i, 'onlyWhen', 'hiddenMesh'), layer['onlyWhen']['hiddenMesh'], 'mesh')
    for key in MESH_SINGLE:
        if key in look.get('itemValuesAfter', {}):
            single(('itemValuesAfter', key), look['itemValuesAfter'][key], 'mesh')
    for i, entry in enumerate(look.get('valuesBefore', [])):
        for key in MESH_SINGLE:
            if key in entry:
                single(('valuesBefore', i, key), entry[key], 'mesh')
        if 'hiddenMesh' in entry.get('onlyWhen', {}):
            single(('valuesBefore', i, 'onlyWhen', 'hiddenMesh'), entry['onlyWhen']['hiddenMesh'], 'mesh')
    for i, entry in enumerate(look.get('onBones', [])):
        if 'bones' in entry:
            single(('onBones', i, 'bones'), entry['bones'], 'bone')
        if 'between' in entry:
            single(('onBones', i, 'between'), entry['between'], 'bone')
        if 'awayFrom' in entry:
            single(('onBones', i, 'awayFrom'), entry['awayFrom'], 'bone')
        for j, thing in enumerate(entry.get('things', [])):
            if 'awayFrom' in thing:
                single(('onBones', i, 'things', j, 'awayFrom'), thing['awayFrom'], 'bone')
    return out


def each_item_kinds(look):
    """{item value name: kind} of the look's fields that each item sets and that are meshes or bones."""
    kinds = {}

    def visit(value, kind):
        if isinstance(value, dict) and 'eachItem' in value:
            kinds[value['eachItem']] = kind

    for path, kind in look_fields(look):
        # look_fields gives the default's path for an each-item field; the field is one level up.
        if path and path[-1] == 'default':
            visit(get(look, path[:-1]), kind)
    for i, layer in enumerate(look.get('layers', [])):
        for key in ('meshes', 'glowMesh', 'scrollingMesh'):
            visit(layer.get(key), 'mesh')
    for entry in look.get('valuesBefore', []):
        for key in MESH_SINGLE:
            visit(entry.get(key), 'mesh')
    for key in MESH_SINGLE:
        visit(look.get('itemValuesAfter', {}).get(key), 'mesh')
    return kinds


KEPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kept_numbers.json')
# Why a number stays that the check lets through: nothing is drawn there by number or by name, or no model was found.
HARMLESS = ('no model has', 'no model uses it')


class Plan:
    def __init__(self):
        self.changes = defaultdict(dict)  # file -> {path: name}
        self.kept = []  # (file, path, number, why, owner): owner is the look's name, if any
        self.allowed = {(k['file'], k['look']) for k in json.load(open(KEPT, encoding='utf-8'))['kept']}

    def offer(self, file, path, value, kind, models, owner=None):
        if not isinstance(value, int) or isinstance(value, bool) or value < 0:
            return
        name, why = name_for(kind, value, models)
        if name is None:
            self.kept.append((file, path, value, why, owner))
        else:
            self.changes[file][path] = name

    def unexplained(self):
        """The kept numbers the check fails on: neither harmless nor listed in kept_numbers.json."""
        return [k for k in self.kept if not k[3].startswith(HARMLESS) and (k[0], k[4]) not in self.allowed]


def plan_looks(plan):
    users = look_parts.find_users()
    item_files = sorted(os.path.relpath(f, DATA).replace('\\', '/')
                        for f in __import__('glob').glob(os.path.join(DATA, 'Items/Models/Group*.json')))
    shared = {m['name']: m['file'] for m in look_parts.load(os.path.join(DATA, 'Items/Models/SharedModels.json'))
              ['models']}
    # The values each item sets for its looks: {(kind, look): {item label: (file, index, key, values)}}.
    item_values = defaultdict(dict)
    for rel in item_files:
        group = look_parts.load(os.path.join(DATA, rel))
        for index, model in enumerate(group['models']):
            label = f"item {group['group']},{model['number']}"
            model_file = model.get('file') or shared.get(model.get('model', ''))
            for kind, look_key, values_key in (('renderStyle', 'renderStyle', 'renderStyleValues'),
                                               ('effect', 'effect', 'effectValues')):
                if model.get(look_key) and model.get(values_key):
                    item_values[(kind, model[look_key])][label] = (rel, index, values_key, model[values_key],
                                                                   model_file)
    for kind, rel in (('renderStyle', 'Effects/RenderStyles.json'), ('effect', 'Effects/Effects.json')):
        looks = look_parts.load(os.path.join(DATA, rel))['looks']
        for index, look in enumerate(looks):
            look_users = users.get((kind, look['name']), [])
            own = item_values.get((kind, look['name']), {})
            for path, value_kind in look_fields(look):
                files = [file for label, file, _ in look_users if file]
                if path[-1] == 'default' or (len(path) > 1 and path[-2] == 'default'):
                    # A default is drawn by the users that set no value of their own.
                    field = get(look, path[:path.index('default')])
                    setters = {label for label, entry in own.items() if field['eachItem'] in entry[3]}
                    files = [file for label, file, _ in look_users if file and label not in setters]
                plan.offer(rel, ('looks', index) + path, get(look, path), value_kind, files, look['name'])
            kinds = each_item_kinds(look)
            for label, (item_rel, item_index, values_key, values, model_file) in own.items():
                for name, value in values.items():
                    if name not in kinds:
                        continue
                    base = ('models', item_index, values_key, name)
                    entries = [(base + (i,), v) for i, v in enumerate(value)] if isinstance(value, list) else [(base, value)]
                    for path, v in entries:
                        plan.offer(item_rel, path, v, kinds[name], [model_file] if model_file else [])


def build_plan():
    plan = Plan()
    plan_looks(plan)
    return plan


def main(argv):
    if not argv or argv[0] not in ('report', 'write', 'check'):
        print(__doc__)
        return 2
    plan = build_plan()
    count = sum(len(c) for c in plan.changes.values())
    if argv[0] == 'report':
        for file, changes in sorted(plan.changes.items()):
            print(f'{file}: {len(changes)} names')
        print(f'{count} numbers to names; {len(plan.kept)} numbers stay:')
        for file, path, number, why, owner in plan.kept:
            listed = ' (kept_numbers.json)' if (file, owner) in plan.allowed else ''
            print(f'  {file} {"/".join(map(str, path))} = {number}: {why}{listed}')
        return 0
    if argv[0] == 'check':
        for file, changes in sorted(plan.changes.items()):
            for path, name in sorted(changes.items(), key=str):
                print(f'{file} {"/".join(map(str, path))}: a number where the name {name!r} stands', file=sys.stderr)
        unexplained = plan.unexplained()
        for file, path, number, why, _ in unexplained:
            print(f'{file} {"/".join(map(str, path))} = {number}: {why}; name it, or list why in kept_numbers.json',
                  file=sys.stderr)
        print(f'{count} numbers could be names; {len(plan.kept)} stay, {len(unexplained)} without a reason '
              '(name_data.py report says why)')
        return 1 if count or unexplained else 0
    for file, changes in sorted(plan.changes.items()):
        path = os.path.join(DATA, file)
        text = open(path, encoding='utf-8', newline='').read()
        spans = scan(text)
        new = replace(text, spans, changes)
        # The change keeps the document: only the named values differ.
        before, after = json.loads(text), json.loads(new)
        for p, name in changes.items():
            assert get(after, p) == name and isinstance(get(before, p), int)
        open(path, 'w', encoding='utf-8', newline='').write(new)
        print(f'{file}: {len(changes)} names')
    print(f'{count} numbers to names; {len(plan.kept)} stay')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
