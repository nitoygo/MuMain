#!/usr/bin/env python3
"""Game code includes only the UI headers check_core_ui_includes_allowed.txt lists, in no more files than it allows.

The windows (src/source/UI/) build as their own library, MuUI, and the rest of the game (src/source outside UI/ and
ThirdParty/) as MuClient. Each header of UI/ that game code includes is a place where the game still depends on the
windows: the facades (UI::Chat, UI::Dialogs, UI::Windows), the server update functions the packet handlers call, and
the window objects and globals game code has not yet stopped naming. The allowance lists each with the number of game
files that may include it and the reason, so the boundary can only tighten:

- A game file that includes a UI header the allowance does not list fails.
- A header included by more game files than allowed fails.
- A header included by fewer game files than allowed, or by none, fails until its count is lowered or its line dropped
  (--update rewrites the counts and drops the unused lines; it never adds a header).

An include that names a header outside src/source/UI/ (the editor's own UI/ folder, for one) is not counted.

Usage: check_core_ui_includes.py <repo root> [--update]
"""
import re
import sys
from pathlib import Path

SUFFIXES = (".cpp", ".h", ".inl")
SKIPPED_DIRS = {"ThirdParty", "UI"}
ALLOWANCE = Path("tests/check_core_ui_includes_allowed.txt")
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"(UI/[^"]+)"', re.M)


def game_files(source_root):
    found = []
    for path in sorted(source_root.rglob("*")):
        relative = path.relative_to(source_root)
        if path.suffix in SUFFIXES and path.is_file() and relative.parts[0] not in SKIPPED_DIRS:
            found.append(path)
    return found


def includers(root):
    """Each UI header game code includes, with the game files that include it."""
    source_root = root / "src" / "source"
    found = {}
    for file in game_files(source_root):
        text = file.read_text(encoding="utf-8", errors="replace")
        for header in sorted(set(INCLUDE.findall(text))):
            if (source_root / header).is_file():
                found.setdefault(header, []).append(file.relative_to(root).as_posix())
    return found


def read_allowance(file):
    allowed = {}
    if file.is_file():
        for line in file.read_text(encoding="utf-8").splitlines():
            if line.strip() and not line.startswith("#"):
                header, count, reason = line.split("\t", 2)
                allowed[header] = (int(count), reason)
    return allowed


def problems(found, allowed):
    reported = []
    for header in sorted(set(found) | set(allowed)):
        files = found.get(header, [])
        if header not in allowed:
            reported += [f"{path}: includes {header}, which game code may not include; reach the UI through a facade "
                         f"(UI::Chat, UI::Dialogs, UI::Windows) or a core interface" for path in files]
            continue
        may = allowed[header][0]
        if len(files) > may:
            reported.append(f"{header}: included by {len(files)} game files, {may} allowed: " + ", ".join(files))
        elif len(files) < may:
            reported.append(f"{header}: included by {len(files)} game files, the allowance still allows {may}; lower "
                            "it (check_core_ui_includes.py --update)")
    return reported


def write_allowance(file, found, allowed):
    lines = [line for line in file.read_text(encoding="utf-8").splitlines() if line.startswith("#")]
    for header, (_, reason) in sorted(allowed.items()):
        count = len(found.get(header, []))
        if count:
            lines.append(f"{header}\t{count}\t{reason}")
    file.write_bytes(("\n".join(lines) + "\n").encode("utf-8"))


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    root = Path(argv[1]).resolve()
    found = includers(root)
    allowed = read_allowance(root / ALLOWANCE)
    if "--update" in argv:
        write_allowance(root / ALLOWANCE, {h: f for h, f in found.items() if h in allowed}, allowed)
        return 0
    reported = problems(found, allowed)
    for problem in reported:
        print(problem)
    print(f"{len(found)} UI headers included by game code, {sum(len(f) for f in found.values())} includes")
    return 1 if reported else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
