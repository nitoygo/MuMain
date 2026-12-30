"""Says what changed inside glTF binaries, as text a reviewer can read where GitHub shows "binary file changed".

  python -I tools/BmdToGlb/glb_diff.py report BASE [HEAD] [--limit N] [-- <path>...]
      Compares every .glb that differs between two git revisions (HEAD omitted: the working tree) and prints one
      Markdown summary: each kind of change once, with how many files have it and a few of them. Names of nodes,
      materials (parts), meshes, animations and skins are compared by name; anything else in the JSON chunk is
      reported by its path with indices written as #; the binary chunk is compared as a whole.
  python -I tools/BmdToGlb/glb_diff.py textconv <file>
      Prints a file's JSON chunk, indented, and its binary chunk's size and hash. With
        git config diff.glb.textconv "python -I tools/BmdToGlb/glb_diff.py textconv"
      `git diff` shows .glb changes as text (.gitattributes gives *.glb that driver). GitHub ignores it.
"""
import hashlib, json, os, re, subprocess, sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_parts import parse

# glTF arrays whose items have names: compared by name, not by position.
NAMED = (('nodes', 'node'), ('materials', 'part'), ('meshes', 'mesh'), ('animations', 'animation'),
         ('skins', 'skin'), ('images', 'image'))
EXAMPLES = 3


def changes(old, new):
    """What changed from one file's bytes to another's, as lines that read the same for every file with that change."""
    if old is None:
        return ['file added']
    if new is None:
        return ['file removed']
    (a, a_bin), (b, b_bin) = parse(old, 'base'), parse(new, 'head')
    lines = []
    for key, label in NAMED:
        names_a = [item.get('name') for item in a.get(key, [])]
        names_b = [item.get('name') for item in b.get(key, [])]
        if names_a == names_b:
            continue
        if len(names_a) == len(names_b):
            lines += [f'{label} renamed: {renaming(x, y)}' for x, y in zip(names_a, names_b) if x != y]
        else:
            lines += [f'{label} added: {n!r}' for n in names_b if n not in names_a]
            lines += [f'{label} removed: {n!r}' for n in names_a if n not in names_b]
            lines.append(f'{key} count {len(names_a)} -> {len(names_b)}')
    lines += sorted(set(deep(a, b, '')))
    if a_bin != b_bin:
        lines.append('binary chunk changed' if len(a_bin) == len(b_bin) else 'binary chunk changed size')
    return lines


def renaming(old, new):
    """A rename that only adds or drops an ending reads as that ending, so all such renames count as one change."""
    if isinstance(old, str) and isinstance(new, str) and old and new:
        if old.startswith(new):
            return f"'<name>{old[len(new):]}' -> '<name>'"
        if new.startswith(old):
            return f"'<name>' -> '<name>{new[len(old):]}'"
    return f'{old!r} -> {new!r}'


def deep(a, b, path):
    """Paths under which two JSON values differ, indices as #; names of NAMED items are left to changes()."""
    if isinstance(a, dict) and isinstance(b, dict):
        for k in a.keys() | b.keys():
            if k == 'name' and re.fullmatch(r'/(%s)/#' % '|'.join(n for n, _ in NAMED), path):
                continue
            if k not in a or k not in b:
                yield f'{path}/{k} {"added" if k in b else "removed"}'
            else:
                yield from deep(a[k], b[k], f'{path}/{k}')
    elif isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            if path[1:] not in dict(NAMED):
                yield f'{path} count changed'
        else:
            for x, y in zip(a, b):
                yield from deep(x, y, f'{path}/#')
    elif a != b:
        yield f'{path} changed'


class Revision:
    """Reads files of one git revision through one `git cat-file --batch`; None for a revision means the working tree."""

    def __init__(self, rev):
        self.rev = rev
        self.git = rev and subprocess.Popen(['git', 'cat-file', '--batch'], stdin=subprocess.PIPE,
                                            stdout=subprocess.PIPE)

    def read(self, path):
        if not self.rev:
            return Path(path).read_bytes() if Path(path).exists() else None
        self.git.stdin.write(f'{self.rev}:{path}\n'.encode('utf-8'))
        self.git.stdin.flush()
        header = self.git.stdout.readline().split()
        if header[-1] == b'missing':
            return None
        data = self.git.stdout.read(int(header[2]))
        self.git.stdout.read(1)
        return data


