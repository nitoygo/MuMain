"""Stores a Data tree's textures as standard images and links the GLB models to them.

    python -I tools/Textures/standard_forms.py src/bin/Data [--report report.md] [--dry-run]

Three steps, each safe to run again (a tree already converted changes nothing):

1. convert: every OZJ becomes the JPEG it holds (X.OZJ -> X.jpg), every OZT a PNG of the pixels the game reads
   (X.OZT -> X.png); the wrapper is deleted. A wrapper the game does not read as an image (no JPEG behind an OZJ's
   header, an OZT that is not 32-bit raw pixels, a MUX marker with a scale the game does not read) stays as it is,
   listed in the report: converting it would change what the game shows. An upscaled wrapper's scale moves into the
   standard file's metadata (a JPEG comment, a PNG text chunk).
2. relink: a GLB material named by extras.texture gets a glTF image linking the standard file (images[].uri, relative
   to the GLB), when the folder the game reads it from is known:
   - the model's textureFolders in Items/Models/*.json or Monsters/Models.json, the first folder holding it;
   - a map's objects, Data/ObjectN/ObjectM.glb, read from ObjectN; and all of Data/Object1, read from Object1
     (CMapManager::LoadWorldObjects);
   - otherwise only when the texture exists at one path in the tree: the game can read no other file.
   Other materials keep extras.texture alone (code picks their folder) and are listed. A material that already has a
   base colour texture is left alone. The binary chunk is kept byte for byte.
3. lists: every string in the tree's JSON files that names a converted wrapper names the standard file instead
   (Maps/Files lists, Shared.json ...); a list that was sorted is sorted again.

The tree's own files are all that is read: run it on a merged branch to convert what the branch added.
"""
import argparse
import collections
import json
import os
import re
import struct
import sys
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import texture_forms as forms  # noqa: E402

GLB_MAGIC = b'glTF'
GLB_HEADER_SIZE = 12
CHUNK_HEADER_SIZE = 8
JSON_CHUNK = b'JSON'
CHUNK_ALIGNMENT = 4
# The sampler bmd_to_glb writes: linear, trilinear mips, repeat.
LINKED_SAMPLER = {'magFilter': 9729, 'minFilter': 9987, 'wrapS': 10497, 'wrapT': 10497}
# The extension of a texture name the game asks for -> the wrappers and the standard file that store it.
ASKED_FORMS = {'.jpg': ('.ozj', '.jpg'), '.tga': ('.ozt', '.png')}
MAP_OBJECT_FOLDER = re.compile(r'object\d+')
MAP_OBJECT_FILE = re.compile(r'object\d+\.glb')
# World 0 (Lorencia) reads every model it opens from Data/Object1 with Object1's textures (LoadWorldObjects).
WORLD0_OBJECT_FOLDER = 'object1'
MODEL_DATA_FILES = ('Items/Models/*.json', 'Monsters/Models.json')
DATA_PREFIX = 'data/'


def write_atomically(path, data):
    temp = path + '.tmp'
    with open(temp, 'wb') as f:
        f.write(data)
    os.replace(temp, path)


def tree_files(root):
    """Every file under root, relative with '/'."""
    out = []
    for folder, _, names in os.walk(root):
        for name in names:
            out.append(os.path.relpath(os.path.join(folder, name), root).replace(os.sep, '/'))
    return sorted(out)


# ---- 1. convert -------------------------------------------------------------------------------------------------

def convert(root, files, dry_run, report):
    converted = {}  # wrapper relative path -> standard relative path
    present = {f.lower(): f for f in files}
    for rel in files:
        stem, ext = os.path.splitext(rel)
        standard_ext = forms.STANDARD_OF.get(ext.lower())
        if not standard_ext:
            continue
        data = open(os.path.join(root, rel), 'rb').read()
        try:
            image = forms.jpeg_of_ozj(data) if standard_ext == '.jpg' else forms.png_of_ozt(data)
        except forms.Unreadable as e:
            report['kept wrappers'].append(f'{rel}: {e}')
            continue
        target = stem + standard_ext
        existing = present.get(target.lower())
        if existing and open(os.path.join(root, existing), 'rb').read() != image:
            report['conflicts'].append(f'{rel}: {existing} holds another image')
            continue
        target = existing or target
        if not dry_run:
            if not existing:
                write_atomically(os.path.join(root, target), image)
            os.remove(os.path.join(root, rel))
        converted[rel] = target
    report['counts']['converted'] = len(converted)
    return converted


# ---- 2. relink --------------------------------------------------------------------------------------------------

