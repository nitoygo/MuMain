"""Convert a MU BMD model (v0xA or v0xC) to a glTF 2.0 binary that follows MuMain's
GLB conventions (docs/glb-models.md, `mu` conventions 1 or 2), and keep the BMD facts glTF has no slot for in `extras`
(FORMAT.md next to this file).

    python -I bmd_to_glb.py Monster14.bmd Monster14.glb --held 6 --model MODEL_ELITE_YETI
    python -I bmd_to_glb.py Monster14.bmd Monster14.glb --embed-textures path/to/Data/Monster
    python -I bmd_to_glb.py Monster14.bmd Data/Monster/Monster14.glb --link-textures Data/Monster,Data/Player

Standard library only. Each mesh names its texture in extras (the loader opens it from the model's texture folders).
--link-textures also links each texture as a glTF image uri, relative to the GLB, to the first of the folders that
holds it in any form, named as the standard file (x.jpg, x.png): the game loads the texture of that name, OZJ/OZT
included, through its texture packs; viewers open the standard files. --embed-textures instead embeds the textures in
the file, OZT as PNG and OZJ as the JPEG it holds. --variant NAME=DIR[,DIR...] (with --link-textures) adds a material
variant (KHR_materials_variants) linking the textures from those folders instead.

Conventions 2 (the default) write what viewers read in place of MU's habits: names in UTF-8 (the BMD's Korean code page decoded),
a material whose texture has holes as alphaMode MASK at the game's alpha test, and no extras.lod (LOD 0 is a node
without one; coarser LODs are MSFT_lod).
"""
import argparse, json, math, os, struct, sys, urllib.parse

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Textures'))
import texture_forms  # noqa: E402
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmd
from bmd import part_names

CONVENTIONS = (1, 2)
# The code page of the BMD's names (bones, the model's).
BMD_CODE_PAGE = 'cp949'
# The game's alpha test drops a pixel whose alpha is at or below this (Render/Textures/AlphaTestHoles.h).
ALPHA_TEST_DROPS_AT_OR_BELOW = 63
# glTF's MASK keeps alpha at or above the cutoff: 0.25 keeps 64 and drops 63, as the game does.
ALPHA_CUTOFF = 0.25
KEY_SECONDS = 0.04  # one MU key per 25 fps reference frame; the loader samples clips by phase, so only the ratio counts
F32 = struct.Struct('<f')


def f32(x):
    return F32.unpack(F32.pack(x))[0]


def key_times(intervals):
    """Clip key times as the client samples them: key k at k / K x cycle in float (SkinnedModel::ClipTime), with
    cycle = K x KEY_SECONDS. k x KEY_SECONDS rounded on its own lies one float step off for some keys (20 intervals:
    keys 9 and 18), and the client then blends key k - 1 into key k instead of sampling key k."""
    if intervals < 1:
        return [0.0]
    cycle = f32(intervals * KEY_SECONDS)
    return [f32(f32(k / intervals) * cycle) for k in range(intervals + 1)]


def angle_quaternion(a):
    """MuMain's AngleQuaternion (ZzzMathLib.cpp), in float32 steps; returns x, y, z, w."""
    sy, cy = math.sin(f32(a[2] * 0.5)), math.cos(f32(a[2] * 0.5))
    sp, cp = math.sin(f32(a[1] * 0.5)), math.cos(f32(a[1] * 0.5))
    sr, cr = math.sin(f32(a[0] * 0.5)), math.cos(f32(a[0] * 0.5))
    sy, cy, sp, cp, sr, cr = map(f32, (sy, cy, sp, cp, sr, cr))
    return [f32(sr * cp * cy - cr * sp * sy), f32(cr * sp * cy + sr * cp * sy),
            f32(cr * cp * sy - sr * sp * cy), f32(cr * cp * cy + sr * sp * sy)]


def quat_matrix(q, t):
    """4x4 row-major matrix of rotation q (x, y, z, w) then translation t."""
    x, y, z, w = q
    return [[1 - 2 * y * y - 2 * z * z, 2 * x * y - 2 * w * z, 2 * x * z + 2 * w * y, t[0]],
            [2 * x * y + 2 * w * z, 1 - 2 * x * x - 2 * z * z, 2 * y * z - 2 * w * x, t[1]],
            [2 * x * z - 2 * w * y, 2 * y * z + 2 * w * x, 1 - 2 * x * x - 2 * y * y, t[2]],
            [0, 0, 0, 1]]


def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def rigid_inverse(m):
    r = [[m[j][i] for j in range(3)] for i in range(3)]
    t = [-sum(r[i][k] * m[k][3] for k in range(3)) for i in range(3)]
    return [r[0] + [t[0]], r[1] + [t[1]], r[2] + [t[2]], [0, 0, 0, 1]]


