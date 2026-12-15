"""Fails when a literal 159 or 160 bounds a map object type in the client sources.

The object types a map has come from Data/Maps/Maps.json (objectTypes) under the MAX_WORLD_OBJECTS ceiling; a
hard-coded 159 or 160 next to an object type would bring back the old fixed limit.
"""

import pathlib
import re
import sys

# A comparison of something named like an object type (Type, type, objectType, ...) with 159 or 160, either side.
BOUND = re.compile(
    r"(?:\b\w*[Tt]ype\w*\s*(?:<=?|>=?)\s*1(?:59|60)\b)|(?:\b1(?:59|60)\s*(?:<=?|>=?)\s*\w*[Tt]ype\w*\b)"
    r"|(?:MaxMapObjectType\s*=\s*1(?:59|60)\b)|(?:MAX_WORLD_OBJECTS\s*=\s*1(?:59|60)\b)"
)


def find_bounds(text):
    return [number for number, line in enumerate(text.splitlines(), 1) if BOUND.search(line)]


def main(root):
    found = []
    for folder in ("src/source", "src/MuEditor"):
        for path in sorted((root / folder).rglob("*")):
            if path.suffix in (".cpp", ".h"):
                text = path.read_text(encoding="utf-8", errors="replace")
                found += [f"{path.relative_to(root).as_posix()}:{line}" for line in find_bounds(text)]
    for place in found:
        print(f"{place}: a literal 159/160 bounds an object type; use the map's objectTypes or MAX_WORLD_OBJECTS")
    return 1 if found else 0


if __name__ == "__main__":
    assert find_bounds("if (o->Type < 160)") == [1]
    assert find_bounds("if (160 > objectType)") == [1]
    assert find_bounds("constexpr int MaxMapObjectType = 159;") == [1]
    assert find_bounds("if (o->Type < MAX_WORLD_OBJECTS)") == []
    assert find_bounds("x = 160;") == []
    sys.exit(main(pathlib.Path(sys.argv[1])))
