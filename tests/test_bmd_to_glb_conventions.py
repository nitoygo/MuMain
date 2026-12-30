#!/usr/bin/env python3
"""What bmd_to_glb.py writes under conventions 1 and 2 (tools/BmdToGlb/FORMAT.md), on the test BMDs, and that
glb_conventions.py upgrade turns a conventions 1 file into the conventions 2 file the converter writes."""
import json
import os
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools" / "BmdToGlb"))
import bmd_to_glb  # noqa: E402
import glb_conventions  # noqa: E402
import texture_forms  # noqa: E402  (bmd_to_glb puts tools/Textures on the path)

YETI = ROOT / "tests" / "render" / "data" / "Monster14.bmd"


def glb_json(path):
    data = Path(path).read_bytes()
    length = struct.unpack_from("<I", data, 12)[0]
    return json.loads(data[20:20 + length])


with tempfile.TemporaryDirectory() as folder:
    one, two = os.path.join(folder, "one.glb"), os.path.join(folder, "two.glb")
    bmd_to_glb.convert(str(YETI), one, conventions=1)
    bmd_to_glb.convert(str(YETI), two)
    j1, j2 = glb_json(one), glb_json(two)
    assert j1["asset"]["extras"]["mu"]["conventions"] == 1, "conventions 1 say so"
    assert j2["asset"]["extras"]["mu"]["conventions"] == 2, "conventions 2 by default"
    lod1 = [n for n in j1["nodes"] if n.get("name") == "LOD0"][0]
    lod2 = [n for n in j2["nodes"] if n.get("name") == "LOD0"][0]
    assert lod1.get("extras") == {"lod": 0}, "conventions 1 mark LOD 0 in extras"
    assert "extras" not in lod2, "conventions 2 leave LOD 0 unmarked (coarser LODs are MSFT_lod)"
    assert [n.get("name") for n in j1["nodes"]] == [n.get("name") for n in j2["nodes"]], "ASCII names are the same"
    assert glb_conventions.main(["upgrade", one]) == 0
    assert Path(one).read_bytes() == Path(two).read_bytes(), "an upgraded file is the converter's conventions 2 file"
    assert glb_conventions.main(["check", one]) == 0, "an upgraded file passes the check"
    try:
        bmd_to_glb.convert(str(YETI), two, conventions=3)
        raise AssertionError("conventions 3 is refused")
    except ValueError:
        pass

# Names: the BMD's bytes (one code point per byte) decoded from its code page; a character a fixed field cut is dropped.
korean = "\uba38\ub9ac"  # "head"
as_bytes = korean.encode("cp949").decode("latin-1")
assert bmd_to_glb.utf8_name(as_bytes) == korean, "a Korean name decodes"
assert bmd_to_glb.utf8_name(as_bytes[:-1]) == korean[:-1], "a name cut inside its last character drops that byte"
assert bmd_to_glb.utf8_name("Bip01 Head") == "Bip01 Head", "ASCII stays"

# Holes: a texture with a pixel the alpha test drops (alpha 63 and below) is MASK, one without is not.
with tempfile.TemporaryDirectory() as folder:
    solid = bytes([1, 2, 3, 255]) * 3 + bytes([1, 2, 3, 64])
    holed = bytes([1, 2, 3, 255]) * 3 + bytes([1, 2, 3, 63])
    Path(folder, "solid.png").write_bytes(texture_forms.png(2, 2, solid))
    Path(folder, "holed.png").write_bytes(texture_forms.png(2, 2, holed))
    assert not bmd_to_glb.has_holes(bmd_to_glb.texture_rgba([folder], "solid.tga")), "alpha 64 is kept"
    assert bmd_to_glb.has_holes(bmd_to_glb.texture_rgba([folder], "holed.tga")), "alpha 63 is dropped"
    assert bmd_to_glb.texture_rgba([folder], "solid.jpg") is None, "a JPEG texture has no alpha"
    assert bmd_to_glb.texture_rgba([folder], "missing.tga") is None, "a missing texture has no holes"

# End to end: a linked .tga texture with holes makes its material MASK under conventions 2 only; the .jpg stays OPAQUE.
CRAB = ROOT / "tests" / "render" / "data" / "Monster33.bmd"  # rt03.jpg, tgh03.tga
with tempfile.TemporaryDirectory() as folder:
    Path(folder, "rt03.jpg").write_bytes(b"")
    Path(folder, "tgh03.png").write_bytes(texture_forms.png(2, 2, bytes([1, 2, 3, 255]) * 3 + bytes([1, 2, 3, 0])))
    one, two = os.path.join(folder, "one.glb"), os.path.join(folder, "two.glb")
    bmd_to_glb.convert(str(CRAB), one, link=[folder], conventions=1)
    bmd_to_glb.convert(str(CRAB), two, link=[folder])
    modes1 = [(m["name"], m["alphaMode"], m.get("alphaCutoff")) for m in glb_json(one)["materials"]]
    modes2 = [(m["name"], m["alphaMode"], m.get("alphaCutoff")) for m in glb_json(two)["materials"]]
    assert modes1 == [("rt03", "OPAQUE", None), ("tgh03", "OPAQUE", None)], modes1
    assert modes2 == [("rt03", "OPAQUE", None), ("tgh03", "MASK", 0.25)], modes2
    assert glb_conventions.main(["check", one]) == 1, "a conventions 1 file fails the check"
    assert glb_conventions.main(["upgrade", one]) == 0
    assert Path(one).read_bytes() == Path(two).read_bytes(), "the upgrade reads the linked texture's holes"

# A converted file's BMD names (one code point per byte) decode; a file made elsewhere only takes the marker, and its
# name with a code point read as a byte under conventions 1 is refused.
korean_file = {"asset": {"generator": "MuMain bmd_to_glb", "extras": {"mu": {"conventions": 1, "name": as_bytes}}},
               "nodes": [{"name": "mu_root"}, {"name": as_bytes}, {"name": "LOD0", "extras": {"lod": 0}}],
               "skins": [{"name": as_bytes}], "scenes": [{"name": as_bytes}], "materials": []}
glb_conventions.upgrade_document("k.glb", korean_file, b"")
assert korean_file["asset"]["extras"]["mu"] == {"conventions": 2, "name": korean}, korean_file["asset"]
assert [n["name"] for n in korean_file["nodes"]] == ["mu_root", korean, "LOD0"], korean_file["nodes"]
assert "extras" not in korean_file["nodes"][2], "extras.lod 0 goes"
assert korean_file["skins"][0]["name"] == korean and korean_file["scenes"][0]["name"] == korean
blender = {"asset": {"generator": "Khronos glTF Blender I/O"}, "nodes": [{"name": "Bone"}], "materials": []}
glb_conventions.upgrade_document("b.glb", blender, b"")
assert blender["asset"]["extras"] == {"mu": {"conventions": 2}}, blender["asset"]
try:
    glb_conventions.upgrade_document("e.glb", {"asset": {}, "nodes": [{"name": "\u00e9"}]}, b"")
    raise AssertionError("a name with a code point read as a byte is refused")
except ValueError:
    pass
try:
    glb_conventions.upgrade_document("l.glb", {"asset": {}, "nodes": [{"name": "a", "extras": {"lod": 1}}]}, b"")
    raise AssertionError("a coarser LOD in extras is refused (MSFT_lod)")
except ValueError:
    pass

print("bmd_to_glb conventions hold")
