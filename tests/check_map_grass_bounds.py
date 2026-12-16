"""Fails when a terrain tile id is added to BITMAP_MAPGRASS outside MapGrassTexture.

A tile id is a byte, but only ids 0 to MAX_MAP_TILES - 1 have a grass texture; BITMAP_MAPGRASS + id for a higher id
lands in the textures after the grass range (water, rain). MapGrassTexture (Core/Globals/_TextureIndex.h) gives -1
for those ids. A literal offset (the fixed TileGrass loads) is fine.
"""

import pathlib
import re
import sys

UNBOUNDED = re.compile(r"\bBITMAP_MAPGRASS\s*\+\s*(?!\d+\b)[A-Za-z_(]")
DEFINES_HELPER = "Core/Globals/_TextureIndex.h"


def find_unbounded(text):
    return [number for number, line in enumerate(text.splitlines(), 1) if UNBOUNDED.search(line)]


def main(root):
    found = []
    for folder in ("src/source", "src/MuEditor"):
        for path in sorted((root / folder).rglob("*")):
            relative = path.relative_to(root).as_posix()
            if path.suffix in (".cpp", ".h") and not relative.endswith(DEFINES_HELPER):
                text = path.read_text(encoding="utf-8", errors="replace")
                found += [f"{relative}:{line}" for line in find_unbounded(text)]
    for place in found:
        print(f"{place}: BITMAP_MAPGRASS + a tile id can leave the grass range; use MapGrassTexture")
    return 1 if found else 0


if __name__ == "__main__":
    assert find_unbounded("int Texture = BITMAP_MAPGRASS + TerrainMappingLayer1[TerrainIndex1];") == [1]
    assert find_unbounded("LoadBitmap(FileName, BITMAP_MAPGRASS + tile, GL_NEAREST);") == [1]
    assert find_unbounded("LoadBitmap(FileName, BITMAP_MAPGRASS + 1, GL_NEAREST);") == []
    assert find_unbounded("const int Texture = MapGrassTexture(TerrainMappingLayer1[TerrainIndex1]);") == []
    sys.exit(main(pathlib.Path(sys.argv[1])))
