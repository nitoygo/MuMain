# GLB monster models

A monster model can be drawn from a glTF 2.0 binary (`.glb`) instead of its
BMD. The BMD stays: it gives the model its actions (key counts, play speed,
loop and lock flags), so action durations and every frame-based game check
are unchanged, and it is the fallback when a file is refused. Nothing changes
until a model file table names a file: the shipped table has no entries.

Code: `src/source/Data/GameData/ModelData/` (the table),
`src/source/Data/DataHandler/ModelData/` (loading at start),
`src/source/Render/Models/Gltf/` (the loader and the skinned model).

---

## A file in place of its BMD

A `.glb` named like a BMD and in its folder (`Object1/Tree01.glb` for
`Object1/Tree01.bmd`) is the whole model, in every look, and the BMD is not
read; it may be missing. This is the route for models that leave BMD
behind, and for fixes that keep the original model. The file carries what the
BMD carried: one clip `actionNN` per action, with the key count and locked root
in the clip's extras (`bmd_keys`, `lock_positions`, `bmd_positions`;
`tools/BmdToGlb/bmd_to_glb.py` writes them), and the meshes in BMD order.
A clip made elsewhere (no `bmd_keys`) is timed by its length: one key per
0.04 s, the 25 fps reference frame, plus one for a clip whose extras say
`"loops": false` (it stops on its last key) or `"lock_positions": true` (MU
wraps it a key early). Its sample rate doesn't matter, and a play speed of 1
plays it as long as it was made.
Textures are opened by the names the meshes carry from the model's texture
folders; an image the file carries or links to wins. A file without `actionNN` clips is
refused and the BMD is used. `MU_DATA_OVERLAY` does not reach this route: the
file goes in the game's `Data/`.

## The model file table

`src/bin/Data/Models/ModelFiles.json`, read once on the loading screen:

```json
{
  "formatVersion": 1,
  "models": [
    {
      "model": "MODEL_ELITE_YETI",
      "file": "Monster/Monster14.glb",
      "actions": { "2": { "clip": "walk", "crossfade": 3 } },
      "lod": { "screenHeights": [0.2, 0.1], "hysteresis": 0.1 }
    }
  ]
}
```

