#include "stdafx.h"

#include "doctest.h"

#include "ClientDataScope.h"
#include "ShippedMapTableScope.h"

#include "Core/Globals/_TextureIndex.h"
#include "Core/Globals/_enum.h"
#include "Core/Text/Utf8.h"
#include "Data/DataHandler/MapData/MapTableStorage.h"
#include "Data/GameData/ItemData/ItemJsonCommon.h"
#include "Data/GameData/MapData/MapTable.h"
#include "I18N/All.h"
#include "World/MapInfra/MapManager.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
using Data::Items::ItemDataIssue;
using Data::Items::Json::OrderedJson;

// What the name switch, its event-map names and the folder rule gave for the classic maps (0 to 81) before the maps
// moved into Data/Maps/Maps.json.
OrderedJson ReadClassicBaseline()
{
    std::ifstream file(std::filesystem::path(__FILE__).parent_path() / "map_table_classic_baseline.json");
    REQUIRE(file.is_open());
    return OrderedJson::parse(file);
}

std::vector<Data::Maps::MapEntry> ReadMaps(const std::string& text, std::vector<ItemDataIssue>& issues)
{
    std::vector<Data::Maps::MapEntry> maps;
    Data::Maps::ReadMapsJson(text, "Maps.json", maps, issues);
    return maps;
}

std::string OneEntry(const OrderedJson& fields)
{
    OrderedJson entry = {{"maps", {200}}, {"name", {{"en", "Test map"}}}};
    entry.update(fields);
    return OrderedJson({{"formatVersion", 1}, {"maps", {entry}}}).dump();
}
} // namespace

TEST_CASE("The shipped map table gives every classic map the name and folder the code gave [data][maps]")
{
    const ShippedMapTableScope maps(MU_TEST_DATA_DIR);
    const OrderedJson baseline = ReadClassicBaseline();
    for (const auto& [locale, ignored] : baseline["maps"][0]["name"].items())
    {
        CAPTURE(locale);
        for (const auto& entry : baseline["maps"])
        {
            const int map = entry["map"].get<int>();
            CAPTURE(map);
            const wchar_t* name = Data::Maps::g_MapTable.FindName(map, locale);
            REQUIRE(name != nullptr);
            CHECK(std::wstring(name) == mu_utf8_to_wchar(entry["name"][locale].get<std::string>()));
        }
    }
    for (int map = 0; map < static_cast<int>(baseline["folders"].size()); ++map)
    {
        CAPTURE(map);
        CHECK(gMapManager.GetFilesFolder(map) == baseline["folders"][map].get<int>());
    }
    // The classic numbers the code named nothing: the login and character scenes and unused numbers.
    for (const int unnamed : {43, 44, 54, 55, 59, 60, 61, 73, 74, 75, 76, 77, 78})
    {
        CAPTURE(unnamed);
        CHECK(gMapManager.FindMapName(unnamed) == nullptr);
        CHECK(std::wstring(gMapManager.GetMapName(unnamed)) == I18N::Game::UnknownMap);
    }
    CHECK(gMapManager.FindMapName(-1) == nullptr);
}

TEST_CASE("One map entry names several maps, which share its name and files folder [data][maps]")
{
    const MapTableScope restore;
    std::vector<ItemDataIssue> issues;
    Data::Maps::g_MapTable.Build(ReadMaps(OneEntry({{"maps", {200, 203}}, {"filesFolder", 42}}), issues));
    REQUIRE(issues.empty());
    for (const int map : {200, 203})
    {
        CAPTURE(map);
        CHECK(gMapManager.GetFilesFolder(map) == 42);
        CHECK(std::wstring(gMapManager.GetMapName(map)) == L"Test map");
    }
    CHECK(gMapManager.GetFilesFolder(201) == 202);
    CHECK(gMapManager.FindMapName(201) == nullptr);
}

TEST_CASE("A map's name in a language without its own is the English one [data][maps]")
{
    const MapTableScope restore;
    std::vector<ItemDataIssue> issues;
    Data::Maps::g_MapTable.Build(ReadMaps(OneEntry({{"name", {{"en", "Test map"}, {"de", "Testkarte"}}}}), issues));
    REQUIRE(issues.empty());
    CHECK(std::wstring(Data::Maps::g_MapTable.FindName(200, "de")) == L"Testkarte");
    CHECK(std::wstring(Data::Maps::g_MapTable.FindName(200, "ja")) == L"Test map");
}

