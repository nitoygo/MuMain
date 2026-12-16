#include "stdafx.h"

#include "MapTable.h"

#include "Core/Globals/_enum.h"
#include "Data/GameData/ItemData/ItemJsonCommon.h"
#include "Data/GameData/MapData/MapRef.h"

#include <set>

namespace Data::Maps
{
namespace
{
using Items::ItemDataIssue;
using Items::ItemDataIssueSeverity;
using Items::Json::OrderedJson;

constexpr const char* MapsKey = "maps";
constexpr const char* NameKey = "name";
constexpr const char* FilesFolderKey = "filesFolder";
constexpr const char* ObjectTypesKey = "objectTypes";
constexpr const char* ExtTilesKey = "extTiles";
constexpr const char* TileLayoutKey = "tileLayout";

bool ReadTileLayout(const OrderedJson& json, TileLayout& layout)
{
    if (json == "classic")
        layout = TileLayout::Classic;
    else if (json == "alphaTileFirst")
        layout = TileLayout::AlphaTileFirst;
    else
        return false;
    return true;
}

void AddIssue(std::vector<ItemDataIssue>& issues, ItemDataIssueSeverity severity, const std::string& source,
              const std::string& field, const std::string& message)
{
    issues.push_back({severity, source, ItemDataIssue::NoItem, ItemDataIssue::NoItem, field, message});
}
} // namespace

MapTable g_MapTable;

void ReadMapsJson(std::string_view text, const std::string& source, std::vector<MapEntry>& maps,
                  std::vector<ItemDataIssue>& issues)
{
    OrderedJson root;
    if (!Items::Json::ReadFileVersion(text, source, MapsFormatVersion, root, issues))
        return;
    const auto warn = [&](const std::string& field, const std::string& message)
    { AddIssue(issues, ItemDataIssueSeverity::Warning, source, field, message); };
    Items::Json::WarnAboutUnknownKeys(root, {Items::Json::Keys::FormatVersion, MapsKey}, "", warn);
    const auto entries = root.find(MapsKey);
    if (entries == root.end() || !entries->is_array())
    {
        AddIssue(issues, ItemDataIssueSeverity::Fatal, source, MapsKey, "missing or not a list of maps");
        return;
    }
    std::set<int> seen;
    for (size_t index = 0; index < entries->size(); ++index)
    {
        const OrderedJson& json = (*entries)[index];
        const std::string field = std::string(MapsKey) + "[" + std::to_string(index) + "]";
        const auto addFatal = [&](const std::string& f, const std::string& m)
        { AddIssue(issues, ItemDataIssueSeverity::Fatal, source, f, m); };
        const auto fail = [&](const std::string& key, const std::string& message)
        { addFatal(field + (key.empty() ? "" : "." + key), message); };
        if (!json.is_object() || !json.contains(MapsKey) || !json[MapsKey].is_array() || json[MapsKey].empty())
        {
            fail(MapsKey, "must be a list of server map numbers");
            continue;
        }
        MapEntry entry;
        bool valid = true;
        for (size_t i = 0; i < json[MapsKey].size() && valid; ++i)
        {
            const std::string mapField = field + "." + MapsKey + "[" + std::to_string(i) + "]";
            int map = 0;
            valid = Items::Json::ReadWholeNumberInRange(json[MapsKey][i], mapField, 0, MaxServerMap, map, addFatal);
            if (valid && !seen.insert(map).second)
            {
                addFatal(mapField, "names a map that an earlier entry names");
                valid = false;
            }
            entry.maps.push_back(map);
        }
        if (!valid)
            continue;
        if (!json.contains(NameKey) ||
            !Items::Json::ReadLocalizedString(json[NameKey], field + "." + NameKey, entry.name, addFatal) ||
            entry.name.GetNeutral().empty())
        {
            fail(NameKey, "needs an English name");
            continue;
        }
        if (const auto folder = json.find(FilesFolderKey);
            folder != json.end() &&
            !Items::Json::ReadWholeNumberInRange(*folder, field + "." + FilesFolderKey, MinFilesFolder, MaxFilesFolder,
                                                 entry.filesFolder, addFatal))
        {
            continue;
        }
        if (const auto types = json.find(ObjectTypesKey);
            types != json.end() && !Items::Json::ReadWholeNumberInRange(*types, field + "." + ObjectTypesKey, 1,
                                                                        MAX_WORLD_OBJECTS, entry.objectTypes, addFatal))
        {
            continue;
        }
        if (const auto extTiles = json.find(ExtTilesKey);
            extTiles != json.end() && !Items::Json::ReadWholeNumberInRange(*extTiles, field + "." + ExtTilesKey, 0,
                                                                           MaxExtTiles, entry.tiles.extTiles, addFatal))
        {
            continue;
        }
        if (const auto layout = json.find(TileLayoutKey);
            layout != json.end() && !ReadTileLayout(*layout, entry.tiles.layout))
        {
            fail(TileLayoutKey, "must be \"classic\" or \"alphaTileFirst\"");
            continue;
        }
        Items::Json::WarnAboutUnknownKeys(
            json, {MapsKey, NameKey, FilesFolderKey, ObjectTypesKey, ExtTilesKey, TileLayoutKey}, field + ".", warn);
        maps.push_back(std::move(entry));
    }
}

void MapTable::Build(const std::vector<MapEntry>& entries)
{
    m_entries = entries;
    m_entryOfMap.clear();
    m_namesByLocale.clear();
    for (size_t index = 0; index < m_entries.size(); ++index)
    {
        const MapEntry& entry = m_entries[index];
        for (const int map : entry.maps)
        {
            m_entryOfMap[map] = index;
            m_namesByLocale[std::string(LocalizedString::NeutralLocale)][map] =
                mu_utf8_to_wchar(entry.name.GetNeutral());
            for (const auto& [locale, text] : entry.name.GetTranslations())
                m_namesByLocale[locale][map] = mu_utf8_to_wchar(text);
        }
    }
}

const MapEntry* MapTable::FindEntry(int map) const
{
    const auto found = m_entryOfMap.find(map);
    return found != m_entryOfMap.end() ? &m_entries[found->second] : nullptr;
}

const wchar_t* MapTable::FindName(int map, std::string_view locale) const
{
    for (const std::string_view each : {locale, LocalizedString::NeutralLocale})
    {
        if (const auto names = m_namesByLocale.find(each); names != m_namesByLocale.end())
        {
            if (const auto name = names->second.find(map); name != names->second.end())
                return name->second.c_str();
        }
    }
    return nullptr;
}

int MapTable::FindFilesFolder(int map) const
{
    const MapEntry* entry = FindEntry(map);
    return entry != nullptr ? entry->filesFolder : 0;
}

int MapTable::FindObjectTypes(int map) const
{
    const MapEntry* entry = FindEntry(map);
    return entry != nullptr ? entry->objectTypes : ClassicObjectTypes;
}

MapTiles MapTable::FindTiles(int map) const
{
    const MapEntry* entry = FindEntry(map);
    return entry != nullptr ? entry->tiles : MapTiles{};
}
} // namespace Data::Maps
