#pragma once

#include "Data/GameData/Common/MeshLimits.h"

#include <string>
#include <string_view>
#include <utility>

namespace Data
{
// A mesh of a model: its number, or the name of its part (BMD::PartNames), which stands for every mesh of that part.
// What uses it turns a name into the numbers of the model at hand (BMD::MeshesOfPart).
struct MeshRef
{
    int number = -1;
    std::string part;

    MeshRef() = default;
    // Implicit, so a number still reads as a mesh.
    MeshRef(int mesh) : number(mesh) {} // NOLINT(google-explicit-constructor)
    explicit MeshRef(std::string partName) : part(std::move(partName)) {}

    [[nodiscard]] bool IsPart() const
    {
        return !part.empty();
    }
    bool operator==(const MeshRef&) const = default;
    bool operator==(int mesh) const
    {
        return part.empty() && number == mesh;
    }
    // Whether it reaches mesh `mesh` of a model, whose part name for that mesh is `meshPart`.
    [[nodiscard]] bool Reaches(int mesh, std::string_view meshPart) const
    {
        return IsPart() ? part == meshPart : number == mesh;
    }
};

// Whether data may name a part so: not empty, not a word the look files give a meaning (none, all, allEvenHidden),
// and not only digits, which would read as a number.
inline bool IsPartName(std::string_view name)
{
    return !name.empty() && name != "none" && name != "all" && name != "allEvenHidden" &&
           name.find_first_not_of("0123456789") != std::string_view::npos;
}

// What a part name a model doesn't have turns into: a number no mesh has, so the reference draws, hides and matches
// nothing.
inline constexpr int NoSuchMesh = MaxModelMeshes;
} // namespace Data
