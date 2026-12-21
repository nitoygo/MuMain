#include "Data/GameData/LookData/LookNames.h"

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
// Calls `bone` on each bone the look's things on bones name.
template <typename Look, typename Bone> void VisitBones(Look& look, Bone bone)
{
    for (auto& entry : look.onBones)
    {
        for (auto& at : entry.places.bones)
        {
            bone(at);
        }
        for (auto& [from, to] : entry.places.between)
        {
            bone(from);
            bone(to);
        }
    }
}

void AddOnce(std::vector<std::string>& names, const std::string& name)
{
    if (std::ranges::find(names, name) == names.end())
    {
        names.push_back(name);
    }
}
} // namespace

bool NamesByName(const LookDefinition& look)
{
    bool names = false;
    VisitMeshes(
        look, [&names](const MeshRef& mesh) { names = names || mesh.IsPart(); },
        [&names](const std::vector<MeshRef>& meshes)
        { names = names || std::ranges::any_of(meshes, &MeshRef::IsPart); });
    VisitBones(look, [&names](const BoneRef& bone) { names = names || bone.IsName(); });
    return names;
}

LookDefinition WithModelNumbers(const LookDefinition& look, const ModelNames& names, UnknownNames& unknown)
{
    const auto numbers = [&](const std::string& part)
    {
        std::vector<int> meshes = MeshesOf(names.parts, part);
        if (meshes.empty())
        {
            AddOnce(unknown.parts, part);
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
    VisitBones(numbered,
               [&](BoneRef& bone)
               {
                   if (!bone.IsName())
                   {
                       return;
                   }
                   const int number = names.bone ? names.bone(bone.name) : -1;
                   if (number < 0)
                   {
                       AddOnce(unknown.bones, bone.name);
                   }
                   bone = number < 0 ? NoSuchBone : number;
               });
    return numbered;
}
} // namespace Data::Looks