IDENTITY = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]
# Bones, vertices and bind matrices stay in MU space; mu_root turns MU (x, y, z) into glTF (x, z, -y).
ROOT_ROTATION = [-math.sqrt(0.5), 0.0, 0.0, math.sqrt(0.5)]


def apply(m, v, w=1.0):
    return [m[i][0] * v[0] + m[i][1] * v[1] + m[i][2] * v[2] + m[i][3] * w for i in range(3)]


# ---- textures -------------------------------------------------------------------------------------------------

def find_texture(folder, name):
    """The image a BMD texture name stands for: (mime, bytes) or None, from the file the game reads first."""
    stem, ext = os.path.splitext(name)
    wanted = {'.jpg': ('.jpg', '.ozj'), '.tga': ('.png', '.ozt', '.tga'),
              '.png': ('.ozp', '.png')}.get(ext.lower(), (ext,))
    files = {f.lower(): f for f in os.listdir(folder)}
    for e in wanted:
        real = files.get((stem + e).lower())
        if not real:
            continue
        data = open(os.path.join(folder, real), 'rb').read()
        if e in ('.ozj', '.jpg'):
            return 'image/jpeg', data[texture_forms.OZJ_HEADER_SIZE:] if e == '.ozj' else data
        if e in ('.ozt', '.tga'):
            return 'image/png', texture_forms.tga_to_png(data[texture_forms.OZT_HEADER_SIZE:] if e == '.ozt' else data)
        return 'image/png', data[4:] if e == '.ozp' else data
    return None


# The standard file a texture name is linked as, and the files that hold it, standard first (TextureForms in the game).
TEXTURE_FORMS = {'.jpg': ('.jpg', ('.jpg', '.ozj')), '.tga': ('.png', ('.png', '.ozt'))}


def texture_link(folders, name, glb_dir):
    """The uri of texture `name` from the first of `folders` that holds it in any form, relative to `glb_dir`, named
    as its standard file; None when no folder holds it or the name is no .jpg/.tga texture."""
    stem, ext = os.path.splitext(name)
    form = TEXTURE_FORMS.get(ext.lower())
    if not form:
        return None
    standard, stored = form
    for folder in folders:
        files = {f.lower() for f in os.listdir(folder)} if os.path.isdir(folder) else set()
        if any((stem + e).lower() in files for e in stored):
            relative = os.path.relpath(os.path.join(folder, stem + standard), glb_dir).replace(os.sep, '/')
            return urllib.parse.quote(relative, safe='/')
    return None


def utf8_name(name):
    """A BMD name (its bytes as code points below 256, bmd.cstr) as text: the code page decoded. A fixed-size BMD field
    can cut a name inside its last character; that byte is dropped."""
    raw = name.encode('latin-1')
    try:
        return raw.decode(BMD_CODE_PAGE)
    except UnicodeDecodeError as e:
        if e.start != len(raw) - 1:
            raise
        return raw[:-1].decode(BMD_CODE_PAGE)


def texture_rgba(folders, name):
    """(width, height, rgba) of the first stored form of a .tga texture in `folders` the tools can read, or None: an
    OZT, or a PNG written unfiltered (texture_forms.png). A .jpg texture has no alpha."""
    stem, ext = os.path.splitext(name)
    if ext.lower() != '.tga':
        return None
    for folder in folders:
        files = {f.lower(): f for f in os.listdir(folder)} if os.path.isdir(folder) else {}
        for e in ('.png', '.ozt'):
            real = files.get((stem + e).lower())
            if not real:
                continue
            data = open(os.path.join(folder, real), 'rb').read()
            try:
                return texture_forms.png_rgba(data) if e == '.png' else texture_forms.ozt_rgba(data)
            except ValueError:
                return None
    return None


def has_holes(rgba):
    """Whether the game's alpha test drops a pixel of the image (Render/Textures/AlphaTestHoles.cpp)."""
    return rgba is not None and any(a <= ALPHA_TEST_DROPS_AT_OR_BELOW for a in rgba[2][3::4])


# ---- glTF writing ---------------------------------------------------------------------------------------------

