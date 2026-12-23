#!/usr/bin/env python3
"""The effect ledger: every place the game's C++ decides what an effect does or when one appears.

Effects move from C++ into data (Data/Effects) one piece at a time. The ledger lists each piece so none is lost on
the way: every type case of the effect switches (what a type does when created, moved or drawn), every type the
effect registry handles, every creation value the catalogue holds, and every call that spawns an effect, particle,
lightning, sprite, blur or pointer anywhere in the game, with the sounds played next to them.

Each row is one place, with a status:
  native             still C++ at that place
  handler:<name>     a C++ behaviour the effect registry runs by name
  data:<file>        the value comes from that data file
  system:<name>      replaced by the effect system asset <name> (Data/Effects/Systems/**/<name>.json)
  cue:<id>           replaced by the cue <id> of Data/Effects/Cues.json
  hook:<name>        kept as a named C++ hook
  removed:<reason>   gone on purpose, with the reason
  missing            in the ledger but gone from the code with no replacement: an error until it gets one

The effect systems' runtime (Render/Effects/Systems) is not scanned: what it creates, a system file decides (the
spawnType module), so its calls are the data's, not places of their own.

Rows are never deleted. For every group of identical places (same file, function, switch case and call) the number
of places in the code must equal the number of `native` rows; moving a place to data changes its row's status.

  effect_ledger.py update   rewrite the ledger from the code, keeping every status
  effect_ledger.py check    fail when the ledger and the code disagree (the static test)
  effect_ledger.py summary  counts by area, kind and status
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SOURCE = DATA = LEDGER = Path()
# Below SOURCE: the runtime that plays system files.
SYSTEMS_RUNTIME = ("Render", "Effects", "Systems")


def set_root(root: Path) -> None:
    global REPO, SOURCE, DATA, LEDGER
    REPO = root
    SOURCE = root / "src" / "source"
    DATA = root / "src" / "bin" / "Data"
    LEDGER = root / "tests" / "effects" / "ledger" / "EffectLedger.tsv"


set_root(REPO)

HEADER = "# area\tfile\tfunction\tcontext\twhat\tn\tstatus"

# The files whose switches give effect types their behaviour, and the kind of type each switch is over.
TYPE_FILES = {
    "Render/Effects/ZzzEffect.cpp": "effect",
    "Render/Effects/Behaviors/MoveHandlers.cpp": "effect",
    "Render/Effects/Behaviors/PhoenixShotMoves.cpp": "effect",
    "Render/Effects/Behaviors/EffectBehaviors.cpp": "effect",
    "Render/Effects/ZzzEffectParticle.cpp": "particle",
    "Render/Effects/ZzzEffectJoint.cpp": "joint",
    "Render/Effects/zzzeffectsprite.cpp": "sprite",
    "Render/Effects/ZzzEffectMagicSkill.cpp": "magicSkill",
    "Render/Effects/ZzzEffectPointer.cpp": "pointer",
}

# The stage a switch function stands for; other functions with type switches are helpers of a stage.
STAGES = {
    "CreateEffect": "create",
    "MoveEffect": "move",
    "RenderEffects": "render",
    "RenderAfterEffects": "renderAfterCharacters",
    "RenderEffectShadows": "renderGround",
    "CreateParticle": "create",
    "MoveParticles": "move",
    "RenderParticles": "render",
    "CreateJoint": "create",
    "MoveJoints": "move",
    "RenderJoints": "render",
    "CreateSprite": "create",
    "RenderSprites": "render",
}

# Calls that put something on screen: the four pools, and the helpers that spawn a fixed set of them.
SPAWNS = [
    "CreateEffect", "CreateEffectFpsChecked", "CreateParticle", "CreateParticleFpsChecked", "CreateJoint",
    "CreateJointFpsChecked", "CreateSprite", "CreateSpriteFpsChecked", "CreatePointer", "CreateBlur",
    "CreateObjectBlur", "CreateArrow", "CreateArrows", "CreateTripleShotArrows", "CreateBlood", "CreateBomb",
    "CreateBomb2", "CreateBomb3", "CreateBonfire", "CreateFire", "CreateForce", "CreateHealing", "CreateInferno",
    "CreateMagicShiny", "CreateShiny", "CreatePinLight", "CreateSpark", "CreateTail", "CreateTailAxis",
    "CreateTeleportBegin", "CreateTeleportEnd", "CreateMyGensInfluenceGroundEffect", "CreateCloud", "CreateFlag",
    "CreateLorenciaLeaf", "CreateAtlanseLeaf", "CreateDeviasSnow", "CreateHeavenRain", "CreateChaosCastleRain",
    "CreateDevilSquareRain",
]
SOUNDS = ["PlayBuffer"]

CATALOGUES = {
    "effect": "Effects/EffectTypes.json",
    "particle": "Effects/ParticleTypes.json",
    "joint": "Effects/JointTypes.json",
    "sprite": "Effects/SpriteTypes.json",
}

KEYWORDS = {"if", "for", "while", "switch", "catch", "return", "sizeof", "decltype", "alignof", "static_assert"}
TYPE_LABEL = re.compile(r"(?:MODEL|BITMAP)_[A-Z0-9_]+(?:\+\d+)?")
STATUS = re.compile(r"native|missing|handler:\w+|data:\S+|system:[\w.]+|cue:[\w.]+|hook:\w+|removed:.+")


@dataclass(frozen=True, order=True)
class Place:
    area: str
    file: str
    function: str
    context: str
    what: str

    def key(self) -> tuple[str, str, str, str, str]:
        return (self.area, self.file, self.function, self.context, self.what)


# ---- reading C++ --------------------------------------------------------------------------------------------------


def strip_code(text: str) -> str:
    """Blanks comments, string and character literals and preprocessor lines, keeping every newline."""
    out = []
    i, n = 0, len(text)
    line_start = True
    while i < n:
        c = text[i]
        if line_start and c in " \t":
            out.append(c)
            i += 1
            continue
        if line_start and c == "#":
            end = i
            while end < n and (text[end] != "\n" or text[end - 1] == "\\"):
                end += 1
            out.append(re.sub(r"[^\n]", " ", text[i:end]))
            i = end
            continue
        line_start = c == "\n"
        if text.startswith("//", i):
            end = text.find("\n", i)
            end = n if end < 0 else end
            out.append(" " * (end - i))
            i = end
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            end = n if end < 0 else end + 2
            out.append(re.sub(r"[^\n]", " ", text[i:end]))
            i = end
        elif c == "R" and text.startswith('R"', i) and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            open_paren = text.find("(", i)
            delim = text[i + 2:open_paren]
            end = text.find(")" + delim + '"', open_paren)
            end = n if end < 0 else end + len(delim) + 2
            out.append('""' + re.sub(r"[^\n]", " ", text[i + 2:end]))
            i = end
        elif c == "'" and i > 0 and text[i - 1].isdigit() and i + 1 < n and text[i + 1].isalnum():
            # A digit separator (100'000), not a character literal.
            out.append(c)
            i += 1
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            out.append(c + re.sub(r"[^\n]", " ", text[i + 1:j]) + c)
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def match_pairs(code: str, open_char: str, close_char: str) -> dict[int, int]:
    pairs, stack = {}, []
    for i, c in enumerate(code):
        if c == open_char:
            stack.append(i)
        elif c == close_char:
            if not stack:
                raise ValueError(f"unbalanced '{close_char}' at offset {i}")
            pairs[stack.pop()] = i
    if stack:
        raise ValueError(f"unbalanced '{open_char}' at offset {stack[-1]}")
    return pairs


def cut_initializer_list(header: str) -> str:
    """Drops a constructor's member initializers: `A::A(int x) : b(x)` -> `A::A(int x)`."""
    depth = 0
    for i, c in enumerate(header):
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif c == ":" and depth == 0 and ")" in header[:i]:
            if header[i + 1:i + 2] != ":" and header[i - 1:i] != ":":
                return header[:i]
    return header


