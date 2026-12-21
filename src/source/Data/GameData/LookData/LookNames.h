#pragma once

#include "Data/GameData/LookData/LookDefinition.h"

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Names in looks: a look names a mesh by its number or its part (MeshRef), a bone by its number or its name (BoneRef),
// and the drawing turns the names into the numbers of the model it draws.
namespace Data::Looks
{
// Whether the look names a part or a bone anywhere it names a mesh or a bone.
[[nodiscard]] bool NamesByName(const LookDefinition& look);

// The names of a model: the part name of each mesh (BMD::PartNames, one per mesh) and the bone of a name (-1: none).
struct ModelNames
{
    std::span<const std::string> parts;
    std::function<int(std::string_view name)> bone;
};

// The names the model doesn't have, each once.
struct UnknownNames
{
    std::vector<std::string> parts;
    std::vector<std::string> bones;
};

// The look with each name turned into numbers for the model: a list of meshes takes every mesh of a part, a single
// mesh the part's first. A part the model doesn't have is left out of a list and is NoSuchMesh elsewhere; a bone it
// doesn't have is NoSuchBone, where nothing goes. Both are added to `unknown`.
[[nodiscard]] LookDefinition WithModelNumbers(const LookDefinition& look, const ModelNames& names,
                                              UnknownNames& unknown);
} // namespace Data::Looks
