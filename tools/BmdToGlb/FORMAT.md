# What the GLB carries

## `mu` conventions 1: the base

MuMain's loader rules (space, joints, clips, meshes, LODs, textures) are in `docs/glb-models.md`. What `bmd_to_glb.py --conventions 1` writes; conventions 2 change some rows (below):

| Where | Field | Meaning | Read by MuMain |
|---|---|---|---|
| `asset.extras.mu` | `conventions` 1, `source`, `model` | Format version, source BMD file, model code name | no |
| `asset.extras.mu` | `bmdVersion`, `name` | BMD version byte (0xA/0xC) and the model name inside it | name: when the file stands without a BMD |
| node `mu_root` | rotation −90° about X | Turns MU (x, y, z) into glTF (x, z, −y). Bones, vertices and bind matrices below it stay in MU space | yes |
| joint node *i* + 1 | name, TRS | BMD bone *i*; a dummy bone is `dummy<i>` at the root, with no TRS (read back as a dummy when the file stands without a BMD); rest pose = key 0 of action 0 | yes |
| primitive *i* | `extras.texture`, `bmd_mesh` | Texture name and BMD mesh index; one vertex per distinct corner (BMD vertex, normal, UV), so a mesh stays within `MAX_VERTICES` like its BMD | texture: yes |
| material *i* | name | The part's name (BMD mesh *i*): the texture's file stem, unique in the model with the first free `_2`, `_3` (`bmd.part_names`; `BMD::PartNames` gives a BMD the same). Data names parts by it; a role (`body`, `blade`) replaces it where a shared look needs one. `glb_parts.py` sets and renames them | yes |
| material *i* | `baseColorTexture` → `images[].uri` | With `--link-textures`: the texture as its standard file (`x.jpg`, `x.png`) in the first folder that holds it in any form, relative to the GLB; the game loads it as the texture of that name (OZJ/OZT included). One image per distinct file | no: `extras.texture` and the texture folders stand without it |
| root, primitive *i* | `KHR_materials_variants` | With `--variant NAME=DIRS`: the variant's name, and for each mesh whose texture the variant's folders hold as another file, a copy of its material linking that file | no: without it the default materials draw |
| primitive | `extras.bmd_texture` | `Mesh_t.Texture`, the index MU's BlendMesh compares | no |
| node `attach.<role>` | no transform, child of a joint | The role hangs from that joint's bone (`weapon.right`, `weapon.left`, `head`; the player also `hand.right`, `hand.left`, `wing`, `cape`, `helper`); written by `attach_points.py`, not by the converter | yes |
| mesh node | `extras.lod` | 0, 1 or 2 | yes |
| clip `actionNN` | Every MU key of the action as the BMD holds it, 25 keys per second; a repeating action (not `--held`) adds a closing key 0 so viewers play it round | The game samples the keys its playback rule picks (`AnimationSampling.h`: held, locked, wrap), by `source_keys` | yes |
| clip | `extras.bmd_action`, `bmd_keys`, `lock_positions`, `loops`, `source_keys` | BMD action, key count, lock flag, repeats or holds, BMD key of each clip key | `bmd_keys`, `source_keys`: yes; `lock_positions`: when the file stands without a BMD |
| clip | `extras.bmd_positions` | A locked action's per-key root offsets (`Action_t.Positions`) | when the file stands without a BMD |

Names (bones, the model's) are the BMD's bytes, one code point per byte (the Korean code page shows as Latin-1); the loader turns them back into those bytes.

## `mu` conventions 2 (the default)

What viewers and other tools read, in place of MU's habits. The rest is conventions 1.

| Where | Conventions 1 | Conventions 2 |
|---|---|---|
| `asset.extras.mu.conventions` | 1 | 2 |
| Names (bones, the model's, the skin's) | The BMD's bytes, one code point per byte | UTF-8: the BMD's bytes decoded from its code page (CP949). A character a fixed-size BMD field cut in half is dropped; shipped files have this only in model names, which nothing looks up. The loader keeps the names as they are |
| material `alphaMode` | `OPAQUE` | `MASK` with `alphaCutoff` 0.25 when the linked or embedded `.tga` texture has a pixel the game's alpha test drops (alpha 63 and below, `Render/Textures/AlphaTestHoles.h`), so viewers show the holes the game shows; else `OPAQUE`. The game finds holes in the image itself and reads neither field |
| LODs | `extras.lod` on each mesh node | LOD 0's node lists the coarser LODs' nodes in `MSFT_lod` `ids`; no `extras.lod`. The loader reads both |

Every shipped file follows conventions 2 (ctest `shipped_glbs_follow_newest_conventions`). `glb_conventions.py upgrade`
brings a conventions 1 file there without its BMD, to the byte the file the converter writes. The loader still reads
conventions 1, for files made before them; `sweep.py` writes conventions 1 to compare names with the BMD's bytes.

With these, the BMD can be rebuilt from the GLB, except for the lightmap coordinates and `Normal_t.BindVertex`, which MuMain doesn't use.

## Next: what else the file should carry

MuMain's data design decides this. The `.glb` is the **asset**: geometry, skeleton, clips, and names. **Looks and game values stay in the data JSON**, referenced by name. So the file gets no render metadata.

- **Looks are named data, picked per item:** `RenderStyles.json`, edited in the Style Editor, one format for every area (roadmap D25).
  - Items that share one model file have different looks (shared models, level variants), so a look stored in the file would sit at the wrong level.
  - It would also be a second source of truth that no editor sees.
- **Model values are model entries** (`Data/Items/Models/*.json`, `Data/Monsters/Models.json`, `ModelFiles.json`): animation speeds, held actions, texture folders, head, weapon and named bones, and the action-to-clip map.
- **What the file carries that data can't:**
  - **Mesh names.** A glTF mesh has a name; item models from `.glb` were planned to give part names this way (looks design L38).
  - **Readable bone names**, as node names: the roadmap's bone labels "belong to the model file".
  - **Clip names, LODs, and Enhanced texture maps** (normal maps today; more Enhanced maps would follow the same route).
  - **Alpha that is truly the texture's:** holes come from the image (`hasHoles`), not from a flag.
- **`extras` are import hints, never runtime data.** The BMD facts above keep the conversion lossless. A future importer (an editor's "add a model from .glb") may read `extras.mu` to fill in a new model entry once; the entry is the truth from then on.