FUNCTION_HEADER = re.compile(
    r"([A-Za-z_~][\w:~]*)\s*\((?:.*)\)\s*(?:const|noexcept|override|final|mutable|\s|->\s*[\w:<>*&\s]+)*$", re.S
)
CONTAINER = re.compile(r"(?:template\s*<.*>\s*)?(?:namespace|class|struct|union|enum|extern)\b", re.S)


def functions(code: str, braces: dict[int, int]) -> list[tuple[str, int, int]]:
    """(name, body start, body end) of every function body outside another function."""
    found = []
    boundary = 0
    i = 0
    while i < len(code):
        c = code[i]
        if c in ";}":
            boundary = i + 1
        elif c == "{":
            header = cut_initializer_list(code[boundary:i].strip())
            match = FUNCTION_HEADER.search(header)
            if (match and not CONTAINER.match(header) and "=" not in header
                    and match.group(1).split("::")[-1] not in KEYWORDS):
                found.append((match.group(1), i, braces[i]))
                i = braces[i]
            boundary = i + 1
        i += 1
    return found


def split_args(code: str, open_paren: int, parens: dict[int, int]) -> list[str]:
    close = parens[open_paren]
    args, depth, start = [], 0, open_paren + 1
    for i in range(open_paren + 1, close):
        c = code[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and depth == 0:
            args.append(code[start:i])
            start = i + 1
    args.append(code[start:close])
    return [" ".join(a.split()) for a in args]


def normalize_label(label: str) -> str:
    return re.sub(r"\s+", "", label)


@dataclass
class Switch:
    start: int
    end: int
    labels: list[tuple[int, str]]


LABEL = re.compile(r"\b(?:case\s+(.+?)|default\s*)(?<!:):(?!:)")


def switches(code: str, start: int, end: int, braces: dict[int, int], parens: dict[int, int]) -> list[Switch]:
    found = []
    for m in re.finditer(r"\bswitch\s*\(", code[start:end]):
        open_paren = start + m.end() - 1
        body = code.find("{", parens[open_paren])
        found.append(Switch(body, braces[body], []))
    for m in LABEL.finditer(code, start, end):
        owner = min((s for s in found if s.start < m.start() < s.end), key=lambda s: s.end - s.start, default=None)
        if owner:
            owner.labels.append((m.start(), normalize_label(m.group(1)) if m.group(1) else "default"))
    return found


def section_of(switch: Switch, pos: int, code: str) -> str:
    """The labels of the case section holding `pos`; labels stacked without code between them count together."""
    before = [(p, label) for p, label in switch.labels if p < pos]
    if not before:
        return "-"
    group = [before[-1]]
    for p, label in reversed(before[:-1]):
        if LABEL.sub("", code[p:group[0][0]]).strip():
            break
        group.insert(0, (p, label))
    return "|".join(label for _, label in group)


# ---- the places ---------------------------------------------------------------------------------------------------


def scan_file(path: Path) -> list[Place]:
    rel = path.relative_to(SOURCE).as_posix()
    code = strip_code(path.read_text(encoding="utf-8", errors="replace"))
    try:
        braces = match_pairs(code, "{", "}")
        parens = match_pairs(code, "(", ")")
    except ValueError as error:
        raise SystemExit(f"{rel}: {error}")

    places = []
    kind = TYPE_FILES.get(rel)
    call = re.compile(r"\b(" + "|".join(SPAWNS + SOUNDS) + r")\s*\(")
    for name, start, end in functions(code, braces):
        found = switches(code, start, end, braces, parens)
        if kind:
            stage = STAGES.get(name.split("::")[-1], "helper")
            for switch in found:
                for _, label in switch.labels:
                    if TYPE_LABEL.fullmatch(label):
                        places.append(Place("type", rel, name, f"{kind}.{stage}", label))

        calls = []
        for m in call.finditer(code, start, end):
            callee = m.group(1)
            args = split_args(code, m.end() - 1, parens)
            context = "/".join(
                section_of(s, m.start(), code) for s in sorted(found, key=lambda s: s.start) if s.start < m.start() < s.end
            ) or "-"
            calls.append((callee, context, f"{callee}({args[0]})"))
        has_spawns = any(callee in SPAWNS for callee, _, _ in calls)
        area = "child" if kind else "spawn"
        for callee, context, what in calls:
            if callee in SPAWNS:
                places.append(Place(area, rel, name, context, what))
            else:
                # A sound counts when its function spawns something; once listed it stays, so a cue that takes
                # the spawns away still has to account for the sound.
                places.append(Place("sound" if has_spawns else "quietSound", rel, name, context, what))
    return places


def registry_places() -> list[tuple[Place, str]]:
    rel = "Render/Effects/EffectRegistry.cpp"
    if not (SOURCE / rel).exists():
        return []
    code = strip_code((SOURCE / rel).read_text(encoding="utf-8"))
    places = []
    for m in re.finditer(r"\badd\s*\(\s*\{([^}]*)\}\s*,\s*\{([^}]*)\}\s*\)", code):
        codes = [normalize_label(c) for c in m.group(1).split(",") if c.strip()]
        for field, handler in re.findall(r"\.(\w+)\s*=\s*&?(?:[\w:]*::)?(\w+)", m.group(2)):
            for type_code in codes:
                places.append((Place("type", rel, "registry", f"effect.{field}", type_code), "handler:" + handler))
    return places


def catalogue_rows() -> list[tuple[str, str, dict]]:
    rows = []
    for kind, rel in CATALOGUES.items():
        if (DATA / rel).exists():
            rows.extend((kind, rel, row) for row in json.loads((DATA / rel).read_text(encoding="utf-8"))["types"])
    return rows


def catalogue_places() -> list[tuple[Place, str]]:
    """Creation values in the catalogue, and the systems a type or some of its SubTypes play in the code's place."""
    places = []
    for kind, rel, row in catalogue_rows():
        code = normalize_label(row["code"])
        for stage in ("create", "move", "draw"):
            if stage in row:
                places.append((Place("type", "Data/" + rel, row["name"], f"{kind}.{stage}", code), "data:" + rel))
        if "system" in row:
            places.append((Place("type", "Data/" + rel, row["name"], f"{kind}.system", code), "system:" + row["system"]))
        for variant in row.get("systemVariants", []):
            sub_types = ",".join(str(n) for n in variant["subTypes"])
            place = Place("type", "Data/" + rel, row["name"], f"{kind}.system.subTypes {sub_types}", code)
            places.append((place, "system:" + variant["system"]))
    return places


def catalogue_systems() -> dict[str, str]:
    """The system each type plays for every SubType, by its code: what replaced the type's cases in the code."""
    return {normalize_label(row["code"]): row["system"] for _, _, row in catalogue_rows() if "system" in row}


def scan(listed: set[tuple]) -> tuple[Counter, dict[tuple, str]]:
    """Counts of native places by group, and the fixed status of places that are data or registry handlers.
    `listed` holds the groups the ledger has already: a sound away from any spawn counts only when listed."""
    native: Counter = Counter()
    for path in sorted(SOURCE.rglob("*")):
        in_runtime = path.relative_to(SOURCE).parts[: len(SYSTEMS_RUNTIME)] == SYSTEMS_RUNTIME
        if path.suffix in (".cpp", ".h", ".hpp", ".inl") and "ThirdParty" not in path.parts and not in_runtime:
            for place in scan_file(path):
                if place.area == "quietSound":
                    place = Place("sound", place.file, place.function, place.context, place.what)
                    if place.key() not in listed:
                        continue
                native[place.key()] += 1
    fixed = {place.key(): status for place, status in registry_places() + catalogue_places()}
    return native, fixed


# ---- the ledger file ----------------------------------------------------------------------------------------------


def read_ledger() -> list[tuple[tuple, int, str]]:
    if not LEDGER.exists():
        return []
    rows = []
    for number, line in enumerate(LEDGER.read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("#"):
            continue
        cells = line.split("\t")
        if len(cells) != 7 or not cells[5].isdigit():
            raise SystemExit(f"{LEDGER.name}:{number}: expected 7 tab-separated cells")
        rows.append((tuple(cells[:5]), int(cells[5]), cells[6]))
    return rows


def build(rows: list[tuple[tuple, int, str]], native: Counter, fixed: dict[tuple, str],
          systems: dict[str, str] | None = None) -> list[tuple[tuple, int, str]]:
    """`systems`: the system each type code plays in the code's place; a case of such a type that left the code is
    accounted for by it."""
    systems = systems or {}
    by_key: dict[tuple, list[list]] = defaultdict(list)
    for key, n, status in rows:
        by_key[key].append([n, status])
    for key in set(native) | set(fixed):
        by_key.setdefault(key, [])

    result = []
    for key, entries in by_key.items():
        entries.sort()
        if key in fixed:
            entries = [[1, fixed[key]]]
        else:
            # Data and registry rows that left their file are gone, not missing: the code never held them.
            entries = [e for e in entries if not e[1].startswith(("handler:", "data:"))]
            want = native.get(key, 0)
            live = [e for e in entries if e[1] in ("native", "missing")]
            for entry in live[:want]:
                entry[1] = "native"
            for entry in live[want:]:
                entry[1] = "system:" + systems[key[4]] if key[0] == "type" and key[4] in systems else "missing"
            next_n = max((e[0] for e in entries), default=0)
            for _ in range(want - len(live)):
                next_n += 1
                entries.append([next_n, "native"])
        result.extend((key, n, status) for n, status in entries)
    return sorted(result)


def render(rows: list[tuple[tuple, int, str]]) -> str:
    return "\n".join([HEADER] + ["\t".join(list(key) + [str(n), status]) for key, n, status in rows]) + "\n"


def target_errors(rows: list[tuple[tuple, int, str]]) -> list[str]:
    systems_dir = DATA / "Effects" / "Systems"
    systems = {p.stem for p in systems_dir.rglob("*.json")} if systems_dir.exists() else set()
    cues_file = DATA / "Effects" / "Cues.json"
    cues = set()
    if cues_file.exists():
        cues = {c["id"] for c in json.loads(cues_file.read_text(encoding="utf-8")).get("cues", [])}
    errors = []
    for key, n, status in rows:
        where = "\t".join(key) + f" #{n}"
        if not STATUS.fullmatch(status):
            errors.append(f"unknown status '{status}': {where}")
        elif status == "missing":
            errors.append(f"gone from the code with no replacement (give it a system:, cue:, hook: or removed: "
                          f"status): {where}")
        elif status.startswith("system:") and status[7:] not in systems:
            errors.append(f"no effect system named '{status[7:]}': {where}")
        elif status.startswith("cue:") and status[4:] not in cues:
            errors.append(f"no cue '{status[4:]}' in Cues.json: {where}")
    return errors


def missing_catalogues(rows: list[tuple[tuple, int, str]]) -> list[str]:
    """The catalogues the ledger lists rows of that are not there: without them every such row would read as gone."""
    listed = {key[1] for key, _, _ in rows}
    return [f"Data/{rel}: the ledger lists its rows, and src/bin/Data/{rel} is not there (is the effect data checked out?)"
            for rel in CATALOGUES.values() if "Data/" + rel in listed and not (DATA / rel).exists()]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=["update", "check", "summary"])
    parser.add_argument("--root", type=Path, default=REPO, help="the repository (default: this script's)")
    arguments = parser.parse_args()
    set_root(arguments.root.resolve())

    current = read_ledger()
    missing = missing_catalogues(current)
    if missing:
        for error in missing:
            print(error)
        return 1
    native, fixed = scan({key for key, _, _ in current})
    rows = build(current, native, fixed, catalogue_systems())

    if arguments.command == "update":
        LEDGER.parent.mkdir(parents=True, exist_ok=True)
        LEDGER.write_text(render(rows), encoding="utf-8", newline="\n")
        for error in target_errors(rows):
            print(error)
        print(f"{LEDGER.relative_to(REPO).as_posix()}: {len(rows)} rows")
        return 0

    if arguments.command == "summary":
        counts = Counter((key[0], key[3].split(".")[0] if key[0] == "type" else "-", status.split(":")[0])
                         for key, _, status in rows)
        for (area, kind, status), count in sorted(counts.items()):
            print(f"{area:6} {kind:12} {status:8} {count}")
        return 0

    errors = target_errors(rows)
    if render(rows) != (LEDGER.read_text(encoding="utf-8") if LEDGER.exists() else ""):
        old = {(k, n): s for k, n, s in current}
        new = {(k, n): s for k, n, s in rows}
        changed = [k for k in sorted(set(old) | set(new)) if old.get(k) != new.get(k)]
        for key, n in changed[:40]:
            errors.append(f"ledger out of date ({old.get((key, n), 'absent')} -> {new.get((key, n), 'absent')}): "
                          + "\t".join(key) + f" #{n}")
        if len(changed) > 40:
            errors.append(f"... and {len(changed) - 40} more")
        errors.append("run: python tools/effects/effect_ledger.py update, then give every missing row its replacement")
    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