| Field | Meaning |
|---|---|
| `model` | The model's code name, one of the monster models (`MODEL_MONSTER01 + N` names of `_enum.h`). |
| `file` | The glTF binary, relative to `Data/`. |
| `actions` | Optional. Per MU action index: the `clip` that plays it (default: the clip named `actionNN`, e.g. `action02`) and/or the `crossfade` into it in ticks (default: the playback rule's fade). |
| `lod` | Optional. Below the projected screen height `screenHeights[0]` (a fraction of the window's height) LOD 1 is drawn, below `screenHeights[1]` LOD 2 (descending, above 0); a level changes back to a finer one only above `h × (1 + hysteresis)` (0 ≤ hysteresis < 1). Defaults: `[0.2, 0.1]` and `0.1`. |

- No table, or an empty `models` list: every monster is drawn from its BMD
  and nothing is logged.
- An unknown model, a model named twice, a file found nowhere or a malformed
  table is a fatal problem: the game stops at start with a message, as for
  the effect data.
- An unknown field, or an action entry with neither a clip nor a crossfade,
  is a warning; the entry is kept.

### Developer overlay

When the environment variable `MU_DATA_OVERLAY` names a directory, its
`Data/` is searched before the game's `Data/`, for the table itself and for
every file the table names. The game's files stay untouched:

```sh
mkdir -p /tmp/overlay/Data/Models /tmp/overlay/Data/Monster
cp Monster14.glb /tmp/overlay/Data/Monster/
cp ModelFiles.json /tmp/overlay/Data/Models/
MU_DATA_OVERLAY=/tmp/overlay ./Main
```

The log then shows `Data overlay … is searched before …`.

## What the loader expects of a file

The loader matches the file to the model's BMD. It refuses a file (see
[Logs](#logs)) that does not follow these rules:

- **Self-contained:** one `.glb` with its buffers inside, no external URIs.
- **One skin** with a FLOAT MAT4 inverse bind matrix per joint, at most 256
  joints (`MAX_BONES`).
- **The BMD's bones by name:** every bone of the BMD is a joint of the same
  name (a dummy bone, which has no name in the BMD, is `dummy<index>`), under
  the same parent. Other joints are allowed; they are appended after the BMD's
  bones, parents first, and may not have a BMD bone below them. Joint names
  are unique.
- **Joints only rotate and move:** no scale or mirror on joints, in their
  keys, or on the nodes above the skeleton.
- **Space:** glTF (x, y, z) is MU (x, −z, y).
- **Clips:** one per action, named `actionNN` unless the table names
  another; LINEAR interpolation, key times in order, finite values. A clip
  is played over the BMD action's key count, sampled by phase, so its own key
  count is free. An action without a clip shows the rest pose. A clip named
  in `actions` must exist.
- **Meshes:** indexed triangles with POSITION, NORMAL, TEXCOORD_0,
  JOINTS_0 (UNSIGNED_BYTE or UNSIGNED_SHORT) and WEIGHTS_0, finite values,
  no negative weights, all on the skin. Up to four weights per vertex skin
  positions and normals, on the GPU and wherever the game reads vertices.
  LOD 0 needs at most as many meshes as the BMD may have (`MAX_MESH`).
- **LODs (optional):** mesh nodes on the same skin, listed by the LOD 0
  node's `MSFT_lod` `ids` (finest first: LOD 1, then LOD 2) or marked
  `"extras": {"lod": 1}` or `2`; LOD 2 needs LOD 1, and mesh *i* of a LOD
  stands in for BMD mesh *i* (from one mesh up to LOD 0's count). The LOD
  drawn also casts the planar shadow.
- **Names:** `asset.extras.mu.conventions` 2 says the file's names are
  UTF-8, which the game keeps. Without it (or at 1), a name whose code points
  are all below 256 is read back as the BMD's bytes (`tools/BmdToGlb/FORMAT.md`).
- **Textures:** the image of the material's base colour texture is the
  mesh's texture: one the file carries, or one it links to by `uri`. A mesh
  without one uses the texture its primitive's or material's
  `"extras": {"texture": "<name>"}` names in the monster's texture folders
  (`Data/Monsters/Models.json`), opened as for the BMD. Embedded images are PNG or
  JPEG (opaque, as a .jpg texture is), at most 2048 × 2048.
- **Linked images:** an image's `uri` is a path relative to the model file,
  `%`-escaped as glTF requires (`../Texture/skin01.png`), to a `.jpg` or
  `.png` file. The game loads it as the texture of that name with its `.jpg`
  or `.tga` extension (`Data/Texture/skin01.tga`), so its stored forms, a
  texture pack and `Override` apply as for any texture
  ([texture-packs.md](texture-packs.md)). This holds for the normal map
  below too. A link with a scheme
  (`data:` included), a drive or a leading `/`, one that leads out of the
  game's files, or one to another file type is not used, with a log line.
  Without `extras.texture`, the mesh's texture name is the linked file's
  (`skin01.tga`).
- **Material variants:** a file may give meshes other materials by name
  (`KHR_materials_variants`, for every LOD). A monster model's `mapVariants`
  (`Data/Monsters/Models.json`, [monster-data.md](monster-data.md)) picks the
  variant on some maps, for the textures, maps and factors of those meshes;
  the meshes keep their texture names. This is how a model looks different on
  one map (the Chaos Castle soldiers) without a second file. A normal map in a
  variant's material needs the TANGENT attribute as the default's does.
- **Normal maps (Enhanced lighting only):** a material's `normalTexture`
  (PNG, tangent space, +Y up, its `scale` applied to xy) needs a TANGENT
  attribute (4 components, w = ±1 for the handedness). Classic lighting
  ignores it.

A monster's head bone (`headBone` in `Data/Monsters/Models.json`) is a bone
name, or an index into the BMD's bones that is found in the file by that BMD
bone's name; the Yeti's breath bone is found by `Box03`. A name the model has
no bone for falls back to the root bone, with one log line. Wherever data
names a bone (a look's things on bones, a monster's link, named and spawn
bones, a worn item's bone), it may give the bone's name instead of its number.

### Attachment points

A node named `attach.<role>` with no transform, a child of a joint, says the
role hangs from that bone (`BMD::FindAttachment`). The game asks for
`weapon.right` and `weapon.left` (where a monster's weapons hang) and `head`
(the bone the head turns with) when data names none (`linkBones`, `headBone`),
else bones 20, 33 and 42. The player's file also names `hand.right` and
`hand.left` (Phoenix Soul Star gloves, else 28 and 37), `wing` (a worn wing
and the Blood Castle quest item, else 47), `cape` (a linked cape, else 19) and
`helper` (the Imp, else 34).
An attach node with a transform, a mesh or no joint above is left out and logged: offsets
aren't read yet. `tools/BmdToGlb/attach_points.py` moved the monsters' head and
two-hand link bones out of `Models.json` into their files, and gave the player
its roles.

### Part names and roles

Each mesh is a part, named by its glTF material: by default the texture's file
stem, unique in the model (`_2`, `_3`), which the converter writes. Data that
names a mesh (a look's meshes, glow, hidden and scrolling mesh, an item's glow
and none-blend meshes, a monster's glow, hidden and stream mesh, an effect
type's blend and hidden mesh) may give the part name instead of the number; a
name stands for every mesh of the part, or its first where one mesh is meant.
A part the model lacks is logged and drawn as no mesh.

A look that several models share names a part by a **role**, a name from
`Data/Models/PartRoles.json` (`body`, `glow`, `weapon`, ...) that each of those
models gives the part. `tools/BmdToGlb/glb_parts.py rename <file> <part>=<role>`
sets it and refuses names that are not roles; `glb_parts.py check` fails on a
name that is neither the default nor a role, is only digits, or is `none`, `all` or
`allEvenHidden`. `tools/BmdToGlb/look_parts.py` lists, for each look, the part
each of its mesh numbers is on in each model that uses it, and the numbers
whose parts differ between models: those need a role.

Code that draws a part of several models names it the same way. When those
models name the part differently, `tools/BmdToGlb/code_roles.json` gives each
model file's part its role, and `tools/BmdToGlb/apply_roles.py` writes the
roles of both tables into the files. `tools/BmdToGlb/name_code.py verify`, a
static test, fails when a name that code draws by is missing from a model the
draw reaches, unless that model has fewer parts than the name's place on the
others (it never had one there). A renamed part, or a remaster that drops one,
shows up there. The models a draw reaches are those of the condition around it
on the object's type (`o->Type`, a monster number) or on the model index it
draws (`b = &Models[Type]`), the model of a constant slot, or, for a render
style still written in code, the models of the items and effect types that name
the style in their `renderStyle`.

## Logs

| Log line | Meaning |
|---|---|
| `[data] Model MODEL_… is drawn from <file>` | The file replaced the BMD's bones and meshes. |
| `[render] Model file <file> is not used, <reason>; the BMD stays.` | The file was refused; the monster is drawn from its BMD. |
| `[render] Image <name> of <file> is not used, <reason>; its meshes keep their texture.` | An embedded image could not be decoded (neither PNG nor JPEG, unreadable, or above 2048 × 2048). |
| `[render] Image <name> of <file> could not be loaded as texture.` | The decoded image could not be uploaded. |
| `[render] Image <name> of <file> is not used, <reason> (<uri>).` | A linked image's `uri` is no relative path inside the game's files, or links a file that is no texture (`.jpg`, `.png`, `.OZJ`, `.OZT`). |
| `[render] Image <name> of <file> links <texture>, which is not found or not readable; ...` | No stored form of the linked texture is in a texture pack, `Override` or the game's files, or none decodes. |
| `[render] Model MODEL_… (<file>): mesh N has no texture <name>` | A mesh names a texture that is not in the monster's folder and carries no image. |
| `[render] Model <name> has no bone "<bone>"; the root bone stands in for it.` | A by-name bone lookup missed (logged once per model and name). |
| `[data] Data overlay <dir> is searched before <dir>` | `MU_DATA_OVERLAY` is in effect. |

## Tests

- `tests/render/test_glb_model.cpp` (`glb_model_tests`) loads
  `tests/render/data/Monster{14,01,33}.glb`, exports of the Elite Yeti, Bull
  Fighter and Bali BMDs without their textures, and compares bones, rest pose,
  meshes, animation and skinning with the BMDs; it also covers the refusals,
  LODs, normal maps, embedded images and the GPU vertex packing.
- `tests/data/test_model_files.cpp` (`model_files_data_tests`) covers the
  table, its fatal problems and warnings, and the overlay.
- `tests/render/test_animation_sampling.cpp` and
  `test_animation_playback_rule.cpp` cover the playback rule BMD and GLB
  models share.