def read_glb(data):
    if data[:4] != GLB_MAGIC:
        raise ValueError('not a GLB')
    length, kind = struct.unpack_from('<I4s', data, GLB_HEADER_SIZE)
    if kind != JSON_CHUNK:
        raise ValueError('first chunk is not JSON')
    start = GLB_HEADER_SIZE + CHUNK_HEADER_SIZE
    return json.loads(data[start:start + length]), data[start + length:]


def write_glb(document, rest, version):
    text = json.dumps(document, separators=(',', ':'), ensure_ascii=False).encode('utf-8')
    text += b' ' * (-len(text) % CHUNK_ALIGNMENT)
    body = struct.pack('<I4s', len(text), JSON_CHUNK) + text + rest
    return struct.pack('<4sII', GLB_MAGIC, version, GLB_HEADER_SIZE + len(body)) + body


def model_texture_folders(root):
    """Data-relative GLB path (lower case) -> its textureFolders (lower case), from the model data files."""
    import glob
    out = {}
    for pattern in MODEL_DATA_FILES:
        for path in glob.glob(os.path.join(root, pattern)):
            for model in json.load(open(path, encoding='utf-8')).get('models', []):
                if 'file' in model and 'textureFolders' in model:
                    file = model['file'].replace('\\', '/').lower()
                    file = file[len(DATA_PREFIX):] if file.startswith(DATA_PREFIX) else file
                    out[file] = [f.replace('\\', '/').strip('/').lower() for f in model['textureFolders']]
    return out


def stored_files(files):
    """(folder lower, stored name lower) -> the file's relative path, and stored name lower -> its folders."""
    at, folders = {}, collections.defaultdict(list)
    for rel in files:
        folder, name = os.path.split(rel.lower())
        at[folder, name] = rel
        folders[name].append(folder)
    return at, folders


def link_target(glb, texture, data_folders, at, folders):
    """(relative path of the file the game reads for `texture` in model `glb`, rule) or (None, reason)."""
    stem, ext = os.path.splitext(texture.lower())
    stored = ASKED_FORMS.get(ext)
    if not stored:
        return None, 'not a .jpg/.tga texture name'
    names = [stem + e for e in stored]

    def in_folder(folder):
        held = [at[folder, n] for n in names if (folder, n) in at]
        standard = [h for h in held if os.path.splitext(h)[1].lower() == stored[1]]
        return (standard or held or [None])[0]

    glb_folder, glb_name = os.path.split(glb.lower())
    if glb.lower() in data_folders:
        for folder in data_folders[glb.lower()]:
            found = in_folder(folder)
            if found:
                return found, 'model data'
        return None, 'missing from its data folders'
    if (MAP_OBJECT_FOLDER.fullmatch(glb_folder) and MAP_OBJECT_FILE.fullmatch(glb_name)) \
            or glb_folder == WORLD0_OBJECT_FOLDER:
        found = in_folder(glb_folder)
        return (found, 'map object') if found else (None, 'missing from its map folder')
    places = {(f, n) for n in names for f in folders.get(n, [])}
    if len({f for f, _ in places}) == 1:
        return in_folder(next(iter(places))[0]), 'one path'
    if not places:
        return None, 'missing'
    return None, 'folder chosen in code, name in several folders'


def relink(root, files, dry_run, report):
    data_folders = model_texture_folders(root)
    at, folders = stored_files(files)
    changed = 0
    for glb in files:
        if not glb.lower().endswith('.glb'):
            continue
        path = os.path.join(root, glb)
        raw = open(path, 'rb').read()
        document, rest = read_glb(raw)
        images = document.setdefault('images', [])
        textures = document.setdefault('textures', [])
        samplers = document.setdefault('samplers', [])
        added = False
        for material in document.get('materials', []):
            texture = (material.get('extras') or {}).get('texture')
            pbr = material.setdefault('pbrMetallicRoughness', {})
            if not texture or 'baseColorTexture' in pbr:
                continue
            target, rule = link_target(glb, texture, data_folders, at, folders)
            if not target:
                report['unlinked'][rule].append(f'{glb}: {texture}')
                continue
            stem, ext = os.path.splitext(target)
            if ext.lower() in forms.STANDARD_OF:  # a wrapper left as it is: no file a viewer opens
                report['unlinked']['texture kept in its wrapper'].append(f'{glb}: {texture}')
                continue
            report['linked'][rule] += 1
            uri = urllib.parse.quote(os.path.relpath(target, os.path.dirname(glb) or '.').replace(os.sep, '/'),
                                     safe='/')
            image = next((i for i, x in enumerate(images) if x.get('uri') == uri), None)
            if image is None:
                images.append({'name': texture, 'uri': uri})
                image = len(images) - 1
            if LINKED_SAMPLER not in samplers:
                samplers.append(dict(LINKED_SAMPLER))
            sampler = samplers.index(LINKED_SAMPLER)
            index = next((i for i, x in enumerate(textures) if x == {'source': image, 'sampler': sampler}), None)
            if index is None:
                textures.append({'source': image, 'sampler': sampler})
                index = len(textures) - 1
            pbr['baseColorTexture'] = {'index': index}
            added = True
        for key in ('images', 'textures', 'samplers'):
            if not document[key]:
                del document[key]
        if added:
            changed += 1
            if not dry_run:
                version = struct.unpack_from('<I', raw, 4)[0]
                write_atomically(path, write_glb(document, rest, version))
    report['counts']['GLBs relinked'] = changed


