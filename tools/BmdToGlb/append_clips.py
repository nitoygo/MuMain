"""Append actions of another BMD (e.g. a newer client's player.bmd) to a GLB as new actionNN clips after its last.

    python -I append_clips.py player.glb newer.zip:Data/Player/player.bmd 0x26-0x2e,0x156-0x15c out/player.glb

The source BMD is converted the way bmd_to_glb.py converts (same keys, extras, loops), then each picked clip is
copied into the target with its channels moved to the target's joints by bone name. A picked action whose bones the
target lacks, or holds under another parent, stops the run. The target's own clips, nodes and meshes stay
byte-identical (checked against compare_glb.py: the only difference is the added clips). A JSON map
source action -> appended action is written next to the output.
"""
import argparse, json, os, struct, subprocess, sys, tempfile, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bmd_to_glb
from compare_glb import load, read

WIDTH = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}
SIZE = {5126: 4, 5125: 4, 5123: 2, 5121: 1}


def picks(spec):
    out = []
    for part in spec.split(','):
        lo, _, hi = part.strip().partition('-')
        out += range(int(lo, 0), int(hi or lo, 0) + 1)
    return sorted(set(out))


def source_bytes(spec):
    path, sep, entry = spec.partition('.zip:')
    if sep:
        return zipfile.ZipFile(path + '.zip').read(entry)
    return open(spec, 'rb').read()


def raw(j, b, idx):
    a = j['accessors'][idx]
    v = j['bufferViews'][a['bufferView']]
    off = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    return b[off:off + a['count'] * WIDTH[a['type']] * SIZE[a['componentType']]]


def parents(j):
    up = {}
    for i, n in enumerate(j['nodes']):
        for c in n.get('children', []):
            up[c] = j['nodes'][i].get('name')
    return up


def append(target, src_glb, actions, out):
    tj, tb = load(target)
    sj, sb = load(src_glb)
    sclips = {a['extras']['bmd_action']: a for a in sj.get('animations', [])}
    missing = [a for a in actions if a not in sclips]
    if missing:
        sys.exit(f'source has no keys for actions {missing}')
    tnode = {n.get('name'): i for i, n in enumerate(tj['nodes'])}
    tup, sup = parents(tj), parents(sj)
    problems = set()
    for a in actions:
        for c in sclips[a]['channels']:
            name = sj['nodes'][c['target']['node']].get('name')
            if name not in tnode:
                problems.add(f'bone {name} (action {a:#x}) is not in {target}')
            elif tup.get(tnode[name]) != sup.get(c['target']['node']):
                problems.add(f'bone {name} has parent {sup.get(c["target"]["node"])} in the source, '
                             f'{tup.get(tnode[name])} in {target}')
    if problems:
        sys.exit('\n'.join(sorted(problems)))

    g = bmd_to_glb.Glb()
    g.j, g.bin = tj, bytearray(tb[:tj['buffers'][0]['byteLength']])
    first = 1 + max(int(a['name'][6:]) for a in tj['animations'])
    mapping, copied = {}, []

    def copy(idx, memo):
        if idx not in memo:
            a = dict(sj['accessors'][idx])
            a['bufferView'] = g.view(raw(sj, sb, idx))
            a.pop('byteOffset', None)
            g.j['accessors'].append(a)
            memo[idx] = len(g.j['accessors']) - 1
        return memo[idx]

    for n, a in enumerate(actions):
        clip, memo, index = sclips[a], {}, first + n
        samplers = [dict(s, input=copy(s['input'], memo), output=copy(s['output'], memo)) for s in clip['samplers']]
        channels = [{'sampler': c['sampler'],
                     'target': {'node': tnode[sj['nodes'][c['target']['node']]['name']], 'path': c['target']['path']}}
                    for c in clip['channels']]
        extras = dict(clip['extras'], bmd_action=index, source_action=a)
        tj['animations'].append({'name': 'action%02d' % index, 'samplers': samplers, 'channels': channels,
                                 'extras': extras})
        mapping[str(a)] = {'hex': f'{a:#x}', 'appended': index, 'keys': extras['bmd_keys']}
        copied.append((clip, index))
    g.write(out)
    return mapping, copied


def check(target, out, src_glb, copied):
    """The output differs from the target only by the added clips, and those carry the source clips' data."""
    added = ['action%02d' % i for _, i in copied]
    r = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'compare_glb.py'), out, target],
                       capture_output=True, text=True)
    want = f'clips differ: {sorted(added)}\n1 differences\n'
    assert r.stdout == want, r.stdout
    oj, ob = load(out)
    sj, sb = load(src_glb)
    clips = {a['name']: a for a in oj['animations']}
    for clip, index in copied:
        got = clips['action%02d' % index]
        assert len(got['channels']) == len(clip['channels'])
        for c, d in zip(got['channels'], clip['channels']):
            assert oj['nodes'][c['target']['node']]['name'] == sj['nodes'][d['target']['node']]['name']
            for k in ('input', 'output'):
                x, y = got['samplers'][c['sampler']][k], clip['samplers'][d['sampler']][k]
                assert read(oj, ob, x) == read(sj, sb, y)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('target', help='GLB to append to')
    ap.add_argument('source', help='BMD path, or archive.zip:entry inside a zip')
    ap.add_argument('actions', help='source action indices, e.g. 0x26-0x2e,0x47')
    ap.add_argument('out', help='GLB to write; <out folder>/action_map.json gets the index map')
    ap.add_argument('--held', default='', help='source actions that stop on their last key')
    a = ap.parse_args()
    actions = picks(a.actions)
    held = {int(x, 0) for x in a.held.split(',') if x.strip()}
    with tempfile.TemporaryDirectory() as tmp:
        src_bmd, src_glb = os.path.join(tmp, 'source.bmd'), os.path.join(tmp, 'source.glb')
        open(src_bmd, 'wb').write(source_bytes(a.source))
        bmd_to_glb.convert(src_bmd, src_glb, held)
        os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
        mapping, copied = append(a.target, src_glb, actions, a.out)
        check(a.target, a.out, src_glb, copied)
    json.dump(mapping, open(os.path.join(os.path.dirname(os.path.abspath(a.out)), 'action_map.json'), 'w'), indent=1)
    print(f'{a.out}: {len(copied)} clips appended as action{copied[0][1]:02d}..action{copied[-1][1]:02d}; check ok')


if __name__ == '__main__':
    main()
