#pragma once

#include "Data/GameData/LookData/LookDefinition.h"

#include <span>
#include <string>
#include <vector>

// Part names in looks (MeshRef): a look names a mesh by its number or by its part, and the drawing turns the names
// into the numbers of the model it draws.
namespace Data::Looks
{
// Whether the look names a part anywhere it names a mesh.
[[nodiscard]] bool NamesParts(const LookDefinition& look);

// The look with each part name turned into numbers for a model whose meshes have these part names (BMD::PartNames,
// one per mesh): a list of meshes takes every mesh of the part, a single mesh the part's first. A name the model
// doesn't have is left out of a list and is NoSuchMesh elsewhere; it is added to `unknown` once.
[[nodiscard]] LookDefinition WithMeshNumbers(const LookDefinition& look, std::span<const std::string> partNames,
                                             std::vector<std::string>& unknown);
} // namespace Data::Looks
