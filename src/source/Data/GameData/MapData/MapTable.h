#pragma once

#include "Data/GameData/Common/LocalizedString.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

// Data/Maps/Maps.json: what identifies a map, by the number the server sends: its name and, when it is not the map
// number + 1, the folder of its files (Data/World<n>, Data/Object<n>).
//
//   { "formatVersion": 1,
//     "maps": [ { "map": 0, "name": { "en": "Lorencia", "de": "Lorencia" } },
//               { "map": 13, "name": { "en": "Blood Castle" }, "filesFolder": 12 } ] }
namespace Data::Maps
{
constexpr int MapsFormatVersion = 1;
// Folders are a byte in the terrain file header.
constexpr int MinFilesFolder = 1;
constexpr int MaxFilesFolder = 255;

struct MapEntry
{
    int map = 0; // server map number
    LocalizedString name;
    int filesFolder = 0; // 0: the map number + 1
};

// Reads the entries into `maps`; an entry with a fatal problem is left out, its problem in `issues`.
void ReadMapsJson(std::string_view text, const std::string& source, std::vector<MapEntry>& maps,
                  std::vector<Items::ItemDataIssue>& issues);

// The maps of the data, by server map number.
class MapTable
{
public:
    void Build(const std::vector<MapEntry>& maps);
    // The name in the locale (English when it has none), or nothing when the data has no entry for the map. The text
    // stays valid until the next Build.
    const wchar_t* FindName(int map, std::string_view locale);
    // 0 when the data gives the map no files folder.
    int FindFilesFolder(int map) const;

private:
    std::map<int, MapEntry> m_maps;
    std::map<std::string, std::map<int, std::wstring>, std::less<>> m_namesByLocale;
};

extern MapTable g_MapTable;
} // namespace Data::Maps