class Glb:
    def __init__(self):
        self.bin = bytearray()
        self.j = {'bufferViews': [], 'accessors': []}

    def view(self, data, target=None):
        while len(self.bin) % 4:
            self.bin += b'\0'
        v = {'buffer': 0, 'byteOffset': len(self.bin), 'byteLength': len(data)}
        if target:
            v['target'] = target
        self.bin += data
        self.j['bufferViews'].append(v)
        return len(self.j['bufferViews']) - 1

    def accessor(self, kind, ctype, values, width, target=None, minmax=False):
        fmt = {5126: 'f', 5123: 'H', 5125: 'I'}[ctype]
        flat = [x for v in values for x in (v if isinstance(v, (list, tuple)) else [v])]
        a = {'bufferView': self.view(struct.pack('<%d%s' % (len(flat), fmt), *flat), target),
             'componentType': ctype, 'count': len(values), 'type': kind}
        if minmax:
            cols = [flat[i::width] for i in range(width)]
            a['min'], a['max'] = [min(c) for c in cols], [max(c) for c in cols]
        self.j['accessors'].append(a)
        return len(self.j['accessors']) - 1

    def write(self, path):
        while len(self.bin) % 4:
            self.bin += b'\0'
        self.j['buffers'] = [{'byteLength': len(self.bin)}]
        js = json.dumps(self.j, separators=(',', ':')).encode()
        js += b' ' * (-len(js) % 4)
        out = struct.pack('<III', 0x46546C67, 2, 28 + len(js) + len(self.bin))
        out += struct.pack('<I4s', len(js), b'JSON') + js + struct.pack('<I4s', len(self.bin), b'BIN\0') + self.bin
        open(path, 'wb').write(out)


def finite_keys(values, src, bone, action):
    """A key value that is no finite number (a few shipped BMDs hold one) takes the previous key's, so the bone holds
    still for that key where the BMD would lose its vertices for a frame; reported on stderr."""
    out = list(values)
    for i, v in enumerate(out):
        if not math.isfinite(v):
            out[i] = out[i - 3] if i >= 3 and math.isfinite(out[i - 3]) else 0.0
            print(f'{src}: bone {bone} action {action}: key {i // 3} is not finite, the previous key stands in',
                  file=sys.stderr)
    return out