# ---- 3. lists ---------------------------------------------------------------------------------------------------

def serializations(document):
    """The ways the tree's JSON files are laid out; a file is rewritten only in the one that reproduces it."""
    yield json.dumps(document, indent=1, ensure_ascii=False) + '\n'
    yield json.dumps(document, indent=1, ensure_ascii=False)
    yield json.dumps(document, indent=2, ensure_ascii=False) + '\n'
    yield json.dumps(document, indent=2, ensure_ascii=False)
    if isinstance(document, dict):  # one key per line, its value inline (Maps/Files/Monsters.json)
        lines = [f' {json.dumps(k, ensure_ascii=False)}: {json.dumps(v, ensure_ascii=False)}'
                 for k, v in document.items()]
        body = '{\n' + ',\n'.join(lines) + '\n}'
        yield body + '\n'
        yield body


def renamed(value, names):
    if isinstance(value, str):
        return names.get(value.lower(), value)
    if isinstance(value, list):
        out = [renamed(v, names) for v in value]
        if out != value and all(isinstance(v, str) for v in value) and value == sorted(value):
            out.sort()
        return out
    if isinstance(value, dict):
        return {k: renamed(v, names) for k, v in value.items()}
    return value


def update_lists(root, files, converted, dry_run, report):
    # A list names a file from the game's folder: "Data/Monster/x.OZJ".
    prefix = os.path.basename(os.path.normpath(root))
    names = {}
    for wrapper, standard in converted.items():
        names[f'{prefix}/{wrapper}'.lower()] = f'{prefix}/{standard}'
        names[wrapper.lower()] = standard
    changed = 0
    for rel in files:
        if not rel.lower().endswith('.json'):
            continue
        path = os.path.join(root, rel)
        text = open(path, encoding='utf-8').read()
        if not re.search(r'\.oz[jt]"', text, re.IGNORECASE):
            continue
        document = json.loads(text)
        updated = renamed(document, names)
        if updated == document:
            continue
        layout = next((s for s in serializations(document) if s == text), None)
        if layout is None:
            report['conflicts'].append(f'{rel}: layout not recognised, not rewritten')
            continue
        new_text = next(s for i, s in enumerate(serializations(updated))
                        if i == list(serializations(document)).index(layout))
        changed += 1
        if not dry_run:
            write_atomically(path, new_text.encode('utf-8'))
    report['counts']['JSON files updated'] = changed


# ---- report -----------------------------------------------------------------------------------------------------

def write_report(report, out):
    lines = ['# Standard texture forms', '']
    for k, v in report['counts'].items():
        lines.append(f'- {k}: {v}')
    lines.append(f'- materials linked: {sum(report["linked"].values())} ({dict(report["linked"])})')
    lines.append(f'- materials unlinked: {sum(len(v) for v in report["unlinked"].values())}')
    for title, items in (('Kept wrappers', report['kept wrappers']), ('Conflicts', report['conflicts'])):
        lines += ['', f'## {title} ({len(items)})', ''] + [f'- {x}' for x in items]
    for rule, items in sorted(report['unlinked'].items()):
        lines += ['', f'## Unlinked: {rule} ({len(items)})', ''] + [f'- {x}' for x in items]
    text = '\n'.join(lines) + '\n'
    if out:
        write_atomically(out, text.encode('utf-8'))
    print('\n'.join(lines[:8]))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('data', help='the Data folder of a tree (src/bin/Data)')
    ap.add_argument('--report', help='write the full report (markdown) here')
    ap.add_argument('--dry-run', action='store_true', help='change no file')
    a = ap.parse_args()
    report = {'counts': {}, 'linked': collections.Counter(), 'unlinked': collections.defaultdict(list),
              'kept wrappers': [], 'conflicts': []}
    files = tree_files(a.data)
    converted = convert(a.data, files, a.dry_run, report)
    # The tree as it is after the conversion (or as it would be).
    after = sorted((set(files) - set(converted)) | set(converted.values()))
    relink(a.data, after, a.dry_run, report)
    update_lists(a.data, after, converted, a.dry_run, report)
    write_report(report, a.report)
    return 1 if report['conflicts'] else 0


if __name__ == '__main__':
    sys.exit(main())