def report(base, head, paths, limit=40):
    files = subprocess.run(['git', 'diff', '-z', '--name-only', '--no-renames', base] + ([head] if head else []) +
                           ['--'] + (paths or ['*.glb']), capture_output=True, check=True).stdout.decode('utf-8')
    files = [f for f in files.split('\0') if f.lower().endswith('.glb')]
    old, new = Revision(base), Revision(head)
    seen = defaultdict(list)
    unchanged = 0
    for f in files:
        lines = changes(old.read(f), new.read(f))
        unchanged += not lines
        for line in dict.fromkeys(lines):
            seen[line].append(f)
    print(f'## GLB changes: {base} -> {head or "working tree"}\n')
    print(f'{len(files)} files differ' + (f' ({unchanged} only in bytes git compares, not in content)' if unchanged
                                          else '') + '.\n')
    if not seen:
        return
    kinds = defaultdict(set)
    for line, where in seen.items():
        kinds[line.split(':')[0] if ':' in line else line].update(where)
    print('| Files | Kind of change |\n|---:|---|')
    for kind, where in sorted(kinds.items(), key=lambda kv: (-len(kv[1]), kv[0])):
        print(f'| {len(where)} | {kind} |')
    rows = sorted(seen.items(), key=lambda kv: (-len(kv[1]), kv[0]))
    print('\n| Files | Change | For example |\n|---:|---|---|')
    for line, where in rows[:limit]:
        names = ', '.join(f'{Path(w).parent.name}/{Path(w).name}' for w in where[:EXAMPLES]) + (', ...' if len(where) > EXAMPLES else '')
        print(f'| {len(where)} | `{line}` | {names} |')
    if len(rows) > limit:
        print(f'\n{len(rows) - limit} more changes, each in fewer files (--limit N shows more).')


def textconv(data, name):
    """A file's JSON chunk, indented, and its binary chunk's size and hash, as UTF-8 (git reads textconv output as
    UTF-8; conventions 2 names are any Unicode, which the console's code page may not hold)."""
    document, rest = parse(data, name)
    text = json.dumps(document, indent=1, ensure_ascii=False)
    return f'{text}\nbinary chunk: {len(rest)} bytes, sha256 {hashlib.sha256(rest).hexdigest()}\n'.encode()


def self_check():
    def glb(document, bin_=b''):
        text = json.dumps(document).encode()
        text += b' ' * (-len(text) % 4)
        body = len(text).to_bytes(4, 'little') + b'JSON' + text + bin_
        return b'glTF' + (2).to_bytes(4, 'little') + (12 + len(body)).to_bytes(4, 'little') + body
    base = {'nodes': [{'name': 'Bip01'}], 'materials': [{'name': 'Deye'}], 'asset': {'version': '2.0'}}
    renamed = {'nodes': [{'name': 'Bip01'}], 'materials': [{'name': 'glow'}], 'asset': {'version': '2.0'}}
    attached = {'nodes': [{'name': 'Bip01', 'children': [1]}, {'name': 'attach.hand'}],
                'materials': [{'name': 'Deye'}], 'asset': {'version': '2.0'}}
    assert changes(glb(base), glb(base)) == []
    assert changes(glb(base), glb(renamed)) == ["part renamed: 'Deye' -> 'glow'"], changes(glb(base), glb(renamed))
    assert renaming('hide.jpg', 'hide') == "'<name>.jpg' -> '<name>'"
    got = changes(glb(base), glb(attached))
    assert got == ["node added: 'attach.hand'", 'nodes count 1 -> 2'], got
    assert changes(glb(base, b'\0' * 8), glb(base, b'\1' * 8)) == ['binary chunk changed']
    assert changes(None, glb(base)) == ['file added']
    korean = {'nodes': [{'name': '\ubc14\uc774\ud154'}], 'asset': {'version': '2.0'}}
    assert '"\ubc14\uc774\ud154"' in textconv(glb(korean), 'korean.glb').decode('utf-8')


def main(argv):
    sys.stdout.reconfigure(encoding='utf-8')
    if argv[:1] == ['textconv'] and len(argv) == 2:
        sys.stdout.flush()
        sys.stdout.buffer.write(textconv(Path(argv[1]).read_bytes(), argv[1]))
        return 0
    if argv[:1] == ['report'] and len(argv) >= 2:
        rest = argv[1:]
        paths = rest[rest.index('--') + 1:] if '--' in rest else []
        revs = rest[:rest.index('--')] if '--' in rest else rest
        limit = 40
        if '--limit' in revs:
            at = revs.index('--limit')
            limit = int(revs[at + 1])
            del revs[at:at + 2]
        self_check()
        report(revs[0], revs[1] if len(revs) > 1 else None, paths, limit)
        return 0
    if argv[:1] == ['self-check']:
        self_check()
        print('ok')
        return 0
    print(__doc__)
    return 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
