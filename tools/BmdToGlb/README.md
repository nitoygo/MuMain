# BMD to GLB

Converts a MU BMD model (versions 0xA and 0xC) to a glTF 2.0 binary that
follows the loader's rules in [`docs/glb-models.md`](../../docs/glb-models.md). [`FORMAT.md`](FORMAT.md) lists what
the converter writes on top of those rules and what belongs in the file versus the data JSON.

Standard library only (and `tools/Textures/texture_forms.py`). Pillow is optional: with it, JPEG textures embed as PNG, which the loader needs;
without it they embed as JPEG, which viewers such as Blender read but the loader skips.

## Use

```sh
# For the game: meshes name their texture in extras; the loader opens it from the model's texture folders.
python -I tools/BmdToGlb/bmd_to_glb.py src/bin/Data/Monster/Monster14.bmd Monster14.glb --held 6 --model MODEL_ELITE_YETI

# Also linking each texture by uri (viewers and the game open the .jpg/.png files; an OZJ/OZT is linked by its standard name):
# the first folder that holds the texture, written relative to the GLB.
python -I tools/BmdToGlb/bmd_to_glb.py Monster14.bmd src/bin/Data/Monster/Monster14.glb --link-textures src/bin/Data/Monster,src/bin/Data/Player

# A material variant per look (KHR_materials_variants): the meshes whose texture is elsewhere in the variant's folders
# get a material linking that copy; Data/Monsters/Models.json "mapVariants" picks the variant by map.
python -I tools/BmdToGlb/bmd_to_glb.py Monster71.bmd src/bin/Data/Monster/Monster71.glb --link-textures src/bin/Data/Monster --variant chaosCastle=src/bin/Data/NPC

# With the textures inside (Blender, or a self-contained file): PNG as is, JPEG as PNG with Pillow, else JPEG.
python -I tools/BmdToGlb/bmd_to_glb.py src/bin/Data/Player/HelmMale02.bmd HelmMale02.glb --embed-textures src/bin/Data/Player
```

- `--held`: actions that stop on their last key instead of repeating; the BMD doesn't say which. It only drops the
  closing key 0 a repeating clip gets for viewers: the game holds or repeats an action by its own data (`Action_t.Loop`,
  e.g. `holdLastFrame` in `Data/Monsters/Models.json`) and picks the clip's keys by `source_keys`.
- `--model`: the model's code name, recorded in `asset.extras.mu`.

## Checks

`glb_model_tests` opens `tests/render/data/Monster21_converted.glb`, this tool's output for `Monster21.bmd`, without
its BMD and compares the two. For every model:

```sh
python -I tools/BmdToGlb/sweep.py src/bin/Data out/glb-sweep
MU_GLB_SWEEP_DIR=out/glb-sweep glb_model_tests -tc="*every converted BMD*"
```

`sweep.py` converts every `.bmd` below `Data/` (`out/glb-sweep/convert.json`: per file, `ok` or why not); the test
opens each BMD with `BMD::Open2` and its GLB with `LoadGlbAsModel` (no BMD) and compares model and bone names,
parents and dummies, action key counts and locks, mesh order, triangles and texture names, rest-pose corners,
UVs and normals, every bone's keys as code reads them (`BoneMatrixes`), and the pose at every key and half key of
every action, repeating and held (`out/glb-sweep/report.json`). Every model is the same but `NPC/BloodCastle01`, which
names a parent after two of its bones (43 and 44, no vertices, looked up by nobody); the converter puts them at
the root. The files not converted are not models (no `BMD` header; `BMD::Open2` refuses them too: minimaps,
gates, item tables).

## Part names

Each mesh is a part named by its glTF material (the texture's stem by default; `FORMAT.md`). Data may name a part
instead of a mesh number, and a look several models share names it by a role (`Data/Models/PartRoles.json`):

```
python -I tools/BmdToGlb/glb_parts.py default src/bin/Data      # default names on converted files, re-runnable
python -I tools/BmdToGlb/glb_parts.py rename <file> 1=glow       # give part 1 a role
python -I tools/BmdToGlb/glb_parts.py check src/bin/Data        # ctest model_part_names_are_roles
python -I tools/BmdToGlb/glb_conventions.py upgrade <file-or-folder>  # bring older files to conventions 2 (FORMAT.md)
python -I tools/BmdToGlb/glb_conventions.py check src/bin       # ctest shipped_glbs_follow_newest_conventions
python -I tools/BmdToGlb/look_parts.py [report.json]             # the part each look's mesh numbers land on
python -I tools/BmdToGlb/name_code.py report <file.cpp>...       # C++ bone numbers: the name each can take, or why not
python -I tools/BmdToGlb/name_code.py write <file.cpp>...        # write those names (then check_model_index_literals.py --update)
```

C++ that reaches a bone by number names it once the code shows which monster or NPC models it runs for
(`name_code.py`); `ctest model_index_literals_only_go_down` keeps the count of numbers left from growing.

## Reviewing GLB changes

GitHub shows a changed `.glb` as "binary file changed". `glb_diff.py report` says what changed inside every GLB between
two revisions: renamed or added parts, nodes and clips by name, other JSON by path, the binary chunk (geometry,
skeleton, keys) as a whole. Each change is listed once, with how many files have it. Paste it into the pull request.

```
python -I tools/BmdToGlb/glb_diff.py report origin/main HEAD       # HEAD omitted: the working tree
git config diff.glb.textconv "python -I tools/BmdToGlb/glb_diff.py textconv"   # git diff shows a GLB's JSON
```

## Attachment points

`attach_points.py` writes `attach.<role>` nodes (`weapon.right`, `weapon.left`, `head`) into the files whose
`Models.json` entry names those bones, and drops the keys there; the player gets its head and weapon roles. It refuses
a missing or doubly named bone, a shared file and a role already on another bone, before changing anything.

```
python -I tools/BmdToGlb/attach_points.py [--dry-run]
```

## Adding actions from another BMD

`append_clips.py` appends picked actions of another BMD (a newer client's, read straight from its zip) as new
`actionNN` clips after the GLB's last, joints matched by bone name. A bone the GLB lacks, or holds under another
parent, stops the run; the GLB's own content stays identical, checked with `compare_glb.py`. `action_map.json` beside
the output maps each source action to its new clip.

```
python -I tools/BmdToGlb/append_clips.py player.glb newer.zip:Data/Player/player.bmd 0x26-0x2e,0x156 out/player.glb
```

## Limits

- A GLB beside its BMD, with its name, replaces that model; the monster list may name a GLB directly.
- Everything MU keeps outside the BMD (play speeds, render passes, glow, effect bones) is not in the GLB.
- Lightmap coordinates and `Normal_t.BindVertex` are dropped; the client doesn't use them.
- One vertex per distinct corner (BMD vertex, normal and UV), so a mesh stays within `MAX_VERTICES` as its BMD does.
- A vertex on an out-of-range bone (shipped files use -8888) goes on bone 0, as `BMD::Open2` does; a key value that is
  no finite number takes the previous key's. Both are reported on stderr.
- Which actions hold their last key is game data (`--held`), not in the BMD.
