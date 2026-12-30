"""Brings glTF binaries to the newest `mu` conventions (FORMAT.md, Conventions 2) without the BMDs they came from.

  python -I tools/BmdToGlb/glb_conventions.py upgrade <file-or-folder>...
      Rewrites each file below conventions 2 as bmd_to_glb.py --conventions 2 would have written it: names in UTF-8,
      a material whose texture has holes as MASK, no extras.lod 0, asset.extras.mu.conventions 2. A file the converter
      wrote decodes its BMD names (the model's, the bones'); a file made elsewhere already names in UTF-8 and only
      takes the marker. Files at conventions 2 are left as they are.
  python -I tools/BmdToGlb/glb_conventions.py check <file-or-folder>...
      Fails when a file is below conventions 2.

Only the JSON chunk changes; the binary chunk is kept byte for byte. The texture of a material is read from its linked
image's folder or from the image the file embeds, as the converter reads it.
"""
import json, os, struct, sys, urllib.parse
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bmd_to_glb  # noqa: E402  (puts tools/Textures on the path)
import texture_forms  # noqa: E402

NEWEST = max(bmd_to_glb.CONVENTIONS)
CONVERTER = 'MuMain bmd_to_glb'


def read(path):
    data = Path(path).read_bytes()
    magic, version, _ = struct.unpack_from('<III', data, 0)
    length, kind = struct.unpack_from('<II', data, 12)
    if magic != 0x46546C67 or version != 2 or kind != 0x4E4F534A:
        raise ValueError(f'{path}: not a glTF 2.0 binary with a JSON chunk first')
    return json.loads(data[20:20 + length]), data[20 + length:]


def write(path, document, rest):
    # As bmd_to_glb.Glb.write, so an upgraded file is the one the converter writes.
    text = json.dumps(document, separators=(',', ':')).encode()
    text += b' ' * (-len(text) % 4)
    Path(path).write_bytes(struct.pack('<III', 0x46546C67, 2, 20 + len(text) + len(rest)) +
                           struct.pack('<II', len(text), 0x4E4F534A) + text + rest)


def mu_of(document):
    mu = document.get('asset', {}).get('extras', {}).get('mu')
    return mu if isinstance(mu, dict) else None


def conventions_of(document):
    mu = mu_of(document)
    value = mu.get('conventions') if mu else None
    return value if isinstance(value, int) else 1


def embedded_rgba(document, rest, image):
    """(width, height, rgba) of an image the file embeds as PNG, None for another or one the tools can't read."""
    if image.get('mimeType') != 'image/png' or 'bufferView' not in image:
        return None
    view = document['bufferViews'][image['bufferView']]
    start = 8 + view.get('byteOffset', 0)  # rest starts at the BIN chunk's header
    try:
        return texture_forms.png_rgba(rest[start:start + view['byteLength']])
    except ValueError:
        return None


def holes(path, document, rest, material):
    """Whether the game's alpha test cuts holes in the material's texture, read as the converter reads it."""
    texture = (material.get('extras') or {}).get('texture')
    source = material.get('pbrMetallicRoughness', {}).get('baseColorTexture')
    if texture is None or source is None:
        return False
    image = document['images'][document['textures'][source['index']]['source']]
    if 'uri' in image:
        linked = Path(path).parent / urllib.parse.unquote(image['uri'])
        return bmd_to_glb.has_holes(bmd_to_glb.texture_rgba([str(linked.parent)], texture))
    if os.path.splitext(texture)[1].lower() != '.tga':
        return False
    return bmd_to_glb.has_holes(embedded_rgba(document, rest, image))


def upgrade_document(path, document, rest):
    """The document at the newest conventions; raises ValueError for what the conventions can't say alike."""
    mu = mu_of(document)
    if mu is not None and document['asset'].get('generator') == CONVERTER:
        old = mu.get('name', '')
        new = bmd_to_glb.utf8_name(old)
        mu['name'] = new
        for node in document.get('nodes', []):
            if 'name' in node:
                node['name'] = bmd_to_glb.utf8_name(node['name'])
        for skin in document.get('skins', []):
            if skin.get('name') == old:
                skin['name'] = new
        for scene in document.get('scenes', []):
            if scene.get('name') == old:
                scene['name'] = new
    else:
        names = [n.get('name', '') for key in ('nodes', 'materials') for n in document.get(key, [])]
        if any(0x80 <= ord(c) <= 0xFF for name in names for c in name):
            raise ValueError(f'{path}: a name of a file made elsewhere holds a code point 0x80-0xFF, read as a byte '
                             'under conventions 1; rename it first')
    for node in document.get('nodes', []):
        extras = node.get('extras')
        if isinstance(extras, dict) and 'lod' in extras:
            if extras['lod'] != 0:
                raise ValueError(f'{path}: node {node.get("name")} has extras.lod {extras["lod"]}; write it as MSFT_lod')
            del extras['lod']
            if not extras:
                del node['extras']
    for material in document.get('materials', []):
        if material.get('alphaMode', 'OPAQUE') == 'OPAQUE' and holes(path, document, rest, material):
            material['alphaMode'], material['alphaCutoff'] = 'MASK', bmd_to_glb.ALPHA_CUTOFF
    if mu is None:
        document['asset'].setdefault('extras', {})['mu'] = {'conventions': NEWEST}
    else:
        mu['conventions'] = NEWEST


def files_of(targets):
    for target in targets:
        path = Path(target)
        if path.is_dir():
            yield from sorted(p for p in path.rglob('*') if p.suffix.lower() == '.glb')
        else:
            yield path


def main(argv):
    if len(argv) < 2 or argv[0] not in ('upgrade', 'check'):
        print(__doc__, file=sys.stderr)
        return 2
    command, targets = argv[0], argv[1:]
    below, changed, failed = [], 0, 0
    for path in files_of(targets):
        try:
            document, rest = read(path)
            if conventions_of(document) >= NEWEST:
                continue
            if command == 'check':
                below.append(path)
                continue
            upgrade_document(path, document, rest)
            write(path, document, rest)
            changed += 1
        except (ValueError, KeyError, IndexError, UnicodeDecodeError) as e:
            print(f'{path}: {e}', file=sys.stderr)
            failed += 1
    if command == 'check':
        for path in below:
            print(f'{path}: conventions {conventions_of(read(path)[0])}, below {NEWEST} '
                  '(python -I tools/BmdToGlb/glb_conventions.py upgrade <file>)', file=sys.stderr)
        return 1 if below or failed else 0
    print(f'{changed} files upgraded to conventions {NEWEST}, {failed} failed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
