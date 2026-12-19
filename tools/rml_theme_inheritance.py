"""Whole-file theme inheritance for the RML contract guard."""
import pathlib
import re


def theme_setting(directory, wanted_section, wanted_key):
    """One value of the theme's own theme.ini (not its ancestors'); "" when absent."""
    path = directory / "theme.ini"
    if not path.is_file():
        return ""
    section, found = "", ""
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        line = line.strip()
        if not line or line.startswith((";", "#")):
            continue
        if line.startswith("[") and line.endswith("]"):
            section = line[1:-1].strip().lower()
        elif section == wanted_section and "=" in line:
            key, value = line.split("=", 1)
            if key.strip().lower() == wanted_key:
                found = value.strip()
                if len(found) >= 2 and found[0] == found[-1] and found[0] in "\"'":
                    found = found[1:-1]
    return found


def base_name(directory):
    return theme_setting(directory, "theme", "base").lower()


def is_shipped(directory):
    """False for a theme whose own theme.ini says [Meta] Shipped=0: one kept outside the repository's
    shipped set. Only the value 0 counts."""
    return theme_setting(directory, "meta", "shipped") != "0"


def theme_chain(directory):
    root, seen, chain = directory.parent, set(), []
    while True:
        name = directory.name.lower()
        if not re.fullmatch(r"[a-z0-9_-]+", name) or not directory.is_dir():
            raise ValueError(f"Invalid or missing theme: {directory}")
        if name in seen:
            raise ValueError(f"Theme inheritance cycle at: {name}")
        seen.add(name)
        chain.append(directory)
        parent = base_name(directory)
        if not parent:
            return chain
        if not re.fullmatch(r"[a-z0-9_-]+", parent):
            raise ValueError(f"Invalid base theme: {parent}")
        directory = root / parent


def resolve_file(relative, chain):
    if relative.is_absolute() or ".." in relative.parts:
        return None
    return next((directory / relative for directory in chain
                 if (directory / relative).is_file()), None)


def resolve_virtual(path, virtual_root, chain):
    try:
        relative = path.relative_to(virtual_root)
    except ValueError:
        return path
    return resolve_file(relative, chain) or path
