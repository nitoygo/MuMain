#pragma once

#ifdef _EDITOR

#include "Data/GameData/LookData/LookDefinition.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// The parts list of the Style Editor (design L35, L38): the meshes of the item the preview draws, each with its name
// and texture, and the layers of the look on each.
namespace MuEditor::Looks
{
// The row of every part: the layers of every mesh, or of all but some.
inline constexpr int EveryPart = -1;
// The base row: the layers of the item's own texture, on whatever meshes (design L40).
inline constexpr int BasePart = -2;

struct LookPart
{
    int mesh = EveryPart;
    // The name the model gives the mesh (meshNames); empty for none.
    std::string name;
    std::string texture;
    // The model's part name of the mesh (BMD::PartNames), which a look can name it by.
    std::string part;
    // Whether the fields write the mesh by its part name rather than its number: the name is the model's only part of
    // that name and data may use it, and either the look has no other user or the name is a role
    // (Data/Models/PartRoles.json), which every model that shares a look gives the same part (PartsForLook).
    bool named = false;
};

// The meshes of the item's loaded model with their names; none while it is not loaded. A part is named when its
// name is the model's only part of that name.
std::vector<LookPart> PartsOf(int itemType);

// PartsOf for the fields of the look of that name and kind: a part of a look other items or monsters use too is
// named only when its name is a role, as other models may have another part at that number.
std::vector<LookPart> PartsForLook(int itemType, const std::string& look, Data::Looks::LookKind kind);

// Whether another item, part model or monster than one item uses the look of that name and kind.
bool IsLookShared(const std::string& look, Data::Looks::LookKind kind);

// Whether the name is a role of Data/Models/PartRoles.json.
bool IsPartRole(const std::string& name);

// The reference the fields write for the mesh: its part name when the part is named, else its number.
Data::MeshRef RefOf(int mesh, const std::vector<LookPart>& parts);

// The meshes of the picked item's model an entry of a list reaches: a name every mesh of its part.
std::vector<int> MeshesIn(const Data::MeshRef& mesh, const std::vector<LookPart>& parts);

// The list `meshes` after the checkboxes left `ticked` (mesh numbers) ticked, its entries in order: a name while every
// mesh of its part stays ticked (one the model lacks as it is), else its ticked meshes; a newly ticked mesh goes last.
// A mesh written anew is written by RefOf.
std::vector<Data::MeshRef> WithTicked(const std::vector<Data::MeshRef>& meshes, const std::vector<int>& ticked,
                                      const std::vector<LookPart>& parts);

// The layers of the look on the part, in drawing order: those that list the mesh, or for EveryPart those of every mesh
// and of every mesh but some.
std::vector<std::size_t> LayersOn(const Data::Looks::LookDefinition& look, int mesh, std::string_view part = {});

// "Crystal", or "1 · wand44_R.jpg" for a part without a name.
std::string PartLabel(const LookPart& part);
} // namespace MuEditor::Looks

#endif // _EDITOR
