"""MU BMD reader (versions 0xA and 0xC) mirroring MuMain's BMD::Open2 layout."""
import struct

XOR16 = bytes([0xD1, 0x73, 0x52, 0xF6, 0xD2, 0x9A, 0xCB, 0x27, 0x3E, 0xAF, 0x59, 0x31, 0x37, 0xB3, 0xE7, 0xA2])

def map_decrypt(src):
    out = bytearray(len(src)); k = 0x5E
    for i, b in enumerate(src):
        out[i] = ((b ^ XOR16[i % 16]) - k) & 0xFF
        k = (b + 0x3D) & 0xFF
    return bytes(out)

def payload(data):
    """Return (version, decrypted body) where body starts at the model Name."""
    if data[:3] != b'BMD':
        raise ValueError('not a BMD')
    v = data[3]
    if v == 0xA:
        return v, data[4:]
    size = struct.unpack_from('<i', data, 4)[0]
    if v == 0xC:
        return v, map_decrypt(data[8:8 + size])
    raise ValueError('unsupported BMD version %#x' % v)

def cstr(b):
    return b.split(b'\0', 1)[0].decode('latin-1')

def part_names(textures):
    """The default name of each mesh (a part): its texture's file stem, `part` without one, made unique in the model
    with the first free `_2`, `_3`, ... in mesh order. BMD::PartNames gives the same names to a model opened from its
    BMD."""
    names, taken = [], set()
    for texture in textures:
        stem = (texture.rsplit('.', 1)[0] if '.' in texture else texture) or 'part'
        name, n = stem, 1
        while name in taken:
            n += 1
            name = f'{stem}_{n}'
        taken.add(name)
        names.append(name)
    return names

def parse(data, keep_anim=False):
    v, d = payload(data)
    p = 0
    m = {'version': v, 'name': cstr(d[0:32])}
    p = 32
    nm, nb, na = struct.unpack_from('<hhh', d, p); p += 6
    meshes = []
    for _ in range(nm):
        nv, nn, nt, ntri, tex = struct.unpack_from('<hhhhh', d, p); p += 10
        verts = [struct.unpack_from('<h2x3f', d, p + 16 * i) for i in range(nv)]; p += 16 * nv
        norms = [struct.unpack_from('<h2x3fh2x', d, p + 20 * i) for i in range(nn)]; p += 20 * nn
        uvs = [struct.unpack_from('<2f', d, p + 8 * i) for i in range(nt)]; p += 8 * nt
        tris = []
        for i in range(ntri):
            t = struct.unpack_from('<b x 4h 4h 4h', d, p); p += 64
            tris.append((t[0], t[1:5], t[5:9], t[9:13]))
        texname = cstr(d[p:p + 32]); p += 32
        meshes.append(dict(verts=verts, norms=norms, uvs=uvs, tris=tris, texture=texname, tex=tex))
    actions = []
    for _ in range(na):
        keys, lock = struct.unpack_from('<h?', d, p); p += 3
        pos = None
        if lock and keys > 0:
            pos = [struct.unpack_from('<3f', d, p + 12 * i) for i in range(keys)]; p += 12 * keys
        actions.append(dict(keys=keys, lock=lock, positions=pos))
    bones = []
    for _ in range(nb):
        dummy = d[p]; p += 1
        if dummy:
            bones.append(dict(dummy=True, name='', parent=-1, anim=None)); continue
        name = cstr(d[p:p + 32]); p += 32
        parent = struct.unpack_from('<h', d, p)[0]; p += 2
        anim = []
        for a in actions:
            k = a['keys']
            if k > 0:
                pos = struct.unpack_from('<%df' % (3 * k), d, p); p += 12 * k
                rot = struct.unpack_from('<%df' % (3 * k), d, p); p += 12 * k
                anim.append((pos, rot) if keep_anim else None)
            else:
                anim.append(None)
        bones.append(dict(dummy=False, name=name, parent=parent, anim=anim if keep_anim else None))
    m.update(meshes=meshes, actions=actions, bones=bones, end=p, size=len(d))
    return m
