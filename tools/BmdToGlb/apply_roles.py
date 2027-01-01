"""Gives the parts of the models that draw a shared look, or that one draw in code reaches, their role names
(look_roles.json, code_roles.json, PartRoles.json).

  python -I tools/BmdToGlb/apply_roles.py [--dry-run]

For each look and mesh number in look_roles.json, every model that draws the look (look_parts.find_users) gets that
role as the part's name; each model file and mesh number in code_roles.json gets its role the same way. Refuses, before changing any file, a part that two looks want under different roles, two
parts of one model under one role, and a role PartRoles.json lacks. Re-runnable: a part that has its role already is
left as it is.
"""
import json, os, sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glb_parts
import look_parts

TABLE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'look_roles.json')
CODE_TABLE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'code_roles.json')


def defined_looks():
    """The names of the looks RenderStyles.json and Effects.json define."""
    names = set()
    for file in ('Effects/RenderStyles.json', 'Effects/Effects.json'):
        path = os.path.join(look_parts.DATA, file)
        if os.path.exists(path):
            data = json.load(open(path, encoding='utf-8'))
            for entries in data.values():
                if isinstance(entries, list):
                    names |= {e['name'] for e in entries if isinstance(e, dict) and isinstance(e.get('name'), str)}
    return names


def plan():
    """{model file: {mesh: role}} and the problems found."""
    table = json.load(open(TABLE, encoding='utf-8'))['looks']
    known = glb_parts.roles()
    users = look_parts.find_users()
    wanted = defaultdict(lambda: defaultdict(set))  # file -> mesh -> {(role, look)}
    problems = []
    for look, meshes in table.items():
        models = users.get(('renderStyle', look), []) + users.get(('effect', look), [])
        if not models and look not in defined_looks():
            problems.append(f'{look}: no such look in RenderStyles.json or Effects.json')
        elif not models:
            print(f'note: {look}: no model draws it, so its roles rename nothing', file=sys.stderr)
        for mesh, role in meshes.items():
            if role not in known:
                problems.append(f'{look}: {role!r} is no role of PartRoles.json')
            for _, file, _ in models:
                if file:
                    wanted[file][int(mesh)].add((role, look))
    for file, meshes in json.load(open(CODE_TABLE, encoding='utf-8'))['models'].items():
        if look_parts.parts_of(file) is None:
            problems.append(f'{file}: code_roles.json names a model that is not there')
        for mesh, role in meshes.items():
            if role not in known:
                problems.append(f'{file}: {role!r} is no role of PartRoles.json')
            wanted[file][int(mesh)].add((role, 'code'))
    result = {}
    for file, meshes in wanted.items():
        parts = look_parts.parts_of(file) or []
        roles = {}
        for mesh, asks in meshes.items():
            names = {role for role, _ in asks}
            if len(names) > 1:
                problems.append(f'{file} part {mesh}: wanted as {sorted(asks)}')
            elif mesh < len(parts):
                roles[mesh] = names.pop()
        taken = defaultdict(list)
        for mesh, role in roles.items():
            taken[role].append(mesh)
        for role, at in taken.items():
            if len(at) > 1:
                problems.append(f'{file}: parts {at} would all be {role!r}')
        result[file] = roles
    return result, problems


def main(argv):
    result, problems = plan()
    for problem in problems:
        print('problem:', problem, file=sys.stderr)
    if problems:
        return 1
    changed = 0
    for file, roles in sorted(result.items()):
        path = os.path.normpath(os.path.join(look_parts.DATA, '..', file))
        parts = look_parts.parts_of(file)
        pairs = [f'{mesh}={role}' for mesh, role in sorted(roles.items()) if parts[mesh] != role]
        if pairs:
            changed += 1
            print(f'{file}: {" ".join(pairs)}')
            if '--dry-run' not in argv:
                glb_parts.rename(path, pairs)
    print(f'{len(result)} models, {changed} to change')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
