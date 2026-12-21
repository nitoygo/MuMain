"""Where the mesh numbers of the looks land: for each look (Data/Effects/RenderStyles.json, Effects.json), the models
that use it (items, part models, monster models and monsters, effect types) and the part each mesh number is on in
each model.

  python -I tools/BmdToGlb/look_parts.py [report.json]

A number is "one model" when one model uses the look, "agree" when every model has the same part there, "conflict"
when the parts differ: those need one role name (Data/Models/PartRoles.json) on every model before the look can name
the part. "unused": no model found. Reads only; the JSON report lists every number.
"""
import glob
import json
import os
import re
import struct
import sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(ROOT, 'src', 'bin', 'Data')


def load(path):
    with open(path, encoding='utf-8') as f:
        return json.load(f)


_parts_cache = {}


def parts_of(rel):
    """Material names of the first mesh of a GLB (one per BMD mesh), or None."""
    path = os.path.join(DATA, '..', rel.replace('\\', '/')) if not rel.startswith('Data') else os.path.join(DATA, '..', rel)
    path = os.path.normpath(path)
    if path in _parts_cache:
        return _parts_cache[path]
    result = None
    if os.path.exists(path):
        b = open(path, 'rb').read()
        n = struct.unpack_from('<I', b, 12)[0]
        j = json.loads(b[20:20 + n])
        mats = j.get('materials', [])
        if j.get('meshes'):
            result = [mats[p['material']].get('name', '') if 'material' in p else '' for p in j['meshes'][0]['primitives']]
    _parts_cache[path] = result
    return result


def effect_model_files():
    """{code symbol: model file} of the effect models, which the code names (ZzzOpenData.cpp, AccessModel)."""
    code = open(os.path.join(ROOT, 'src/source/Engine/Object/ZzzOpenData.cpp'), encoding='utf-8', errors='replace').read()
    access = {}
    for mm in re.finditer(r'AccessModel\((MODEL_\w+),\s*L"([^"]+)",\s*L"([^"]+)"(?:,\s*(\d+))?\)', code):
        sym, folder, name, num = mm.groups()
        access[sym] = folder.replace('\\\\', '/').replace('\\', '/') + name + (f'{int(num):02d}' if num else '') + '.glb'
    return access


def find_users():
    """(kind, look) -> [(user, model file, meshNames)]: every model that draws each look."""
    users = defaultdict(list)
    shared = {m['name']: m['file']
              for m in load(os.path.join(DATA, 'Items/Models/SharedModels.json'))['models']}
    for f in glob.glob(os.path.join(DATA, 'Items/Models/Group*.json')):
        g = load(f)
        for m in g['models']:
            file = m.get('file') or shared.get(m.get('model', ''))
            for kind in ('renderStyle', 'effect'):
                if m.get(kind):
                    users[(kind, m[kind])].append((f"item {g['group']},{m['number']}", file, m.get('meshNames')))
    for m in load(os.path.join(DATA, 'Items/Models/PartModels.json'))['partModels']:
        if m.get('renderStyle'):
            users[('renderStyle', m['renderStyle'])].append((f"part {m['name']}", m.get('file'), None))
    models = load(os.path.join(DATA, 'Monsters/Models.json'))['models']
    for m in models:
        for kind in ('renderStyle', 'effect'):
            if m.get(kind):
                users[(kind, m[kind])].append((f"monster {m['slot']}", m.get('file'), None))
    slot_file = {m['slot']: m.get('file') for m in models}

    def monster_users(entry, model, label):
        for kind in ('renderStyle', 'effect'):
            if entry.get(kind) and entry[kind] != 'none':
                users[(kind, entry[kind])].append((label, slot_file.get(model), None))

    for g in load(os.path.join(DATA, 'Monsters/Monsters.json'))['monsters']:
        for n in g.get('numbers', []):
            model = n.get('model', g.get('model'))
            merged = {k: n.get(k, g.get(k)) for k in ('renderStyle', 'effect')}
            monster_users(merged, model, f"monster {n.get('number')}")
            # Random variants and the looks a monster has on some maps.
            for v in (n.get('randomVariants', []) + g.get('randomVariants', []) + n.get('mapVariants', []) +
                      g.get('mapVariants', [])):
                monster_users({k: v.get(k, merged[k]) for k in merged}, v.get('model', model),
                              f"monster {n.get('number')} variant")
    access = effect_model_files()
    for t in load(os.path.join(DATA, 'Effects/EffectTypes.json'))['types']:
        if t.get('renderStyle'):
            users[('renderStyle', t['renderStyle'])].append((f"effectType {t['name']}", access.get(t.get('code', '')), None))
    return users


