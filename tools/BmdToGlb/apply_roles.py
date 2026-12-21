"""Gives the parts of the models that draw a shared look their role names (look_roles.json, PartRoles.json).

  python -I tools/BmdToGlb/apply_roles.py [--dry-run]

For each look and mesh number in look_roles.json, every model that draws the look (look_parts.find_users) gets that
role as the part's name. Refuses, before changing any file, a part that two looks want under different roles, two
parts of one model under one role, and a role PartRoles.json lacks. Re-runnable: a part that has its role already is
left as it is.
"""
import json, os, sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glb_parts
import look_parts

TABLE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'look_roles.json')


def plan():
    """{model file: {mesh: role}} and the problems found."""
    table = json.load(open(TABLE, encoding='utf-8'))['looks']
    known = glb_parts.roles()
    users = look_parts.find_users()
    wanted = defaultdict(lambda: defaultdict(set))  # file -> mesh -> {(role, look)}
    problems = []
    for look, meshes in table.items():
        models = users.get(('renderStyle', look), []) + users.get(('effect', look), [])
        if not models:
            problems.append(f'{look}: no model draws it')
        for mesh, role in meshes.items():
            if role not in known:
                problems.append(f'{look}: {role!r} is no role of PartRoles.json')
            for _, file, _ in models:
                if file:
                    wanted[file][int(mesh)].add((role, look))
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
