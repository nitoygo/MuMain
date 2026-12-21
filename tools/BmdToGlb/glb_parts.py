"""Names the parts (meshes) of glTF binaries: a part's name is its glTF material's name (FORMAT.md, Part names).

  python -I tools/BmdToGlb/glb_parts.py default <file-or-folder>...
      Gives every part of a converted file (primitive extras.texture) its default name: the texture's file stem,
      unique in the model (bmd.part_names). Files whose parts already carry those names are left as they are.
  python -I tools/BmdToGlb/glb_parts.py rename <file> <part>=<role>...
      Gives parts a role name: <part> is the current name or the mesh number (primitive order of the first mesh);
      <role> must be a role of Data/Models/PartRoles.json.
  python -I tools/BmdToGlb/glb_parts.py check <file-or-folder>...
      Fails when a part's name is neither its default nor a role, or is a word of the look files (none, all,
      allEvenHidden). Files without extras.texture are checked for those words only.
  python -I tools/BmdToGlb/glb_parts.py list <file>

Only the JSON chunk changes; the binary chunk is kept byte for byte.
"""
import json, os, struct, sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bmd import part_names

ROLES_FILE = Path(__file__).resolve().parents[2] / 'src' / 'bin' / 'Data' / 'Models' / 'PartRoles.json'
# Words the look files give a meaning where a part name could stand.
RESERVED = {'none', 'all', 'allEvenHidden'}


def roles():
    return {role['name'] for role in json.loads(ROLES_FILE.read_text(encoding='utf-8'))['roles']}


def read(path):
    return parse(Path(path).read_bytes(), path)


def parse(data, path):
    """The JSON document and the bytes after the JSON chunk (the BIN chunk, with its header)."""
    magic, version, _ = struct.unpack_from('<III', data, 0)
    if magic != 0x46546C67 or version != 2:
        raise ValueError(f'{path}: not a glTF 2.0 binary')
    length, kind = struct.unpack_from('<II', data, 12)
    if kind != 0x4E4F534A:
        raise ValueError(f'{path}: first chunk is not JSON')
    return json.loads(data[20:20 + length]), data[20 + length:]


def write(path, document, rest):
    text = json.dumps(document, separators=(',', ':'), ensure_ascii=False).encode('utf-8')
    text += b' ' * (-len(text) % 4)
    body = struct.pack('<II', len(text), 0x4E4F534A) + text + rest
    Path(path).write_bytes(struct.pack('<III', 0x46546C67, 2, 12 + len(body)) + body)


def parts(document):
    """The first mesh's primitives' materials, in order: (material index, material)."""
    meshes = document.get('meshes') or []
    if not meshes:
        return []
    out = []
    for primitive in meshes[0]['primitives']:
        index = primitive.get('material')
        out.append((index, document['materials'][index] if index is not None else None))
    return out


def set_defaults(path):
    document, rest = read(path)
    changed = False
    for mesh in document.get('meshes') or []:
        primitives = mesh['primitives']
        textures = [(p.get('extras') or {}).get('texture') for p in primitives]
        if any(t is None for t in textures):
            return 'skipped: a part has no extras.texture'
        for primitive, name in zip(primitives, part_names(textures)):
            material = document['materials'][primitive['material']]
            users = sum(1 for m in document['meshes'] for p in m['primitives'] if p.get('material') == primitive['material'])
            if users > 1 and material.get('name') != name:
                return f'skipped: material {primitive["material"]} is shared by {users} parts'
            if material.get('name') != name:
                material['name'] = name
                changed = True
    if changed:
        write(path, document, rest)
    return 'named' if changed else 'unchanged'


def rename(path, pairs):
    known = roles()
    document, rest = read(path)
    named = parts(document)
    for pair in pairs:
        old, _, new = pair.partition('=')
        if not new:
            raise ValueError(f'{pair}: expected <part>=<role>')
        if new not in known:
            raise ValueError(f'{new!r} is no role of {ROLES_FILE.name}; add it there first')
        hits = [i for i, (_, m) in enumerate(named) if m is not None and m.get('name') == old]
        if not hits and old.isdigit() and int(old) < len(named):
            hits = [int(old)]
        if len(hits) != 1:
            raise ValueError(f'{path}: no single part {old!r}')
        if any(m is not None and m.get('name') == new for _, m in named):
            raise ValueError(f'{path}: a part is named {new!r} already')
        index = hits[0]
        # The same part in the other meshes (LODs) takes the same name.
        old_name = named[index][1]['name']
        for mesh in document['meshes']:
            for primitive in mesh['primitives']:
                material = document['materials'][primitive['material']]
                if material.get('name') == old_name:
                    material['name'] = new
    write(path, document, rest)


def check(path, known):
    """The problems of a file's part names; none when every name is its default or a role."""
    document, _ = read(path)
    problems = []
    for mesh in document.get('meshes') or []:
        primitives = mesh['primitives']
        textures = [(p.get('extras') or {}).get('texture') for p in primitives]
        defaults = part_names(textures) if all(t is not None for t in textures) else None
        for i, primitive in enumerate(primitives):
            name = document['materials'][primitive['material']].get('name', '') if 'material' in primitive else ''
            if name in RESERVED or name.isdigit():
                problems.append(f'part {i} is named {name!r}, which data reads as a word of the look files or a number')
            elif defaults is not None and name != defaults[i] and name not in known:
                problems.append(f'part {i} is named {name!r}: neither its default {defaults[i]!r} nor a role')
    return sorted(set(problems))


def main(argv):
    if len(argv) < 2 or argv[0] not in ('default', 'rename', 'list', 'check'):
        print(__doc__)
        return 2
    if argv[0] == 'list':
        for i, (_, m) in enumerate(parts(read(argv[1])[0])):
            print(i, m.get('name') if m else None)
        return 0
    if argv[0] == 'rename':
        rename(argv[1], argv[2:])
        return 0
    files = []
    for target in argv[1:]:
        p = Path(target)
        files += sorted(p.rglob('*.glb')) if p.is_dir() else [p]
    if argv[0] == 'check':
        known = roles()
        failed = 0
        for f in files:
            for problem in check(f, known):
                print(f'{f}: {problem}', file=sys.stderr)
                failed += 1
        print(f'{len(files)} files, {failed} problems')
        return 1 if failed else 0
    counts = {}
    for f in files:
        try:
            result = set_defaults(f)
        except ValueError as error:
            result = f'error: {error}'
        counts[result] = counts.get(result, 0) + 1
        if result.startswith(('skipped', 'error')):
            print(f'{f}: {result}', file=sys.stderr)
    for result, count in sorted(counts.items()):
        print(f'{count:6} {result}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
