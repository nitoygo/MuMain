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
                joints = skins[0]['joints'] if skins else []
                children = {c for j in joints for c in doc['nodes'][j].get('children', [])}  # a joint's parent is a joint
                # A root joint named dummy<i> is BMD bone i's placeholder: the game gives it no name (GlbLoader), so None.
                bones = [None if j not in children and doc['nodes'][j].get('name', '') == f'dummy{i}'
                         else doc['nodes'][j].get('name', '') for i, j in enumerate(joints)]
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
        if name is None:
            return None, f'a dummy bone, which only its number reaches ({file})'
        if not name or name in RESERVED or name.isdigit():
            return None, f'{file}: {kind} {number} has no usable name ({name!r})'
        if own.count(name) != 1:
            return None, f'{file}: {name!r} names more than one {kind}'
        names.add(name)
    if not names:
        return None, f'no model has {kind} {number}'
    if len(names) > 1:
        return None, f'the models name it differently: {sorted(names)}'
    name = names.pop()
    for file in files:
        own = model_names(file)[0 if kind == 'mesh' else 1]
        if number >= len(own) and name in own:
            return None, f'{file} has no {kind} {number} but has {name!r}: the name would draw there'
    return name, None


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
HARMLESS = ('no model has', 'no model uses it', 'a dummy bone')


class Plan:
    def __init__(self):
        self.changes = defaultdict(dict)  # file -> {path: name}
        self.kept = []  # (file, path, number, why, owner): owner is the look's name, if any
        self.allowed = {(k['file'], k['look']) for k in json.load(open(KEPT, encoding='utf-8'))['kept']}
        self.unknown = []  # (file, path, name, why): a name no model that uses the value has
        self.partly = []  # (file, path, name, models lacking it): a name some of its models lack (they draw nothing)

    def offer(self, file, path, value, kind, models, owner=None):
        if isinstance(value, str) and value not in RESERVED:
            self.verify(file, path, value, kind, models)
            return
        if not isinstance(value, int) or isinstance(value, bool) or value < 0:
            return
        name, why = name_for(kind, value, models)
        if name is None:
            self.kept.append((file, path, value, why, owner))
        else:
            self.changes[file][path] = name

    def verify(self, file, path, name, kind, models):
        """A name must be a part or bone of a model that uses it: else it names nothing anywhere (a typo, a renamed
        part)."""
        readable = [(m, model_names(m)) for m in models]
        readable = [(m, names[0] if kind == 'mesh' else names[1]) for m, names in readable if names is not None]
        if not readable:
            return
        lacking = [m for m, own in readable if name not in own]
        if len(lacking) == len(readable):
            self.unknown.append((file, path, name, f'no model that uses it has the {kind}'))
        elif lacking:
            self.partly.append((file, path, name, lacking))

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


def offer_list(plan, file, path, value, kind, models):
    """Each entry of a list, or the value alone."""
    if isinstance(value, list):
        for i, entry in enumerate(value):
            plan.offer(file, path + (i,), entry, kind, models)
    else:
        plan.offer(file, path, value, kind, models)


# The glow values of an item model that are meshes (Data/Items/Models/Group*.json, "glow").
ITEM_GLOW_MESHES = ('meshes', 'hiddenMesh', 'metalMeshes', 'glowAgainInWhite', 'shineMeshes', 'shineHiddenMesh',
                    'excellentMesh', 'excellentMeshes', 'excellentMeshWithoutSkin')
# Worn items hang on the character, the player model: their bones are its bones.
CHARACTER_MODEL = 'Data/Player/player.glb'


