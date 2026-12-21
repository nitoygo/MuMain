#!/usr/bin/env python3
"""Code that names a model's bone or mesh by a number breaks when the model's skeleton or meshes change order; it should
name the bone or part instead (docs/glb-models.md, "Part names and roles"). This counts those numbers in src/source:
BoneTransform[20], Bones[20], RenderMesh(2, ...), Meshs[2], StreamMesh = 2 and LinkBone = 20, and fails when a file has
more of a kind than check_model_index_literals_baseline.txt allows, or fewer (lower the baseline then). Comments and
string literals are not code and are left out.

Usage: check_model_index_literals.py <repo root> [--update]   (--update rewrites the baseline from the code)
"""
import re
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cpp_text import code_only, source_files  # noqa: E402

SUFFIXES = (".cpp", ".h", ".inl")
BASELINE = Path("tests/check_model_index_literals_baseline.txt")
KINDS = {
    "bone": r"\bBone(?:Transform|s)\s*\[\s*\d+\s*\]",
    "link bone": r"\bLinkBone\s*=\s*\d+\b",
    "mesh": r"\b(?:RenderMesh\s*\(\s*\d+\s*,|Meshs\s*\[\s*\d+\s*\]|StreamMesh\s*=\s*\d+\b)",
}
PATTERNS = {name: re.compile(pattern) for name, pattern in KINDS.items()}
SKIPPED_DIRS = {"ThirdParty"}


def count(root):
    counts = Counter()
    for file in source_files(root / "src" / "source", SKIPPED_DIRS, SUFFIXES):
        code = code_only(file.read_text(encoding="utf-8", errors="replace"))
        for name, pattern in PATTERNS.items():
            found = len(pattern.findall(code))
            if found:
                counts[(file.relative_to(root).as_posix(), name)] = found
    return counts


def read_baseline(file):
    allowed = Counter()
    for line in file.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            path, name, number = line.split("\t")
            allowed[(path, name)] = int(number)
    return allowed


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    root = Path(argv[1]).resolve()
    counts = count(root)
    if "--update" in argv:
        lines = ["# check_model_index_literals.py: file<TAB>kind<TAB>how many numbers it may still have. "
                 "Lower it, never raise it."]
        lines += [f"{path}\t{name}\t{n}" for (path, name), n in sorted(counts.items())]
        (root / BASELINE).write_bytes(("\n".join(lines) + "\n").encode("utf-8"))
        return 0
    allowed = read_baseline(root / BASELINE)
    problems = []
    for key in sorted(set(counts) | set(allowed)):
        if counts[key] > allowed[key]:
            problems.append(f"{key[0]}: {counts[key]} {key[1]} number(s), {allowed[key]} allowed; name the bone or "
                            "part instead (docs/glb-models.md, Part names and roles)")
        elif counts[key] < allowed[key]:
            problems.append(f"{key[0]}: {counts[key]} {key[1]} number(s), the baseline still allows {allowed[key]}; "
                            "lower it (check_model_index_literals.py --update)")
    for problem in problems:
        print(problem)
    print(f"{sum(counts.values())} bone and mesh numbers left in code")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
