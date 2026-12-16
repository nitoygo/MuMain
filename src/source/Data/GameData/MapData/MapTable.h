#pragma once

#include "Data/GameData/Common/LocalizedString.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

// Data/Maps/Maps.json: what identifies a map, by the numbers the server sends: its name, the folder of its files
// (Data/World<n>, Data/Object<n>) when it is not the map number + 1, how many object types it loads when not 160, and
// how many ExtTile textures it loads, and where, when not the classic 16.
// One entry names every map that shares them, as the rounds of an event do.
//
//   { "formatVersion": 1,
//     "maps": [ { "maps": [0], "name": { "en": "Lorencia", "de": "Lorencia" } },
//               { "maps": [11, 12, 13, 14, 15, 16, 17, 52], "name": { "en": "Blood Castle" }, "filesFolder": 12 },
//               { "maps": [200], "name": { "en": "Test map" }, "objectTypes": 201,
//                 "extTiles": 29, "tileLayout": "alphaTileFirst" } ] }
namespace Data::Maps
{
constexpr int MapsFormatVersion = 1;
// Folders are a byte in the terrain file header.
constexpr int MinFilesFolder = 1;
constexpr int MaxFilesFolder = 255;
// The object types a map without objectTypes loads: Object1.bmd to Object160.bmd.
constexpr int ClassicObjectTypes = 160;
// The ExtTileNN.jpg a map without extTiles loads: ExtTile01 to ExtTile16.
constexpr int ClassicExtTiles = 16;
constexpr int MaxExtTiles = 84;

// Where a map's tile textures go. Classic: ExtTile01.jpg on is tile 14 on. AlphaTileFirst: AlphaTile01.Tga is tile
// 14, ExtTile01.jpg on is tile 15 on, and each ExtTileNN.tga is the grass of its tile.
enum class TileLayout
{
    Classic,
    AlphaTileFirst,
};

struct MapTiles
{
    int extTiles = ClassicExtTiles; // 0 to MaxExtTiles
    TileLayout layout = TileLayout::Classic;
};

// The tile id of ExtTile<n>.jpg (n from 1).
constexpr int ExtTileId(TileLayout layout, int n)
{
    return (layout == TileLayout::AlphaTileFirst ? 14 : 13) + n;
}

struct MapEntry
{
    std::vector<int> maps; // server map numbers
    LocalizedString name;
    int filesFolder = 0;                  // 0: the map number + 1
    int objectTypes = ClassicObjectTypes; // 1 to MAX_WORLD_OBJECTS
    MapTiles tiles;
};

// Reads the entries into `maps`; an entry with a fatal problem is left out, its problem in `issues`.
void ReadMapsJson(std::string_view text, const std::string& source, std::vector<MapEntry>& maps,
                  std::vector<Items::ItemDataIssue>& issues);

// The maps of the data, by server map number.
class MapTable
{
public:
    // Resolves the names of every language the entries have.
    void Build(const std::vector<MapEntry>& entries);
    // The name in the locale (English when it has none), or nothing when the data has no entry for the map. The text
    // stays valid until the next Build.
    const wchar_t* FindName(int map, std::string_view locale) const;
    // 0 when the data gives the map no files folder.
    int FindFilesFolder(int map) const;
    // ClassicObjectTypes when the data gives the map no count.
    int FindObjectTypes(int map) const;
    // The classic 16 when the data gives the map no tiles.
    MapTiles FindTiles(int map) const;

private:
    const MapEntry* FindEntry(int map) const;

    std::vector<MapEntry> m_entries;
    std::map<int, size_t> m_entryOfMap;
    std::map<std::string, std::map<int, std::wstring>, std::less<>> m_namesByLocale;
};

extern MapTable g_MapTable;
} // namespace Data::Maps
