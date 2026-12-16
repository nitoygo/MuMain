#pragma once

#include "doctest.h"

#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"
#include "Data/GameData/MapData/MapTable.h"

#include <filesystem>
#include <vector>

// Puts back what the map table held when it goes, for a test case that builds its own table.
class MapTableScope
{
public:
    MapTableScope() = default;
    ~MapTableScope()
    {
        Data::Maps::g_MapTable = m_previous;
    }

    MapTableScope(const MapTableScope&) = delete;
    MapTableScope& operator=(const MapTableScope&) = delete;

private:
    Data::Maps::MapTable m_previous = Data::Maps::g_MapTable;
};

// Puts the shipped Data/Maps/Maps.json (names, files folders) into the map table for one test case, and puts back what
// it held when it goes.
class ShippedMapTableScope
{
public:
    explicit ShippedMapTableScope(const std::filesystem::path& dataFolder)
    {
        const auto text = Data::ReadTextFile(dataFolder / "Maps" / "Maps.json");
        REQUIRE(text.has_value());
        std::vector<Data::Maps::MapEntry> maps;
        std::vector<Data::Items::ItemDataIssue> issues;
        Data::Maps::ReadMapsJson(*text, "Maps.json", maps, issues);
        REQUIRE_FALSE(Data::Items::HasFatal(issues));
        Data::Maps::g_MapTable.Build(maps);
    }

    ~ShippedMapTableScope()
    {
        Data::Maps::g_MapTable = m_previous;
    }

    ShippedMapTableScope(const ShippedMapTableScope&) = delete;
    ShippedMapTableScope& operator=(const ShippedMapTableScope&) = delete;

private:
    Data::Maps::MapTable m_previous = Data::Maps::g_MapTable;
};
