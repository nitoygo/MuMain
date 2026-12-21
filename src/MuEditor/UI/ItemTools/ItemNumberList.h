#pragma once

#ifdef _EDITOR

#include "Data/GameData/Common/MeshRef.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Mesh numbers as the model tool writes them in a text field: "1, 3".
namespace MuEditor::Items::NumberList
{
std::string Format(const std::vector<int>& numbers);
// nullopt when the text has something that is not a number 0 or more.
std::optional<std::vector<int>> Parse(std::string_view text);

// Meshes by number or part name: "1, 3, blade". Part names are separated by commas.
std::string FormatMeshes(const std::vector<Data::MeshRef>& meshes);
std::string FormatMesh(const Data::MeshRef& mesh);
// nullopt when a number is below 0.
std::optional<std::vector<Data::MeshRef>> ParseMeshes(std::string_view text);
// One mesh, by number or part name (Data::IsPartName); nullopt for anything else.
std::optional<Data::MeshRef> ParseMesh(std::string_view text);
} // namespace MuEditor::Items::NumberList

#endif // _EDITOR
