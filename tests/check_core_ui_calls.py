#!/usr/bin/env python3
"""Code outside UI/ reaches the UI through its facade functions, never through the window objects:

- System log lines go through UI::Chat (UI/Chat/ChatMessages.h), not g_pSystemLogBox.

A different UI can then take the game's messages by implementing the facades, without the game naming its windows.
UI windows that still live outside UI/ are UI code and may use the windows directly.

Usage: check_core_ui_calls.py <repo root>
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cpp_text import code_only, source_files  # noqa: E402

SUFFIXES = (".cpp", ".h", ".inl")
SKIPPED_DIRS = {"ThirdParty", "UI"}
# UI windows whose files are still outside UI/.
WINDOW_FILES = {"src/source/Guild/GuildInfoWindow.cpp"}

RULES = (
    (re.compile(r"\bg_pSystemLogBox\b"), "UI::Chat::PostSystem, HasSystemLine or ClearSystemLog"),
)


def problems(root):
    found = []
    for file in source_files(root / "src" / "source", SKIPPED_DIRS, SUFFIXES):
        path = file.relative_to(root).as_posix()
        if path in WINDOW_FILES:
            continue
        text = code_only(file.read_text(encoding="utf-8", errors="replace"))
        for pattern, fix in RULES:
            found += [f"{path}:{text.count(chr(10), 0, match.start()) + 1}: {match.group(0)}: use {fix}"
                      for match in pattern.finditer(text)]
    return found


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    found = problems(Path(argv[1]).resolve())
    for problem in found:
        print(problem)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
