#pragma once

#include "Data/GameData/ModelData/ModelFiles.h"

#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

class BMD;

namespace Render::Models::Gltf
{
// Replaces the bones and meshes of `model` - opened from its BMD or its own
// glTF binary (LoadGlbAsModel), not yet replaced, textures not yet opened,
// its data not shared - with those of the glTF binary `file`
// and attaches the file's SkinnedModel
// (BMD::GltfModel). The BMD's actions stay: they are the MU timeline the
// file's clips are played on. `actions` names other clips than the default
// "actionNN" for some actions and `lod` when the file's LOD 1 and 2 are drawn
// (Data/Models/ModelFiles.json). LOD 1 and 2 are optional; each may need at
// most as many BMD meshes as LOD 0 (mesh i of a LOD stands in for BMD mesh i).
//
// Joints are matched to the BMD's bones by name (a dummy bone, which has no
// name in the BMD, is "dummy<index>"); the file's other joints are appended
// after them, parents first. Space: glTF (x, y, z) is MU (x, -z, y).
//
// Refuses the file - false, `model` unchanged, the reason in `reason` and in
// the render log - when it cannot be read, lacks a bone of the BMD, has more
// than MAX_BONES joints, is not one skin with inverse bind matrices, or breaks
// another rule of the conventions the loader depends on.
bool LoadGlbIntoBmd(BMD& model, const std::filesystem::path& file,
                    const std::map<int, Data::Models::ActionClip>& actions, std::string& reason,
                    const Data::Models::LodSettings& lod = {});
// A model drawn from its glTF binary alone, no BMD: its actions come from the clips "actionNN" (key count and
// locked root from the clip's extras bmd_keys, lock_positions and bmd_positions, as bmd_to_glb writes them; else
// ClipKeysOfLength), its bones from the joints in file order, its meshes from the file. False, `model` empty,
// the reason in `reason` and the render log, when the file has no such clip or LoadGlbIntoBmd refuses it.
bool LoadGlbAsModel(BMD& model, const std::filesystem::path& file, std::string& reason);
// The MU key count of a clip made elsewhere (no bmd_keys), `seconds` long: one key per 0.04 s, the 25 fps reference
// frame, so at a play speed of 1 the clip plays as long as it was made, whatever rate it was sampled at. A locked
// clip (extras lock_positions) or one that holds its last key (extras loops false) has one key more, as MU stops or
// wraps those a key early.
int ClipKeysOfLength(float seconds, bool lockPositions, bool held);
// Copies `name` into the fixed field `out` (a bone's or a model's name), NUL-terminated. A name too long is cut
// before the UTF-8 character that would not fit whole, so a conventions 2 name stays UTF-8; a conventions 1 name
// came from a BMD field no longer than the field, so it is never cut.
void CopyName(std::span<char> out, std::string_view name);
// The texture an image of the model file `modelFile` links to (glTF images[].uri, %-escapes decoded), as the game
// asks for it (ModelImage::file): the uri taken from the model file's folder, '\' between folders, with the
// ".jpg"/".tga" extension of its texture form (Render::Textures::AskedNameOf), so "x.png" next to
// "Data\Item\Sword34.glb" is "Data\Item\x.tga". Nullopt, with the reason, for a uri that is no relative path
// (a scheme, data: included, a drive or a leading slash), one that leads above the folder a relative `modelFile`
// starts in, or a file that is no texture form.
std::optional<std::wstring> LinkedTextureOf(const std::filesystem::path& modelFile, const char* uri,
                                            std::string& reason);
} // namespace Render::Models::Gltf
