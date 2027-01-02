#!/usr/bin/env python3
"""UI code reaches the game through narrow interfaces, so the UI could be built on its own against them:

- Requests to the servers go through Network::GameServer and Network::ConnectServer (Network/ServerCommands.h), never
  through the client's connection (SocketClient, ToGameServer(), ToConnectServer()).
- Each of those functions sends the packet of its own name with its parameters in their order
  (Network/ServerCommands.cpp), so moving a call onto them changes nothing the server receives.
- The hero is read through GameLogic::HeroState (GameLogic/Character/HeroState.h) and changed only through its named
  functions: UI code never assigns to a field of the Hero global. The Hero global's remaining uses in UI/ are counted
  per file against check_ui_game_access_baseline.txt, which may only go down (lower it when a file drops uses).

Usage: check_ui_game_access.py <repo root> [--update]   (--update rewrites the baseline from the code)
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cpp_text import code_only, source_files  # noqa: E402

SUFFIXES = (".cpp", ".h", ".inl")
COMMANDS_HEADER = Path("src/source/Network/ServerCommands.h")
COMMANDS_SOURCE = Path("src/source/Network/ServerCommands.cpp")
BASELINE = Path("tests/check_ui_game_access_baseline.txt")

SERVER_CALL = re.compile(r"\bSocketClient\b|\bTo(?:Game|Connect)Server\s*\(")
DECLARATION = re.compile(r"\bvoid\s+(Send\w+)\s*\(")
HERO = re.compile(r"\bHero\b")
HERO_WRITE = re.compile(r"\bHero\s*->\s*\w+(?:\s*(?:\.\s*\w+|\[[^\]]*\]))*\s*(?:(?:[-+*/%|&^]|<<|>>)?=(?!=)|\+\+|--)|"
                        r"(?:\+\+|--)\s*Hero\s*->")
FORWARDER = re.compile(r"\bvoid\s+(Send\w+)\s*\(([^)]*)\)\s*\{\s*(?:Server\s*\(\s*\)\s*\.|SocketClient\s*->\s*"
                       r"ToConnectServer\s*\(\s*\)\s*->)\s*(\w+)\s*\(([^)]*)\)\s*;\s*\}")


def line_of(text, at):
    return text.count("\n", 0, at) + 1


def ui_sources(root):
    for file in source_files(root / "src" / "source" / "UI", set(), SUFFIXES):
        yield file.relative_to(root).as_posix(), code_only(file.read_text(encoding="utf-8", errors="replace"))


def server_call_problems(root):
    return [f"{path}:{line_of(text, match.start())}: {match.group(0).rstrip('( ')}: use Network::GameServer or "
            "Network::ConnectServer (Network/ServerCommands.h)" for path, text in ui_sources(root)
            for match in SERVER_CALL.finditer(text)]


def hero_write_problems(root):
    return [f"{path}:{line_of(text, match.start())}: {' '.join(match.group(0).split())}: change the hero through a "
            "GameLogic::HeroState function" for path, text in ui_sources(root) for match in HERO_WRITE.finditer(text)]


def hero_counts(root):
    counts = {}
    for path, text in ui_sources(root):
        found = len(HERO.findall(text))
        if found:
            counts[path] = found
    return counts


def read_baseline(file):
    allowed = {}
    if file.is_file():
        for line in file.read_text(encoding="utf-8").splitlines():
            if line.strip() and not line.startswith("#"):
                path, number = line.split("\t")
                allowed[path] = int(number)
    return allowed


def hero_count_problems(counts, allowed):
    found = []
    for path in sorted(set(counts) | set(allowed)):
        have, may = counts.get(path, 0), allowed.get(path, 0)
        if have > may:
            found.append(f"{path}: {have} use(s) of the Hero global, {may} allowed; read it through "
                         "GameLogic::HeroState")
        elif have < may:
            found.append(f"{path}: {have} use(s) of the Hero global, the baseline still allows {may}; lower it "
                         "(check_ui_game_access.py --update)")
    return found


def write_baseline(root, counts):
    lines = ["# check_ui_game_access.py: file<TAB>how many uses of the Hero global it may still have. Lower it, never "
             "raise it."]
    lines += [f"{path}\t{n}" for path, n in sorted(counts.items())]
    (root / BASELINE).write_bytes(("\n".join(lines) + "\n").encode("utf-8"))


def parameter_names(parameters):
    names = []
    for parameter in filter(None, (p.strip() for p in parameters.split(","))):
        names.append(re.findall(r"\w+", parameter.split("=")[0])[-1])
    return names


def forwarding_problems(root):
    header, source = root / COMMANDS_HEADER, root / COMMANDS_SOURCE
    if not header.is_file() or not source.is_file():
        return [f"{COMMANDS_HEADER.as_posix()} or {COMMANDS_SOURCE.as_posix()} is missing"]
    declared = set(DECLARATION.findall(code_only(header.read_text(encoding="utf-8", errors="replace"))))
    text = code_only(source.read_text(encoding="utf-8", errors="replace"))
    path = COMMANDS_SOURCE.as_posix()
    found = []
    defined = set()
    for match in FORWARDER.finditer(text):
        name, parameters, sent, arguments = match.groups()
        defined.add(name)
        where = f"{path}:{line_of(text, match.start())}: {name}"
        if sent != name:
            found.append(f"{where} sends {sent}; each function sends the packet of its own name")
        passed = [argument.strip() for argument in arguments.split(",") if argument.strip()]
        if passed != parameter_names(parameters):
            found.append(f"{where} passes ({', '.join(passed)}); it passes its parameters in their order")
    found += [f"{path}: {name} is declared but does not forward to its packet" for name in sorted(declared - defined)]
    found += [f"{path}: {name} is not declared in {COMMANDS_HEADER.as_posix()}" for name in sorted(defined - declared)]
    return found


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    root = Path(argv[1]).resolve()
    counts = hero_counts(root)
    if "--update" in argv:
        write_baseline(root, counts)
        return 0
    found = server_call_problems(root) + forwarding_problems(root) + hero_write_problems(root)
    found += hero_count_problems(counts, read_baseline(root / BASELINE))
    for problem in found:
        print(problem)
    print(f"{sum(counts.values())} uses of the Hero global left in UI/")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
