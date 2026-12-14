#include "stdafx.h"

#include "doctest.h"

#include "ClientDataScope.h"

#include "Core/Text/Utf8.h"
#include "Data/DataHandler/MapData/MapTableStorage.h"
#include "Data/DataHandler/TextFile.h"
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

class MapTableScope
{
public:
    ~MapTableScope()
    {
        Data::Maps::g_MapTable = m_previous;
    }

private:
    Data::Maps::MapTable m_previous = Data::Maps::g_MapTable;
};

// What the name switch, its event-map names and the folder rule gave before the maps moved into Data/Maps/Maps.json.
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

std::string OneMap(const OrderedJson& fields)
{
    OrderedJson entry = {{"map", 200}, {"name", {{"en", "Test"}}}};
    entry.update(fields);
    return OrderedJson({{"formatVersion", 1}, {"maps", {entry}}}).dump();
}
} // namespace

TEST_CASE("The shipped map table gives every classic map the name and folder the code gave [data][maps]")
{
    const MapTableScope restore;
    const OrderedJson baseline = ReadClassicBaseline();
    const auto text = Data::ReadTextFile(std::filesystem::path(MU_TEST_DATA_DIR) / "Maps/Maps.json");
    REQUIRE(text.has_value());
    std::vector<ItemDataIssue> issues;
    const std::vector<Data::Maps::MapEntry> maps = ReadMaps(*text, issues);
    REQUIRE_FALSE(Data::Items::HasFatal(issues));
    CHECK(issues.empty());
    CHECK(maps.size() == baseline["maps"].size());
    Data::Maps::g_MapTable.Build(maps);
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
    REQUIRE(baseline["folders"].size() == 256);
    for (int map = 0; map < 256; ++map)
    {
        CAPTURE(map);
        CHECK(gMapManager.GetFilesFolder(map) == baseline["folders"][map].get<int>());
    }
    for (const int unnamed : {43, 44, 54, 55, 59, 60, 61, 73, 74, 75, 76, 77, 78, 82, 255})
    {
        CAPTURE(unnamed);
        CHECK(gMapManager.FindMapName(unnamed) == nullptr);
        CHECK(std::wstring(gMapManager.GetMapName(unnamed)) == I18N::Game::UnknownMap);
    }
    CHECK(gMapManager.FindMapName(-1) == nullptr);
}

TEST_CASE("A map's files folder comes from the table, else the map number + 1 [data][maps]")
{
    const MapTableScope restore;
    std::vector<ItemDataIssue> issues;
    Data::Maps::g_MapTable.Build(ReadMaps(OneMap({{"filesFolder", 42}}), issues));
    REQUIRE(issues.empty());
    CHECK(gMapManager.GetFilesFolder(200) == 42);
    CHECK(gMapManager.GetFilesFolder(201) == 202);
    CHECK(std::wstring(gMapManager.GetMapName(200)) == L"Test");
}

TEST_CASE("A map entry with a wrong number, name or folder is a fatal problem [data][maps]")
{
    for (const OrderedJson& fields :
         {OrderedJson{{"filesFolder", -1}}, OrderedJson{{"filesFolder", 0}}, OrderedJson{{"filesFolder", 256}},
          OrderedJson{{"filesFolder", 1.5}}, OrderedJson{{"filesFolder", "42"}}, OrderedJson{{"filesFolder", nullptr}},
          OrderedJson{{"map", -1}}, OrderedJson{{"map", 256}}, OrderedJson{{"map", "1"}},
          OrderedJson{{"name", {{"de", "Nur deutsch"}}}}, OrderedJson{{"name", 7}}})
    {
        CAPTURE(fields.dump());
        std::vector<ItemDataIssue> issues;
        CHECK(ReadMaps(OneMap(fields), issues).empty());
        CHECK(Data::Items::HasFatal(issues));
    }
}

TEST_CASE("A map named twice is a fatal problem, an unknown field a warning [data][maps]")
{
    std::vector<ItemDataIssue> issues;
    ReadMaps(R"({"formatVersion":1,"maps":[{"map":1,"name":{"en":"A"}},{"map":1,"name":{"en":"B"}}]})", issues);
    CHECK(Data::Items::HasFatal(issues));

    issues.clear();
    CHECK(ReadMaps(OneMap({{"colour", "red"}}), issues).size() == 1);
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
    const std::vector<Data::Maps::MapEntry> maps = ReadMaps(OneMap({{"filesFolder", 250}}), issues);
    REQUIRE(issues.empty());
    Data::Maps::CheckFilesFolders(maps, "Maps.json", issues);
    REQUIRE(issues.size() == 1);
    CHECK(issues[0].severity == Data::Items::ItemDataIssueSeverity::Warning);
    CHECK(issues[0].field == "map 200 filesFolder");
}
#endif
