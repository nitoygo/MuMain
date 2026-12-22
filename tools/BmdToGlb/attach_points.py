"""Moves the bones data names for a model's weapons and head into the model's file, as attachment points.

  python -I tools/BmdToGlb/attach_points.py [--dry-run]

An attachment point is a glTF node "attach.<role>" with no transform, a child of the joint the role hangs from
(docs/glb-models.md). For each Monsters/Models.json entry, `headBone` becomes the role `head` and a two-bone
`linkBones` the roles `weapon.right` and `weapon.left`; the keys then leave the entry (the game reads the file's roles
where data names none). A one-bone or empty `linkBones` stays: it leaves a hand as it was, which the roles can't say.
The player gets the bones the code used (head 20, weapons 33 and 42, Phoenix glove hands 28 and 37, worn wing
47, cape cloth 19, Imp 34). Refuses, before changing any file, a bone the
file lacks, a file two entries share, and a role the file already gives another bone. Re-runnable.
"""
import json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glb_parts

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BIN = os.path.join(ROOT, 'src', 'bin')
MODELS = os.path.join(BIN, 'Data', 'Monsters', 'Models.json')
PLAYER = ('Data/Player/player.glb', {'head': 20, 'weapon.right': 33, 'weapon.left': 42, 'hand.right': 28,
                                     'hand.left': 37, 'wing': 47, 'cape': 19, 'helper': 34})


def bone_name(document, bone):
    """The joint's node name for a bone named or numbered (skin joint order is the BMD's bone order)."""
    joints = document['skins'][0]['joints']
    if isinstance(bone, int):
        return document['nodes'][joints[bone]]['name'] if 0 <= bone < len(joints) else None
    return bone if any(document['nodes'][j].get('name') == bone for j in joints) else None


def wanted(entry):
    roles = {}
    if 'headBone' in entry:
        roles['head'] = entry['headBone']
    if len(entry.get('linkBones') or []) == 2:
        roles['weapon.right'], roles['weapon.left'] = entry['linkBones']
    return roles


def plan(models):
    """[(file, {role: bone}, slot or None)] and the problems found."""
    jobs, problems, users = [], [], {}
    for m in models:
        users.setdefault(m.get('file'), []).append(m['slot'])
    for m in models:
        roles = wanted(m)
        if not roles:
            continue
        if not m.get('file'):
            problems.append(f'{m["slot"]}: no model file to hold its roles')
        elif len(users[m['file']]) > 1:
            problems.append(f'{m["slot"]}: {m["file"]} is shared by {users[m["file"]]}')
        else:
            jobs.append((m['file'], roles, m['slot']))
    jobs.append((PLAYER[0], PLAYER[1], None))
    return jobs, problems


def add_roles(document, roles, file):
    """Adds the missing attach nodes; returns the problems (nothing is changed when there are any)."""
    nodes = document['nodes']
    by_name = {n.get('name'): i for i, n in enumerate(nodes)}
    joint_nodes = {document['nodes'][j].get('name'): j for j in document['skins'][0]['joints']}
    parent_of = {c: i for i, n in enumerate(nodes) for c in n.get('children', [])}
    adds, problems = [], []
    for role, bone in roles.items():
        name = bone_name(document, bone)
        if name is None:
            problems.append(f'{file}: {role}: no bone {bone!r}')
            continue
        if sum(nodes[j].get('name') == name for j in document['skins'][0]['joints']) > 1:
            problems.append(f'{file}: {role}: two bones are named {name!r}')
            continue
        node = by_name.get('attach.' + role)
        if node is not None:
            if parent_of.get(node) != joint_nodes[name]:
                problems.append(f'{file}: attach.{role} hangs from another bone than {name}')
            continue
        adds.append((role, joint_nodes[name]))
    if not problems:
        for role, joint in adds:
            nodes.append({'name': 'attach.' + role})
            nodes[joint].setdefault('children', []).append(len(nodes) - 1)
    return problems


def drop_keys(text, slots):
    """Models.json text without headBone/linkBones in the entries of `slots`, its layout kept."""
    out, slot = [], None
    for line in text.splitlines(keepends=True):
        m = re.match(r'\s*"slot":\s*"(\w+)"', line)
        if m:
            slot = m.group(1)
        key = re.match(r'\s*"(headBone|linkBones)":', line)
        if slot in slots and key and ('head' if key.group(1) == 'headBone' else 'weapon.right') in slots[slot]:
            continue
        if re.match(r'\s*}', line) and out and out[-1].rstrip('\r\n').endswith(','):
            out[-1] = re.sub(r',(\r?\n)$', r'\1', out[-1])
        out.append(line)
    return ''.join(out)


def main(argv):
    dry = '--dry-run' in argv
    text = open(MODELS, encoding='utf-8', newline='').read()
    models = json.loads(text)['models']
    jobs, problems = plan(models)
    docs = {}
    for file, roles, _ in jobs:
        path = os.path.join(BIN, file)
        document, rest = glb_parts.read(path)
        before = len(document['nodes'])
        problems += add_roles(document, roles, file)
        if len(document['nodes']) != before:
            docs[path] = (document, rest)
    if problems:
        print('\n'.join(problems))
        return 1
    moved = {slot: set(roles) for _, roles, slot in jobs if slot}
    new_text = drop_keys(text, moved)
    # Self-check: only the moved keys left Models.json.
    expect = json.loads(text)
    for m in expect['models']:
        if m['slot'] in moved:
            m.pop('headBone', None)
            if 'weapon.right' in moved[m['slot']]:
                m.pop('linkBones', None)
    assert json.loads(new_text) == expect, 'Models.json edit changed more than the moved keys'
    print(f'{len(docs)} of {len(jobs)} files get roles; {len(moved)} Models.json entries drop the bones they now hold')
    if dry:
        return 0
    for path, (document, rest) in docs.items():
        glb_parts.write(path, document, rest)
    open(MODELS, 'w', encoding='utf-8', newline='').write(new_text)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
