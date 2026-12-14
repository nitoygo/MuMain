#include "stdafx.h"

#include "MapTable.h"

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
constexpr const char* MapKey = "map";
constexpr const char* NameKey = "name";
constexpr const char* FilesFolderKey = "filesFolder";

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
        const auto fail = [&](const std::string& key, const std::string& message)
        { AddIssue(issues, ItemDataIssueSeverity::Fatal, source, field + (key.empty() ? "" : "." + key), message); };
        long long number = -1;
        if (!json.is_object() || !json.contains(MapKey) || !Items::Json::ReadWholeNumber(json[MapKey], number) ||
            number < 0 || number > MaxServerMap)
        {
            fail(MapKey, "must be a server map number from 0 to " + std::to_string(MaxServerMap));
            continue;
        }
        if (!seen.insert(static_cast<int>(number)).second)
        {
            fail(MapKey, "names a map that an earlier entry names");
            continue;
        }
        MapEntry entry;
        entry.map = static_cast<int>(number);
        if (!json.contains(NameKey) ||
            !Items::Json::ReadLocalizedString(json[NameKey], field + "." + NameKey, entry.name,
                                              [&](const std::string& f, const std::string& m)
                                              { AddIssue(issues, ItemDataIssueSeverity::Fatal, source, f, m); }) ||
            entry.name.GetNeutral().empty())
        {
            fail(NameKey, "needs an English name");
            continue;
        }
        if (const auto folder = json.find(FilesFolderKey);
            folder != json.end() &&
            !Items::Json::ReadWholeNumberInRange(*folder, field + "." + FilesFolderKey, MinFilesFolder, MaxFilesFolder,
                                                 entry.filesFolder, [&](const std::string& f, const std::string& m)
                                                 { AddIssue(issues, ItemDataIssueSeverity::Fatal, source, f, m); }))
        {
            continue;
        }
        Items::Json::WarnAboutUnknownKeys(json, {MapKey, NameKey, FilesFolderKey}, field + ".", warn);
        maps.push_back(std::move(entry));
    }
}

void MapTable::Build(const std::vector<MapEntry>& maps)
{
    m_maps.clear();
    m_namesByLocale.clear();
    for (const MapEntry& entry : maps)
        m_maps[entry.map] = entry;
}

const wchar_t* MapTable::FindName(int map, std::string_view locale)
{
    const auto entry = m_maps.find(map);
    if (entry == m_maps.end())
        return nullptr;
    // One text per locale and map, made on first use, so a text handed out stays valid across locale changes.
    auto names = m_namesByLocale.find(locale);
    if (names == m_namesByLocale.end())
        names = m_namesByLocale.emplace(std::string(locale), std::map<int, std::wstring>{}).first;
    auto name = names->second.find(map);
    if (name == names->second.end())
        name = names->second.emplace(map, mu_utf8_to_wchar(entry->second.name.Get(locale))).first;
    return name->second.c_str();
}

int MapTable::FindFilesFolder(int map) const
{
    const auto entry = m_maps.find(map);
    return entry != m_maps.end() ? entry->second.filesFolder : 0;
}
} // namespace Data::Maps
