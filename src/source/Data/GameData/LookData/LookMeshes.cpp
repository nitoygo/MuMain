#include "Data/GameData/LookData/LookMeshes.h"

#include <algorithm>
#include <optional>
#include <variant>

namespace Data::Looks
{
namespace
{
// Calls `single` on each mesh of the look that stands alone and `list` on each list of meshes.
template <typename Look, typename Single, typename List> void VisitMeshes(Look& look, Single single, List list)
{
    const auto optional = [&single](auto& mesh)
    {
        if (mesh)
        {
            single(*mesh);
        }
    };
    const auto values = [&optional](auto& itemValues)
    {
        optional(itemValues.glowMesh);
        optional(itemValues.hiddenMesh);
        optional(itemValues.scrollingMesh);
    };
    for (auto& layer : look.layers)
    {
        list(layer.meshes.meshes);
        if (auto* glow = std::get_if<MeshRef>(&layer.glowMesh))
        {
            single(*glow);
        }
        optional(layer.scrollingMesh);
        optional(layer.onlyWhen.hiddenMesh);
    }
    values(look.itemValuesAfter);
    for (auto& entry : look.valuesBefore)
    {
        optional(entry.onlyWhen.hiddenMesh);
        values(entry.values);
    }
}

std::vector<int> MeshesOf(std::span<const std::string> partNames, const std::string& part)
{
    std::vector<int> meshes;
    for (std::size_t i = 0; i < partNames.size(); ++i)
    {
        if (partNames[i] == part)
        {
            meshes.push_back(static_cast<int>(i));
        }
    }
    return meshes;
}
} // namespace

bool NamesParts(const LookDefinition& look)
{
    bool names = false;
    VisitMeshes(
        look, [&names](const MeshRef& mesh) { names = names || mesh.IsPart(); },
        [&names](const std::vector<MeshRef>& meshes)
        { names = names || std::ranges::any_of(meshes, &MeshRef::IsPart); });
    return names;
}

LookDefinition WithMeshNumbers(const LookDefinition& look, std::span<const std::string> partNames,
                               std::vector<std::string>& unknown)
{
    const auto numbers = [&](const std::string& part)
    {
        std::vector<int> meshes = MeshesOf(partNames, part);
        if (meshes.empty() && std::ranges::find(unknown, part) == unknown.end())
        {
            unknown.push_back(part);
        }
        return meshes;
    };
    LookDefinition numbered = look;
    VisitMeshes(
        numbered,
        [&numbers](MeshRef& mesh)
        {
            if (mesh.IsPart())
            {
                const std::vector<int> meshes = numbers(mesh.part);
                mesh = meshes.empty() ? NoSuchMesh : meshes.front();
            }
        },
        [&numbers](std::vector<MeshRef>& meshes)
        {
            std::vector<MeshRef> expanded;
            for (const MeshRef& mesh : meshes)
            {
                if (!mesh.IsPart())
                {
                    expanded.push_back(mesh);
                    continue;
                }
                for (const int number : numbers(mesh.part))
                {
                    expanded.push_back(number);
                }
            }
            // An empty list would mean every mesh.
            if (expanded.empty() && !meshes.empty())
            {
                expanded.push_back(NoSuchMesh);
            }
            meshes = std::move(expanded);
        });
    return numbered;
}
} // namespace Data::Looks