TEST_CASE("A map's object types come from the table, else the classic 160 [data][maps]")
{
    const MapTableScope restore;
    std::vector<ItemDataIssue> issues;
    const std::vector<Data::Maps::MapEntry> maps = ReadMaps(OneEntry({{"objectTypes", 201}}), issues);
    REQUIRE(issues.empty());
    REQUIRE(maps.size() == 1);
    CHECK(maps[0].objectTypes == 201);
    Data::Maps::g_MapTable.Build(maps);
    CHECK(gMapManager.GetObjectTypes(200) == 201);
    CHECK(gMapManager.GetObjectTypes(201) == 160);
    CHECK(gMapManager.GetObjectTypes(0) == 160);

    issues.clear();
    CHECK(ReadMaps(OneEntry({{"objectTypes", MAX_WORLD_OBJECTS}}), issues).size() == 1);
    CHECK(issues.empty());
}

TEST_CASE("A map's ExtTiles come from the table, else the classic 16 at tile 14 on [data][maps]")
{
    using Data::Maps::TileLayout;
    const MapTableScope restore;
    std::vector<ItemDataIssue> issues;
    Data::Maps::g_MapTable.Build(
        ReadMaps(OneEntry({{"maps", {200, 201}}, {"extTiles", 84}, {"tileLayout", "alphaTileFirst"}}), issues));
    REQUIRE(issues.empty());
    const Data::Maps::MapTiles tiles = Data::Maps::g_MapTable.FindTiles(201);
    CHECK(tiles.extTiles == 84);
    CHECK(tiles.layout == TileLayout::AlphaTileFirst);
    const Data::Maps::MapTiles classic = Data::Maps::g_MapTable.FindTiles(0);
    CHECK(classic.extTiles == 16);
    CHECK(classic.layout == TileLayout::Classic);

    // The classic layout loads ExtTile01..16 where the loop always did: tile 13 + n.
    for (int n = 1; n <= 16; ++n)
        CHECK(Data::Maps::ExtTileId(TileLayout::Classic, n) == 13 + n);
    // AlphaTile01 takes tile 14, so ExtTile01 is tile 15 and the last ExtTile the last tile with a grass texture.
    CHECK(Data::Maps::ExtTileId(TileLayout::AlphaTileFirst, 1) == 15);
    CHECK(Data::Maps::ExtTileId(TileLayout::AlphaTileFirst, Data::Maps::MaxExtTiles) == MAX_MAP_TILES - 1);
    CHECK(MapGrassTexture(Data::Maps::ExtTileId(TileLayout::AlphaTileFirst, Data::Maps::MaxExtTiles)) ==
          BITMAP_MAPGRASS_END);

    issues.clear();
    const std::vector<Data::Maps::MapEntry> none =
        ReadMaps(OneEntry({{"extTiles", 0}, {"tileLayout", "classic"}}), issues);
    REQUIRE(none.size() == 1);
    CHECK(issues.empty());
    CHECK(none[0].tiles.extTiles == 0);
}

TEST_CASE("A map entry with wrong maps, name, folder, object types or tiles is a fatal problem [data][maps]")
{
    for (const OrderedJson& fields : {OrderedJson{{"filesFolder", -1}},
                                      OrderedJson{{"filesFolder", 0}},
                                      OrderedJson{{"filesFolder", 256}},
                                      OrderedJson{{"filesFolder", 1.5}},
                                      OrderedJson{{"filesFolder", "42"}},
                                      OrderedJson{{"filesFolder", nullptr}},
                                      OrderedJson{{"maps", {-1}}},
                                      OrderedJson{{"maps", {256}}},
                                      OrderedJson{{"maps", {"1"}}},
                                      OrderedJson{{"maps", OrderedJson::array()}},
                                      OrderedJson{{"maps", 200}},
                                      OrderedJson{{"maps", {200, 200}}},
                                      OrderedJson{{"name", {{"de", "Nur deutsch"}}}},
                                      OrderedJson{{"name", 7}},
                                      OrderedJson{{"objectTypes", 0}},
                                      OrderedJson{{"objectTypes", MAX_WORLD_OBJECTS + 1}},
                                      OrderedJson{{"objectTypes", 1.5}},
                                      OrderedJson{{"objectTypes", "201"}},
                                      OrderedJson{{"extTiles", -1}},
                                      OrderedJson{{"extTiles", Data::Maps::MaxExtTiles + 1}},
                                      OrderedJson{{"extTiles", 1.5}},
                                      OrderedJson{{"extTiles", "16"}},
                                      OrderedJson{{"tileLayout", "newer"}},
                                      OrderedJson{{"tileLayout", 1}}})
    {
        CAPTURE(fields.dump());
        std::vector<ItemDataIssue> issues;
        CHECK(ReadMaps(OneEntry(fields), issues).empty());
        CHECK(Data::Items::HasFatal(issues));
    }
}

