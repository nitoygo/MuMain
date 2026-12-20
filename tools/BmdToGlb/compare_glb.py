"""Compare two glTF binaries field by field: skeleton, skin, mesh attributes corner by corner, clips and their extras.

    python -I compare_glb.py ours.glb reference.glb [--eps 1e-4]

Exit code 0 when every float agrees within eps x max(1, |reference value|) (float32 rounding grows with size). Images and generator are not compared.
"""
import argparse, json, struct, sys


def load(path):
    d = open(path, 'rb').read()
    n = struct.unpack_from('<I', d, 12)[0]
    j = json.loads(d[20:20 + n])
    binstart = 20 + n + 8
    return j, d[binstart:]


def read(j, b, idx):
    a = j['accessors'][idx]
    v = j['bufferViews'][a['bufferView']]
    width = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4, 'MAT4': 16}[a['type']]
    fmt = {5126: 'f', 5123: 'H', 5125: 'I', 5121: 'B'}[a['componentType']]
    off = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    flat = struct.unpack_from('<%d%s' % (a['count'] * width, fmt), b, off)
    return [flat[i * width:(i + 1) * width] for i in range(a['count'])]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('ours'); ap.add_argument('ref'); ap.add_argument('--eps', type=float, default=5e-4)
    o = ap.parse_args()
    (ja, ba), (jb, bb) = load(o.ours), load(o.ref)
    problems = []

    def near(what, x, y):
        if len(x) != len(y):
            problems.append(f'{what}: {len(x)} values vs {len(y)}'); return
        worst = max((abs(p - q) / max(1.0, abs(q)) for p, q in zip(x, y)), default=0.0)
        if worst > o.eps:
            problems.append(f'{what}: off by {worst:.6g}')

    def acc(what, ia, ib):
        x, y = read(ja, ba, ia), read(jb, bb, ib)
        if len(x) != len(y):
            problems.append(f'{what}: count {len(x)} vs {len(y)}'); return
        near(what, [c for r in x for c in r], [c for r in y for c in r])

    na, nb = ja['nodes'], jb['nodes']
    if [n.get('name') for n in na] != [n.get('name') for n in nb]:
        problems.append('node names or order differ')
    for x, y in zip(na, nb):
        if x.get('children', []) != y.get('children', []):
            problems.append(f'node {x.get("name")}: children differ')
        for k, default in (('translation', [0, 0, 0]), ('rotation', [0, 0, 0, 1])):
            near(f'node {x.get("name")} {k}', x.get(k, default), y.get(k, default))
    sa, sb = ja['skins'][0], jb['skins'][0]
    if sa['joints'] != sb['joints']:
        problems.append('skin joints differ')
    acc('inverse bind matrices', sa['inverseBindMatrices'], sb['inverseBindMatrices'])

    pa, pb = ja['meshes'][0]['primitives'], jb['meshes'][0]['primitives']
    if len(pa) != len(pb):
        problems.append(f'{len(pa)} primitives vs {len(pb)}')
    for i, (x, y) in enumerate(zip(pa, pb)):
        # Corner by corner: a file may share a vertex between corners, another give each corner its own.
        ia, ib = [r[0] for r in read(ja, ba, x['indices'])], [r[0] for r in read(jb, bb, y['indices'])]
        if len(ia) != len(ib):
            problems.append(f'primitive {i}: {len(ia) // 3} triangles vs {len(ib) // 3}'); continue
        for k in ('POSITION', 'NORMAL', 'TEXCOORD_0', 'JOINTS_0', 'WEIGHTS_0'):
            va, vb = read(ja, ba, x['attributes'][k]), read(jb, bb, y['attributes'][k])
            near(f'primitive {i} {k}', [c for v in ia for c in va[v]], [c for v in ib for c in vb[v]])
        for k in ('texture', 'bmd_mesh'):
            if x.get('extras', {}).get(k) != y.get('extras', {}).get(k):
                problems.append(f'primitive {i} extras.{k} differs')

    aa = {a['name']: a for a in ja.get('animations', [])}
    ab = {a['name']: a for a in jb.get('animations', [])}
    if set(aa) != set(ab):
        problems.append(f'clips differ: {sorted(set(aa) ^ set(ab))}')
    for name in sorted(set(aa) & set(ab)):
        x, y = aa[name], ab[name]
        for k, v in y.get('extras', {}).items():
            if x.get('extras', {}).get(k) != v:
                problems.append(f'{name} extras.{k}: {x.get("extras", {}).get(k)} vs {v}')
        cx = {(c['target']['node'], c['target']['path']): x['samplers'][c['sampler']] for c in x['channels']}
        cy = {(c['target']['node'], c['target']['path']): y['samplers'][c['sampler']] for c in y['channels']}
        if set(cx) != set(cy):
            problems.append(f'{name}: channels differ'); continue
        for key in sorted(cy):
            acc(f'{name} node {key[0]} {key[1]} times', cx[key]['input'], cy[key]['input'])
            acc(f'{name} node {key[0]} {key[1]}', cx[key]['output'], cy[key]['output'])

    for p in problems[:40]:
        print(p)
    print(f'{len(problems)} differences' if problems else 'match')
    sys.exit(1 if problems else 0)


if __name__ == '__main__':
    main()