def mesh_picks(look):
    """(field, number) for every mesh number the look names."""
    picks = []

    def single(field, v):
        if isinstance(v, int) and v >= 0:
            picks.append((field, v))

    def values(field, vals):
        for k in ('glowMesh', 'hiddenMesh', 'scrollingMesh'):
            if k in vals:
                single(f'{field}.{k}', vals[k])
    for i, layer in enumerate(look.get('layers', [])):
        f = f'layers[{i}]'
        ms = layer.get('meshes')
        if isinstance(ms, dict):
            ms = ms.get('allBut')
        if isinstance(ms, list):
            for v in ms:
                single(f + '.meshes', v)
        for k in ('glowMesh', 'scrollingMesh'):
            if k in layer:
                single(f'{f}.{k}', layer[k])
        if 'hiddenMesh' in layer.get('onlyWhen', {}):
            single(f + '.onlyWhen.hiddenMesh', layer['onlyWhen']['hiddenMesh'])
    if 'itemValuesAfter' in look:
        values('itemValuesAfter', look['itemValuesAfter'])
    for i, e in enumerate(look.get('valuesBefore', [])):
        values(f'valuesBefore[{i}]', e.get('values', e))
        if 'hiddenMesh' in e.get('onlyWhen', {}):
            single(f'valuesBefore[{i}].onlyWhen.hiddenMesh', e['onlyWhen']['hiddenMesh'])
    return picks


def main(out):
    users = find_users()
    report = []
    stats = defaultdict(int)
    for kind, file in (('renderStyle', 'Effects/RenderStyles.json'), ('effect', 'Effects/Effects.json')):
        for look in load(os.path.join(DATA, file))['looks']:
            picks = mesh_picks(look)
            us = users.get((kind, look['name']), [])
            stats['looks'] += 1
            if not picks:
                continue
            stats['looks with mesh numbers'] += 1
            models = {}
            for user, f, meshNames in us:
                models[user] = (f, parts_of(f) if f else None, meshNames)
            if len(models) > 1:
                stats['shared looks with mesh numbers'] += 1
            for field, n in sorted(set(picks)):
                stats['picks'] += 1
                landing = {}
                for user, (f, parts, meshNames) in models.items():
                    if parts is None:
                        landing[user] = '?no file'
                    elif n >= len(parts):
                        landing[user] = '!missing'
                    else:
                        landing[user] = parts[n]
                distinct = {v for v in landing.values() if not v.startswith(('?', '!'))}
                state = 'unused' if not landing else 'one model' if len(landing) == 1 else 'agree' if len(distinct) <= 1 else 'conflict'
                stats['picks ' + state] += 1
                labels = {u: (models[u][2] or {}).get(str(n)) for u in models if models[u][2]}
                report.append({'kind': kind, 'look': look['name'], 'field': field, 'mesh': n, 'state': state,
                               'landing': landing, 'labels': {u: l for u, l in labels.items() if l}})

    if out:
        with open(out, 'w', encoding='utf-8') as f:
            json.dump(report, f, indent=1, ensure_ascii=False)
    for k, v in sorted(stats.items()):
        print(f'{k}: {v}')
    conflicts = defaultdict(dict)
    for r in report:
        if r['state'] == 'conflict':
            conflicts[r['look']][r['mesh']] = sorted(set(r['landing'].values()))
    print(f'conflict looks: {len(conflicts)}')
    for look, meshes in sorted(conflicts.items()):
        for mesh, parts in sorted(meshes.items()):
            print(f'  {look} mesh {mesh}: {", ".join(parts)}')


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else None)
