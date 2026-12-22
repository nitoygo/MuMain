#!/usr/bin/env python3
"""A file in the client's Override folder replaces the shipped file at the same path (docs/content-access.md, "Mounts").
When the shipped file changes, the override still wins and hides the change. src/bin/Override/Bases.json records what
each override was made from, and this check fails when that changed:

- for a file, the git blob hash of the shipped file it replaces;
- for a table Data/Tables.json names, whose copies merge by key, the hash of each shipped entry the override replaces:
  a shipped entry it adds to or leaves alone can change freely, but one it replaces can't, and a new shipped entry
  with a key the override already uses would be hidden by it.

It also fails when an override replaces something Bases.json does not record, or Bases.json names an override or a
shipped file that is gone. Paths match in any case, as content lookups do. A client without an Override folder passes.

Usage: check_override_bases.py <repo root> [--update]   (--update records the shipped files as they are now)
"""
import hashlib
import json
import re
import sys
from pathlib import Path

CLIENT = Path("src/bin")
OVERRIDE = "Override"
MANIFEST = "Bases.json"
TABLES = "Data/Tables.json"
FORMAT_VERSION = 1


def blob_hash(file):
    """The git blob hash of the file as git stores it: a text file (no NUL in its first 8000 bytes, as git's own
    test) is hashed with LF line endings, so a CRLF checkout gives the same hash."""
    data = file.read_bytes()
    if b"\0" not in data[:8000]:
        data = data.replace(b"\r\n", b"\n")
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def entry_hash(entry):
    text = json.dumps(entry, sort_keys=True, separators=(",", ":"), ensure_ascii=False)
    return hashlib.sha1(text.encode("utf-8")).hexdigest()


def read_json(file):
    return json.loads(file.read_text(encoding="utf-8-sig"))


def client_files(client):
    """Shipped files outside the Override folder, by lower-case logical path."""
    files = {}
    for file in client.rglob("*"):
        logical = file.relative_to(client).as_posix()
        if file.is_file() and not logical.lower().startswith(OVERRIDE.lower() + "/"):
            files[logical.lower()] = file
    return files


def overrides(folder):
    return sorted(
        file.relative_to(folder).as_posix()
        for file in folder.rglob("*")
        if file.is_file() and file.relative_to(folder).as_posix() != MANIFEST
    )


def table_layouts(client):
    """(pattern, entries, key) for each table Data/Tables.json names, the Override copy's first, as the game merges
    them; Tables.json itself is a table of "tables" by "files"."""
    layouts = []
    for file in (client / OVERRIDE / TABLES, client / TABLES):
        if file.is_file():
            layouts += [(table["files"], table["entries"], table["key"]) for table in read_json(file).get("tables", [])]
    return [(TABLES, "tables", "files")] + layouts


def layout_of(layouts, logical):
    for pattern, entries, key in layouts:
        expression = "".join("[^/]*" if part == "*" else re.escape(part) for part in re.split(r"(\*)", pattern))
        if re.fullmatch(expression, logical, re.IGNORECASE):
            return entries, key
    return None


def made_from(path, base, override, layouts):
    """What the override at `path` replaces in the shipped `base`: its blob hash, or for a table the hashes of the
    shipped entries it replaces, by key."""
    layout = layout_of(layouts, path)
    if layout is None:
        return blob_hash(base)
    entries, key = layout
    shipped = {str(entry[key]): entry for entry in read_json(base).get(entries, []) if key in entry}
    replaced = {str(entry[key]) for entry in read_json(override).get(entries, []) if key in entry}
    return {name: entry_hash(shipped[name]) for name in sorted(replaced) if name in shipped}


def describe(path, recorded, current):
    """Why the shipped side of `path` no longer matches the record."""
    if not isinstance(recorded, dict) or not isinstance(current, dict):
        return [f"{path} changed since {OVERRIDE}/{path} was made from it"]
    lines = []
    for name in sorted(set(recorded) | set(current)):
        if name not in recorded:
            lines.append(f"{path}: the shipped entry {name} is replaced by {OVERRIDE}/{path}, which was not made from it")
        elif name not in current:
            lines.append(f"{path}: the entry {name} that {OVERRIDE}/{path} replaced is no longer shipped or replaced")
        elif recorded[name] != current[name]:
            lines.append(f"{path}: the shipped entry {name} changed since {OVERRIDE}/{path} was made from it")
    return lines


def read_manifest(file):
    if not file.exists():
        return {}
    data = read_json(file)
    return {entry["path"]: entry.get("entries", entry.get("base")) for entry in data.get("bases", [])}


def write_manifest(file, bases):
    records = []
    for path in sorted(bases, key=str.lower):
        value = bases[path]
        records.append({"path": path, "entries": value} if isinstance(value, dict) else {"path": path, "base": value})
    data = {"formatVersion": FORMAT_VERSION, "bases": records}
    file.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    client = Path(argv[1]) / CLIENT
    folder = client / OVERRIDE
    if not folder.is_dir():
        return 0
    shipped = client_files(client)
    layouts = table_layouts(client)
    manifest = folder / MANIFEST
    recorded = read_manifest(manifest)
    current = {path: made_from(path, shipped[path.lower()], folder / path, layouts)
               for path in overrides(folder) if path.lower() in shipped}

    if "--update" in argv[2:]:
        write_manifest(manifest, current)
        print(f"{manifest}: {len(current)} overridden files recorded")
        return 0

    problems = []
    for path in sorted(current):
        if path not in recorded:
            problems.append(f"{OVERRIDE}/{path} replaces {path}, which {MANIFEST} does not name")
        elif recorded[path] != current[path]:
            problems += describe(path, recorded[path], current[path])
    present = set(overrides(folder))
    for path in sorted(recorded):
        if path not in present:
            problems.append(f"{MANIFEST} names {OVERRIDE}/{path}, which is not there")
        elif path.lower() not in shipped:
            problems.append(f"{OVERRIDE}/{path} replaces a file the client no longer ships")

    for problem in problems:
        print(problem)
    if problems:
        print(f"Bring the shipped changes into the override (or drop what it replaces), then run "
              f"tests/check_override_bases.py <repo root> --update and commit {CLIENT.as_posix()}/{OVERRIDE}/{MANIFEST}.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
