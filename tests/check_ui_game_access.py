#!/usr/bin/env python3
"""UI code reaches the game through narrow interfaces, so the UI could be built on its own against them:

- Requests to the servers go through Network::GameServer and Network::ConnectServer (Network/ServerCommands.h), never
  through the client's connection (SocketClient, ToGameServer(), ToConnectServer()).
- Each of those functions sends the packet of its own name with its parameters in their order
  (Network/ServerCommands.cpp), so moving a call onto them changes nothing the server receives.

Usage: check_ui_game_access.py <repo root>
"""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cpp_text import code_only, source_files  # noqa: E402

SUFFIXES = (".cpp", ".h", ".inl")
COMMANDS_HEADER = Path("src/source/Network/ServerCommands.h")
COMMANDS_SOURCE = Path("src/source/Network/ServerCommands.cpp")

SERVER_CALL = re.compile(r"\bSocketClient\b|\bTo(?:Game|Connect)Server\s*\(")
DECLARATION = re.compile(r"\bvoid\s+(Send\w+)\s*\(")
FORWARDER = re.compile(r"\bvoid\s+(Send\w+)\s*\(([^)]*)\)\s*\{\s*(?:Server\s*\(\s*\)\s*\.|SocketClient\s*->\s*"
                       r"ToConnectServer\s*\(\s*\)\s*->)\s*(\w+)\s*\(([^)]*)\)\s*;\s*\}")


def line_of(text, at):
    return text.count("\n", 0, at) + 1


def server_call_problems(root):
    found = []
    for file in source_files(root / "src" / "source" / "UI", set(), SUFFIXES):
        path = file.relative_to(root).as_posix()
        text = code_only(file.read_text(encoding="utf-8", errors="replace"))
        found += [f"{path}:{line_of(text, match.start())}: {match.group(0).rstrip('( ')}: use Network::GameServer or "
                  "Network::ConnectServer (Network/ServerCommands.h)" for match in SERVER_CALL.finditer(text)]
    return found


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
    found = server_call_problems(root) + forwarding_problems(root)
    for problem in found:
        print(problem)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