def convert(src, dst, held=(), model=None, embed=None, link=None, variants=(), conventions=max(CONVENTIONS)):
    if conventions not in CONVENTIONS:
        raise ValueError(f'conventions {conventions}: expected one of {CONVENTIONS}')
    m = bmd.parse(open(src, 'rb').read(), keep_anim=True)
    if conventions >= 2:
        m['name'] = utf8_name(m['name'])
        for b in m['bones']:
            b['name'] = utf8_name(b['name'])
    bones, actions = m['bones'], m['actions']
    g = Glb()
    j = g.j
    j['asset'] = {'version': '2.0', 'generator': 'MuMain bmd_to_glb',
                  'extras': {'mu': dict({'conventions': conventions, 'source': os.path.basename(src),
                                         'bmdVersion': m['version'], 'name': m['name']},
                                        **({'model': model} if model else {}))}}

    # Bones: node i + 1 is BMD bone i; the rest pose is key 0 of action 0, as the BMD's vertices are bound to it.
    rest = []
    nodes = [{'name': 'mu_root', 'rotation': ROOT_ROTATION, 'children': []}]
    for i, b in enumerate(bones):
        node = {'name': b['name'] if not b['dummy'] else 'dummy%d' % i}
        anim = b['anim'][0] if b['anim'] else None
        if anim:
            t, r = list(anim[0][0:3]), angle_quaternion(anim[1][0:3])
            node['translation'], node['rotation'] = t, r
            local = quat_matrix(r, t)
        else:
            local = IDENTITY
        parent = b['parent'] if not b['dummy'] else -1
        if parent >= i:  # a parent after its child can't be a glTF joint's; BMD::Animation reads a stale matrix
            print(f'{src}: bone {i} {b["name"]} names the later bone {parent} as parent; it is put at the root',
                  file=sys.stderr)
            parent = -1
        rest.append(mul(rest[parent], local) if parent >= 0 else local)
        (nodes[parent + 1].setdefault('children', []) if parent >= 0 else nodes[0]['children']).append(i + 1)
        nodes.append(node)
    j['nodes'] = nodes
    ibm = [rigid_inverse(w) for w in rest]
    j['skins'] = [{'name': m['name'], 'joints': list(range(1, len(bones) + 1)), 'skeleton': 0,
                   'inverseBindMatrices': g.accessor('MAT4', 5126, [[r[i][c] for c in range(4) for i in range(4)]
                                                                    for r in ibm], 16)}]

    # Meshes: one primitive per BMD mesh, one vertex per distinct corner (BMD vertex, normal and UV), each on its
    # one bone at weight 1. Shared corners keep a mesh within MAX_VERTICES as the BMD is, so the loader keeps it
    # one mesh and mesh indices stay the BMD's.
    materials, images, prims, varied = [], [], [], []
    names = part_names([mesh['texture'] for mesh in m['meshes']])
    def on_bone(node):  # BMD::Open2 puts a vertex on bone 0 when its bone is out of range (shipped files use -8888)
        return node if 0 <= node < len(bones) else 0

    for mi, mesh in enumerate(m['meshes']):
        pos, nrm, uv, jnt, wgt, indices, corner_index = [], [], [], [], [], [], {}
        for poly, vi, ni, ti in mesh['tris']:
            corners = (0, 1, 2) if poly == 3 else (0, 1, 2, 0, 2, 3)
            for c in corners:
                key = (vi[c], ni[c], ti[c])
                if key in corner_index:
                    indices.append(corner_index[key])
                    continue
                corner_index[key] = len(pos)
                indices.append(len(pos))
                node, p = on_bone(mesh['verts'][vi[c]][0]), mesh['verts'][vi[c]][1:4]
                nnode, n = on_bone(mesh['norms'][ni[c]][0]), mesh['norms'][ni[c]][1:4]
                pos.append(apply(rest[node], p))
                nrm.append(apply(rest[nnode], n, 0.0))
                uv.append(list(mesh['uvs'][ti[c]]))
                jnt.append([node, 0, 0, 0]); wgt.append([1.0, 0.0, 0.0, 0.0])
        material = {'name': names[mi], 'pbrMetallicRoughness': {'metallicFactor': 0.0, 'roughnessFactor': 1.0},
                    'doubleSided': True, 'alphaMode': 'OPAQUE', 'extras': {'texture': mesh['texture']}}
        image = find_texture(embed, mesh['texture']) if embed else None
        uri = texture_link(link, mesh['texture'], os.path.dirname(os.path.abspath(dst))) if link else None
        index = None
        if image:
            images.append({'name': mesh['texture'], 'mimeType': image[0], 'bufferView': g.view(image[1])})
            index = len(images) - 1
        elif uri:
            index = next((i for i, x in enumerate(images) if x.get('uri') == uri), None)
            if index is None:
                images.append({'name': mesh['texture'], 'uri': uri})
                index = len(images) - 1
        elif embed or link:
            print(f'{src}: mesh {mi} texture {mesh["texture"]} not found in {embed or ", ".join(link)}',
                  file=sys.stderr)
        if index is not None:
            material['pbrMetallicRoughness']['baseColorTexture'] = {'index': index}
            if conventions >= 2 and has_holes(texture_rgba([embed] if embed else link, mesh['texture'])):
                material['alphaMode'], material['alphaCutoff'] = 'MASK', ALPHA_CUTOFF
        materials.append(material)
        for vi, (_, folders) in enumerate(variants):
            other = texture_link(folders, mesh['texture'], os.path.dirname(os.path.abspath(dst)))
            if other and other != uri:
                varied.append((mi, vi, other))
        prims.append({'attributes': {'POSITION': g.accessor('VEC3', 5126, pos, 3, 34962, minmax=True),
                                     'NORMAL': g.accessor('VEC3', 5126, nrm, 3, 34962),
                                     'TEXCOORD_0': g.accessor('VEC2', 5126, uv, 2, 34962),
                                     'JOINTS_0': g.accessor('VEC4', 5123, jnt, 4, 34962),
                                     'WEIGHTS_0': g.accessor('VEC4', 5126, wgt, 4, 34962)},
                      'indices': g.accessor('SCALAR', 5125 if len(pos) > 65535 else 5123, indices, 1, 34963),
                      'mode': 4, 'material': mi,
                      'extras': {'texture': mesh['texture'], 'bmd_mesh': mi, 'bmd_texture': mesh['tex']}})
    # KHR_materials_variants: a variant gives a mesh a copy of its material that links the texture from the variant's
    # folders, where that differs from the default's link.
    for mi, vi, other in varied:
        index = next((i for i, x in enumerate(images) if x.get('uri') == other), None)
        if index is None:
            images.append({'name': m['meshes'][mi]['texture'], 'uri': other})
            index = len(images) - 1
        copy = json.loads(json.dumps(materials[mi]))
        copy['pbrMetallicRoughness']['baseColorTexture'] = {'index': index}
        materials.append(copy)
        prims[mi].setdefault('extensions', {}).setdefault('KHR_materials_variants', {'mappings': []})['mappings'].append(
            {'material': len(materials) - 1, 'variants': [vi]})
    if variants:
        j['extensions'] = {'KHR_materials_variants': {'variants': [{'name': name} for name, _ in variants]}}
        j['extensionsUsed'] = ['KHR_materials_variants']
    j['materials'] = materials
    if images:
        j['images'] = images
        j['samplers'] = [{'magFilter': 9729, 'minFilter': 9987, 'wrapS': 10497, 'wrapT': 10497}]
        j['textures'] = [{'source': i, 'sampler': 0} for i in range(len(images))]
    j['meshes'] = [{'name': 'LOD0', 'primitives': prims}]
    lod0 = {'name': 'LOD0', 'mesh': 0, 'skin': 0}
    if conventions == 1:
        lod0['extras'] = {'lod': 0}
    j['nodes'].append(lod0)
    j['scenes'] = [{'name': model or m['name'], 'nodes': [0, len(j['nodes']) - 1]}]
    j['scene'] = 0

    # Clips: actionNN holds every MU key as the BMD has it (the game picks keys by its own rules, extras source_keys);
    # a repeating action closes on key 0 so viewers play it round. Held actions (--held) only drop that closing key.
    anims = []
    for ai, a in enumerate(actions):
        n = a['keys']
        if n <= 0:
            continue
        loops = ai not in held
        keys = list(range(n)) + ([0] if loops else [])
        times = g.accessor('SCALAR', 5126, key_times(len(keys) - 1), 1, minmax=True)
        samplers, channels = [], []
        for bi, b in enumerate(bones):
            if b['dummy'] or not b['anim'] or not b['anim'][ai]:
                continue
            p, r = finite_keys(b['anim'][ai][0], src, b['name'], ai), finite_keys(b['anim'][ai][1], src, b['name'], ai)
            moves = [list(p[3 * k:3 * k + 3]) for k in keys]
            turns = []
            for k in keys:  # each key in the previous key's hemisphere, so LINEAR blends the short way
                q = angle_quaternion(r[3 * k:3 * k + 3])
                if turns and sum(x * y for x, y in zip(turns[-1], q)) < 0:
                    q = [-x for x in q]
                turns.append(q)
            for path, values, kind in (('translation', moves, 'VEC3'), ('rotation', turns, 'VEC4')):
                samplers.append({'input': times, 'output': g.accessor(kind, 5126, values, 3 if kind == 'VEC3' else 4),
                                 'interpolation': 'LINEAR'})
                channels.append({'sampler': len(samplers) - 1, 'target': {'node': bi + 1, 'path': path}})
        extras = {'bmd_action': ai, 'bmd_keys': n, 'lock_positions': a['lock'], 'loops': loops, 'source_keys': keys}
        if a['positions']:
            extras['bmd_positions'] = [list(v) for v in a['positions']]
        anims.append({'name': 'action%02d' % ai, 'samplers': samplers, 'channels': channels, 'extras': extras})
    if anims:
        j['animations'] = anims
    g.write(dst)
    return m


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('bmd')
    ap.add_argument('glb')
    ap.add_argument('--held', default='', help='actions that stop on their last key, e.g. 6 (a monster\'s die)')
    ap.add_argument('--model', help='MuMain model code name, recorded in asset.extras.mu')
    ap.add_argument('--conventions', type=int, choices=CONVENTIONS, default=max(CONVENTIONS),
                    help='2 (default): UTF-8 names, MASK materials for textures with holes, LODs as MSFT_lod; '
                         '1: names as the BMD\'s bytes, extras.lod, for comparing with older files')
    textures = ap.add_mutually_exclusive_group()
    textures.add_argument('--embed-textures', metavar='DIR', help='folder holding the textures the meshes name')
    textures.add_argument('--link-textures', metavar='DIR[,DIR...]',
                          help='folders searched in order for the textures the meshes name, linked by uri')
    ap.add_argument('--variant', action='append', default=[], metavar='NAME=DIR[,DIR...]',
                    help='with --link-textures: a material variant (KHR_materials_variants) linking the textures from '
                         'these folders instead; repeatable')
    a = ap.parse_args()
    if a.variant and not a.link_textures:
        ap.error('--variant needs --link-textures')
    variants = []
    for v in a.variant:
        name, _, folders = v.partition('=')
        if not name or not folders:
            ap.error(f'--variant {v}: expected NAME=DIR[,DIR...]')
        variants.append((name, [x for x in folders.split(',') if x.strip()]))
    held = {int(x) for x in a.held.split(',') if x.strip()}
    link = [x for x in a.link_textures.split(',') if x.strip()] if a.link_textures else None
    m = convert(a.bmd, a.glb, held, a.model, a.embed_textures, link, variants, a.conventions)
    print(f'{a.glb}: {len(m["bones"])} bones, {len(m["meshes"])} meshes, {len(m["actions"])} actions')


if __name__ == '__main__':
    main()
