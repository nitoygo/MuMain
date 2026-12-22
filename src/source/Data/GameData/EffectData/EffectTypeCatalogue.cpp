#include "stdafx.h"

#include "EffectTypeCatalogue.h"

#include "Data/GameData/EffectData/EffectTypeSymbols.h"

#include <algorithm>
#include <map>

namespace Data::Effects
{
EffectTypeCatalogue& EffectTypeCatalogue::GetInstance()
{
    static EffectTypeCatalogue instance;
    return instance;
}

void EffectTypeCatalogue::Build(EffectKind kind, std::span<const EffectTypeEntry> types)
{
    std::map<std::string_view, int> typeOfCode;
    for (const EffectTypeSymbol& symbol : GetEffectTypeSymbols(kind))
    {
        typeOfCode.emplace(symbol.code, symbol.type);
    }

    std::vector<NamedType> named;
    std::vector<EffectTypeCreateParams> createParams;
    std::vector<TypeSystems> systems;
    for (const EffectTypeEntry& entry : types)
    {
        const auto found = typeOfCode.find(entry.code);
        if (found == typeOfCode.end())
        {
            continue;
        }
        named.push_back({entry.name, found->second});
        if (kind == EffectKind::Effect && entry.create)
        {
            createParams.push_back({found->second, *entry.create});
        }
        if (kind == EffectKind::Effect && (!entry.system.empty() || !entry.systemVariants.empty()))
        {
            systems.push_back({found->second, entry.system, entry.systemVariants});
        }
    }
    if (kind == EffectKind::Effect)
    {
        std::ranges::sort(systems, {}, &TypeSystems::type);
        m_systems = std::move(systems);
        std::sort(createParams.begin(), createParams.end(),
                  [](const EffectTypeCreateParams& left, const EffectTypeCreateParams& right)
                  { return left.type < right.type; });
        m_createParams = std::move(createParams);
    }

    std::vector<NamedType>& byName = m_byName[ToIndex(kind)];
    byName = named;
    std::sort(byName.begin(), byName.end(),
              [](const NamedType& left, const NamedType& right) { return left.name < right.name; });

    std::vector<NamedType>& byType = m_byType[ToIndex(kind)];
    byType = std::move(named);
    std::sort(byType.begin(), byType.end(),
              [](const NamedType& left, const NamedType& right) { return left.type < right.type; });
}

std::optional<int> EffectTypeCatalogue::FindType(EffectKind kind, std::string_view name) const
{
    const std::vector<NamedType>& byName = m_byName[ToIndex(kind)];
    const auto found = std::lower_bound(byName.begin(), byName.end(), name,
                                        [](const NamedType& named, std::string_view key) { return named.name < key; });
    if (found == byName.end() || found->name != name)
    {
        return std::nullopt;
    }
    return found->type;
}

std::string_view EffectTypeCatalogue::GetName(EffectKind kind, int type) const
{
    const std::vector<NamedType>& byType = m_byType[ToIndex(kind)];
    const auto found = std::lower_bound(byType.begin(), byType.end(), type,
                                        [](const NamedType& named, int key) { return named.type < key; });
    if (found == byType.end() || found->type != type)
    {
        return {};
    }
    return found->name;
}

size_t EffectTypeCatalogue::GetTypeCount(EffectKind kind) const
{
    return m_byName[ToIndex(kind)].size();
}

std::vector<std::string_view> EffectTypeCatalogue::GetNames(EffectKind kind) const
{
    std::vector<std::string_view> names;
    const std::vector<NamedType>& byName = m_byName[ToIndex(kind)];
    names.reserve(byName.size());
    for (const NamedType& named : byName)
    {
        names.emplace_back(named.name);
    }
    return names;
}

std::span<const EffectTypeCreateParams> EffectTypeCatalogue::GetCreateParams() const
{
    return m_createParams;
}
std::string_view EffectTypeCatalogue::SystemOf(int type, int subType) const
{
    const auto found = std::ranges::lower_bound(m_systems, type, {}, &TypeSystems::type);
    if (found == m_systems.end() || found->type != type)
    {
        return {};
    }
    for (const EffectSystemVariant& variant : found->variants)
    {
        if (std::ranges::find(variant.subTypes, subType) != variant.subTypes.end())
        {
            return variant.system;
        }
    }
    return found->system;
}

std::vector<std::string_view> EffectTypeCatalogue::SystemNames() const
{
    std::vector<std::string_view> names;
    for (const TypeSystems& systems : m_systems)
    {
        if (!systems.system.empty())
            names.push_back(systems.system);
        for (const EffectSystemVariant& variant : systems.variants)
            names.push_back(variant.system);
    }
    std::ranges::sort(names);
    const auto [first, last] = std::ranges::unique(names);
    names.erase(first, last);
    return names;
}
} // namespace Data::Effects