def plan_items(plan):
    shared_rel = 'Items/Models/SharedModels.json'
    shared_models = look_parts.load(os.path.join(DATA, shared_rel))['models']
    shared = {m['name']: m['file'] for m in shared_models}
    for index, model in enumerate(shared_models):
        offer_list(plan, shared_rel, ('models', index, 'noneBlendMeshes'), model.get('noneBlendMeshes'), 'mesh',
                   [model['file']])
    part_rel = 'Items/Models/PartModels.json'
    for index, model in enumerate(look_parts.load(os.path.join(DATA, part_rel))['partModels']):
        offer_list(plan, part_rel, ('partModels', index, 'noneBlendMeshes'), model.get('noneBlendMeshes'), 'mesh',
                   [model['file']] if model.get('file') else [])
    for full in sorted(__import__('glob').glob(os.path.join(DATA, 'Items/Models/Group*.json'))):
        rel = os.path.relpath(full, DATA).replace('\\', '/')
        for index, model in enumerate(look_parts.load(full)['models']):
            file = model.get('file') or shared.get(model.get('model', ''))
            files = [file] if file else []
            base = ('models', index)
            offer_list(plan, rel, base + ('noneBlendMeshes',), model.get('noneBlendMeshes'), 'mesh', files)
            for key in ITEM_GLOW_MESHES:
                offer_list(plan, rel, base + ('glow', key), (model.get('glow') or {}).get(key), 'mesh', files)
            if 'bone' in (model.get('worn') or {}):
                plan.offer(rel, base + ('worn', 'bone'), model['worn']['bone'], 'bone', [CHARACTER_MODEL])
            if isinstance(model.get('cloth'), list):
                for i, layer in enumerate(model['cloth']):
                    if 'bone' in layer:
                        plan.offer(rel, base + ('cloth', i, 'bone'), layer['bone'], 'bone', [CHARACTER_MODEL])


def plan_monsters(plan):
    models_rel = 'Monsters/Models.json'
    models = look_parts.load(os.path.join(DATA, models_rel))['models']
    slot_file = {m['slot']: m.get('file') for m in models}
    for index, model in enumerate(models):
        files = [model['file']] if model.get('file') else []
        base = ('models', index)
        plan.offer(models_rel, base + ('headBone',), model.get('headBone'), 'bone', files)
        offer_list(plan, models_rel, base + ('linkBones',), model.get('linkBones'), 'bone', files)
        for name, bone in (model.get('namedBones') or {}).items():
            plan.offer(models_rel, base + ('namedBones', name), bone, 'bone', files)
        plan.offer(models_rel, base + ('streamMesh',), model.get('streamMesh'), 'mesh', files)
        offer_list(plan, models_rel, base + ('noneBlendMeshes',), model.get('noneBlendMeshes'), 'mesh', files)

    monsters_rel = 'Monsters/Monsters.json'

    def setup(path, entry, files):
        for key in ('glowMesh', 'hiddenMesh'):
            plan.offer(monsters_rel, path + (key,), entry.get(key), 'mesh', files)
        for i, effect in enumerate(entry.get('spawnEffects') or []):
            plan.offer(monsters_rel, path + ('spawnEffects', i, 'bone'), effect.get('bone'), 'bone', files)
            offer_list(plan, monsters_rel, path + ('spawnEffects', i, 'eyes'), effect.get('eyes'), 'bone', files)

    for g, group in enumerate(look_parts.load(os.path.join(DATA, monsters_rel))['monsters']):
        group_model = group.get('model')
        numbers = group.get('numbers', [])
        # A group's values are every number's, each on its own model, and the group's variants' too.
        number_models = [n.get('model', group_model) for n in numbers]
        group_files = sorted({slot_file.get(m) for m in number_models if slot_file.get(m)})
        setup(('monsters', g), group, group_files)
        for kind in ('randomVariants', 'mapVariants'):
            for v, variant in enumerate(group.get(kind, [])):
                model = variant.get('model')
                files = [slot_file[model]] if model in slot_file else group_files
                setup(('monsters', g, kind, v), variant, files)
        for n, number in enumerate(numbers):
            model = number.get('model', group_model)
            files = [slot_file[model]] if slot_file.get(model) else []
            setup(('monsters', g, 'numbers', n), number, files)
            for kind in ('randomVariants', 'mapVariants'):
                for v, variant in enumerate(number.get(kind, [])):
                    vmodel = variant.get('model', model)
                    vfiles = [slot_file[vmodel]] if slot_file.get(vmodel) else []
                    setup(('monsters', g, 'numbers', n, kind, v), variant, vfiles)


