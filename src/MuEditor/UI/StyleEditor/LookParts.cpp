#include "stdafx.h"

#ifdef _EDITOR

#include "LookParts.h"

#include "../MuEditor/UI/ItemTools/ItemMeshRows.h"
#include "Data/GameData/ItemData/ItemModelDatabase.h"
#include "Data/GameData/ItemData/ItemModelSlots.h"
#include "Data/GameData/ItemData/ItemType.h"
#include "RenderStyleCheckArea.h"
#include "Data/DataHandler/EffectData/EffectTypeStorage.h"
#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/ItemData/ItemJsonCommon.h"
#include "Render/Models/ZzzBMD.h"

#include <algorithm>
#include <set>

namespace MuEditor::Looks
{
std::vector<LookPart> PartsOf(int itemType)
{
    std::vector<LookPart> parts;
    if (!Data::Items::IsValidItemType(itemType))
    {
        return parts;
    }
    const BMD& model = Models[Data::Items::ToModelSlot(itemType)];
    const Data::Items::ItemModelDefinition* entry = g_ItemModelDatabase.Find(itemType);
    for (const Items::ItemMeshRow& row : Items::DescribeMeshes(model))
    {
        LookPart part{.mesh = row.mesh, .texture = row.texture};
        if (row.mesh >= 0 && static_cast<std::size_t>(row.mesh) < model.PartNames.size())
        {
            part.part = model.PartNames[row.mesh];
        }
        if (entry != nullptr)
        {
            if (const auto named = entry->meshNames.find(row.mesh); named != entry->meshNames.end())
            {
                part.name = named->second;
            }
        }
        parts.push_back(std::move(part));
    }
    for (LookPart& part : parts)
    {
        part.named = Data::IsPartName(part.part) && std::ranges::count(parts, part.part, &LookPart::part) == 1;
    }
    return parts;
}

bool IsPartRole(const std::string& name)
{
    // Read once it is found: the roles change with the data files, not while the editor runs.
    static std::set<std::string> roles;
    static bool read = false;
    if (!read)
    {
        const std::filesystem::path file =
            Data::Effects::GetEffectDataDirectory().parent_path() / "Models" / "PartRoles.json";
        if (const std::optional<std::string> text = Data::ReadTextFile(file))
        {
            read = true;
            const Data::Items::Json::OrderedJson json = Data::Items::Json::OrderedJson::parse(*text, nullptr, false);
            if (json.is_object() && json.contains("roles") && json["roles"].is_array())
            {
                for (const auto& role : json["roles"])
                {
                    if (role.is_object() && role.contains("name") && role["name"].is_string())
                    {
                        roles.insert(role["name"].get<std::string>());
                    }
                }
            }
        }
    }
    return roles.contains(name);
}

bool IsLookShared(const std::string& look, Data::Looks::LookKind kind)
{
    const bool effect = kind == Data::Looks::LookKind::Effect;
    const auto uses = [&](const Data::Items::ItemModelDefinition& model)
    { return model.Exists() && (effect ? model.effect : model.renderStyle) == look; };
    std::size_t users = static_cast<std::size_t>(std::ranges::count_if(g_ItemModelDatabase.GetAllSlots(), uses));
    if (!effect)
    {
        users += static_cast<std::size_t>(
            std::ranges::count(g_ItemModelDatabase.GetPartModels(), look, &Data::Items::PartModel::renderStyle));
    }
    const Data::Looks::RenderStyleCheckInput input = MakeEditorCheckInput();
    return users > 1 || (input.monsterUses && input.monsterUses(look, kind));
}

std::vector<LookPart> PartsForLook(int itemType, const std::string& look, Data::Looks::LookKind kind)
{
    std::vector<LookPart> parts = PartsOf(itemType);
    if (IsLookShared(look, kind))
    {
        for (LookPart& part : parts)
        {
            part.named = part.named && IsPartRole(part.part);
        }
    }
    return parts;
}

Data::MeshRef RefOf(int mesh, const std::vector<LookPart>& parts)
{
    const auto part = std::ranges::find(parts, mesh, &LookPart::mesh);
    return part != parts.end() && part->named ? Data::MeshRef(part->part) : Data::MeshRef(mesh);
}

std::vector<int> MeshesIn(const Data::MeshRef& mesh, const std::vector<LookPart>& parts)
{
    if (!mesh.IsPart())
    {
        return {mesh.number};
    }
    std::vector<int> meshes;
    for (const LookPart& part : parts)
    {
        if (part.part == mesh.part)
        {
            meshes.push_back(part.mesh);
        }
    }
    return meshes;
}

std::vector<Data::MeshRef> WithTicked(const std::vector<Data::MeshRef>& meshes, const std::vector<int>& ticked,
                                      const std::vector<LookPart>& parts)
{
    const auto isTicked = [&](int number) { return std::ranges::find(ticked, number) != ticked.end(); };
    std::vector<int> written;
    std::vector<Data::MeshRef> next;
    const auto write = [&](int number)
    {
        if (isTicked(number) && std::ranges::find(written, number) == written.end())
        {
            written.push_back(number);
            next.push_back(RefOf(number, parts));
        }
    };
    for (const Data::MeshRef& mesh : meshes)
    {
        const std::vector<int> own = MeshesIn(mesh, parts);
        if (mesh.IsPart() && std::ranges::all_of(own, isTicked))
        {
            written.insert(written.end(), own.begin(), own.end());
            next.push_back(mesh);
            continue;
        }
        std::ranges::for_each(own, write);
    }
    std::ranges::for_each(ticked, write);
    return next;
}

std::vector<std::size_t> LayersOn(const Data::Looks::LookDefinition& look, int mesh, std::string_view part)
{
    std::vector<std::size_t> layers;
    for (std::size_t index = 0; index < look.layers.size(); ++index)
    {
        const Data::Looks::MeshSet& meshes = look.layers[index].meshes;
        const bool everyPart = meshes.IsAll() || meshes.allBut;
        const bool listed = !everyPart && std::ranges::any_of(meshes.meshes, [&](const Data::Looks::MeshRef& ref)
                                                              { return ref.Reaches(mesh, part); });
        if (mesh == EveryPart ? everyPart : listed)
        {
            layers.push_back(index);
        }
    }
    return layers;
}

std::string PartLabel(const LookPart& part)
{
    if (!part.name.empty())
    {
        return part.name;
    }
    return std::to_string(part.mesh) + (part.texture.empty() ? "" : " \xc2\xb7 " + part.texture);
}
} // namespace MuEditor::Looks

#endif // _EDITOR