TEST_CASE("A map two entries name is a fatal problem, an unknown field a warning [data][maps]")
{
    std::vector<ItemDataIssue> issues;
    ReadMaps(R"({"formatVersion":1,"maps":[{"maps":[1],"name":{"en":"A"}},{"maps":[2,1],"name":{"en":"B"}}]})", issues);
    REQUIRE(issues.size() == 1);
    CHECK(issues[0].field == "maps[1].maps[1]");
    CHECK(Data::Items::HasFatal(issues));

    issues.clear();
    CHECK(ReadMaps(OneEntry({{"colour", "red"}}), issues).size() == 1);
    REQUIRE(issues.size() == 1);
    CHECK(issues[0].severity == Data::Items::ItemDataIssueSeverity::Warning);
    CHECK(issues[0].field == "maps[0].colour");
}

TEST_CASE("Map names follow the UI language [data][maps]")
{
    ClientDataScope client(std::filesystem::path(MU_TEST_DATA_DIR).parent_path());
    const MapTableScope restore;
    std::string error;
    REQUIRE(Data::Maps::LoadMapTable(error));
    const OrderedJson baseline = ReadClassicBaseline();
    const wchar_t* english = gMapManager.GetMapName(1);
    I18N::SetLocale("de");
    for (const auto& entry : baseline["maps"])
    {
        const int map = entry["map"].get<int>();
        CAPTURE(map);
        CHECK(std::wstring(gMapManager.GetMapName(map)) == mu_utf8_to_wchar(entry["name"]["de"].get<std::string>()));
    }
    // A name handed out before the change still reads.
    CHECK(std::wstring(english) == L"Dungeon");
}

TEST_CASE("A client folder without Data/Maps/Maps.json stops the start with a message [data][maps]")
{
    const std::filesystem::path empty = std::filesystem::temp_directory_path() / "mu-map-table-empty";
    std::filesystem::create_directories(empty);
    {
        ClientDataScope client(empty);
        const MapTableScope restore;
        std::vector<Data::Maps::MapEntry> maps;
        const std::vector<ItemDataIssue> issues = Data::Maps::ReadMapsFile(maps);
        REQUIRE(issues.size() == 1);
        CHECK(issues[0].message == "could not be read");
        CHECK(Data::Items::HasFatal(issues));
        std::string error;
        CHECK_FALSE(Data::Maps::LoadMapTable(error));
        CHECK_FALSE(error.empty());
    }
    std::error_code ignored;
    std::filesystem::remove_all(empty, ignored);
}

#ifdef _EDITOR
#include "UI/DataChecks/FileCheckArea.h"

TEST_CASE("Data Checks: the map table area finds no problem in the shipped file [editor][maps]")
{
    ClientDataScope client(std::filesystem::path(MU_TEST_DATA_DIR).parent_path());
    const std::unique_ptr<MuEditor::DataChecks::DataCheckArea> area = MuEditor::DataChecks::CreateMapTableCheckArea();
    CHECK(std::string(area->GetName()) == I18N::Editor::Maps);
    std::vector<ItemDataIssue> issues;
    area->Check(issues);
    for (const ItemDataIssue& issue : issues)
    {
        INFO(issue.ToString());
        CHECK(false);
    }
}

TEST_CASE("A files folder without its Data/World<n> is a warning [data][maps]")
{
    ClientDataScope client(std::filesystem::path(MU_TEST_DATA_DIR).parent_path());
    std::vector<ItemDataIssue> issues;
    const std::vector<Data::Maps::MapEntry> maps = ReadMaps(OneEntry({{"filesFolder", 250}}), issues);
    REQUIRE(issues.empty());
    Data::Maps::CheckFilesFolders(maps, "Maps.json", issues);
    REQUIRE(issues.size() == 1);
    CHECK(issues[0].severity == Data::Items::ItemDataIssueSeverity::Warning);
    CHECK(issues[0].field == "maps[0].filesFolder");
}
#endif