def plan_effect_types(plan):
    rel = 'Effects/EffectTypes.json'
    files_of = look_parts.effect_model_files()
    for index, effect in enumerate(look_parts.load(os.path.join(DATA, rel))['types']):
        file = files_of.get(effect.get('code', ''))
        files = [file] if file else []
        create = effect.get('create') or {}
        for key in ('hiddenMesh', 'blendMesh'):
            plan.offer(rel, ('types', index, 'create', key), create.get(key), 'mesh', files)
        for v, variant in enumerate(create.get('variants') or []):
            for key in ('hiddenMesh', 'blendMesh'):
                plan.offer(rel, ('types', index, 'create', 'variants', v, key), variant.get(key), 'mesh', files)


def build_plan():
    plan = Plan()
    plan_looks(plan)
    plan_items(plan)
    plan_monsters(plan)
    plan_effect_types(plan)
    return plan


def self_check():
    """name_for's refusals on made-up models (the check runs it first)."""
    saved = dict(_models)
    try:
        _models.update({'a': (['body', 'glow'], ['root', None]), 'b': (['glow'], ['root'])})
        # Mesh 1 draws nothing on b; 'glow' would draw b's mesh 0 there.
        assert name_for('mesh', 1, ['a', 'b'])[0] is None
        assert name_for('mesh', 1, ['a']) == ('glow', None)
        # A dummy bone has no name the game finds.
        assert name_for('bone', 1, ['a'])[1].startswith('a dummy bone')
    finally:
        _models.clear()
        _models.update(saved)


def main(argv):
    if not argv or argv[0] not in ('report', 'write', 'check'):
        print(__doc__)
        return 2
    if argv[0] == 'check':
        self_check()
    plan = build_plan()
    count = sum(len(c) for c in plan.changes.values())
    if argv[0] == 'report':
        for file, changes in sorted(plan.changes.items()):
            print(f'{file}: {len(changes)} names')
        print(f'{count} numbers to names; {len(plan.kept)} numbers stay:')
        for file, path, number, why, owner in plan.kept:
            listed = ' (kept_numbers.json)' if (file, owner) in plan.allowed else ''
            print(f'  {file} {"/".join(map(str, path))} = {number}: {why}{listed}')
        print(f'{len(plan.unknown)} names no model that uses them has; {len(plan.partly)} names some models lack:')
        for file, path, name, why in plan.unknown:
            print(f'  {file} {"/".join(map(str, path))} = {name!r}: {why}')
        for file, path, name, lacking in plan.partly:
            print(f'  {file} {"/".join(map(str, path))} = {name!r}: not on {", ".join(lacking)}')
        return 0
    if argv[0] == 'check':
        for file, changes in sorted(plan.changes.items()):
            for path, name in sorted(changes.items(), key=str):
                print(f'{file} {"/".join(map(str, path))}: a number where the name {name!r} stands', file=sys.stderr)
        unexplained = plan.unexplained()
        for file, path, name, why in plan.unknown:
            print(f'{file} {"/".join(map(str, path))} = {name!r}: {why}', file=sys.stderr)
        for file, path, number, why, _ in unexplained:
            print(f'{file} {"/".join(map(str, path))} = {number}: {why}; name it, or list why in kept_numbers.json',
                  file=sys.stderr)
        print(f'{count} numbers could be names; {len(plan.kept)} stay, {len(unexplained)} without a reason '
              '(name_data.py report says why)')
        print(f'{len(plan.unknown)} names no model has; {len(plan.partly)} names some of their models lack')
        return 1 if count or unexplained or plan.unknown else 0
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
