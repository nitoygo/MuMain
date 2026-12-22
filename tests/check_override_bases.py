#!/usr/bin/env python3
"""A file in the client's Override folder replaces the shipped file at the same path (docs/content-access.md, "Mounts").
When the shipped file changes, the override still wins and hides the change. src/bin/Override/Bases.json records the
git blob hash of the shipped file each override was made from; this check fails when:

- an override replaces a shipped file that Bases.json does not name;
- the shipped file no longer matches its recorded hash (it changed: bring the change into the override);
- the shipped file is gone, or Bases.json names an override that is gone.

Paths match in any case, as content lookups do. A client without an Override folder passes.

Usage: check_override_bases.py <repo root> [--update]   (--update records the shipped files as they are now)
"""
import hashlib
import json
import sys
from pathlib import Path

CLIENT = Path("src/bin")
OVERRIDE = "Override"
MANIFEST = "Bases.json"
FORMAT_VERSION = 1


def blob_hash(file):
    """The git blob hash of the file as git stores it: a text file (no NUL in its first 8000 bytes, as git's own
    test) is hashed with LF line endings, so a CRLF checkout gives the same hash."""
    data = file.read_bytes()
    if b"\0" not in data[:8000]:
        data = data.replace(b"\r\n", b"\n")
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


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


def read_manifest(file):
    if not file.exists():
        return {}
    data = json.loads(file.read_text(encoding="utf-8"))
    return {entry["path"]: entry["base"] for entry in data.get("bases", [])}


def write_manifest(file, bases):
    data = {"formatVersion": FORMAT_VERSION,
            "bases": [{"path": path, "base": bases[path]} for path in sorted(bases, key=str.lower)]}
    file.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8", newline="\n")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    client = Path(argv[1]) / CLIENT
    folder = client / OVERRIDE
    if not folder.is_dir():
        return 0
    shipped = client_files(client)
    manifest = folder / MANIFEST
    recorded = read_manifest(manifest)

    if "--update" in argv[2:]:
        bases = {path: blob_hash(shipped[path.lower()]) for path in overrides(folder) if path.lower() in shipped}
        write_manifest(manifest, bases)
        print(f"{manifest}: {len(bases)} overridden files recorded")
        return 0

    problems = []
    present = set(overrides(folder))
    for path in sorted(present):
        base = shipped.get(path.lower())
        if base is None:
            continue
        if path not in recorded:
            problems.append(f"{OVERRIDE}/{path} replaces {base.relative_to(client).as_posix()}, "
                            f"which {MANIFEST} does not name")
        elif blob_hash(base) != recorded[path]:
            problems.append(f"{base.relative_to(client).as_posix()} changed since {OVERRIDE}/{path} was made from it")
    for path in sorted(recorded):
        if path not in present:
            problems.append(f"{MANIFEST} names {OVERRIDE}/{path}, which is not there")
        elif path.lower() not in shipped:
            problems.append(f"{OVERRIDE}/{path} replaces a file the client no longer ships")

    for problem in problems:
        print(problem)
    if problems:
        print(f"Bring the shipped file's changes into the override (or drop the override), then run "
              f"tests/check_override_bases.py <repo root> --update and commit {CLIENT.as_posix()}/{OVERRIDE}/{MANIFEST}.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
