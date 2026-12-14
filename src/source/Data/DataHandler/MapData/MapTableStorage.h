#pragma once

#include "Data/GameData/ItemData/ItemDataIssue.h"
#include "Data/GameData/MapData/MapTable.h"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Data::Maps
{
// Data/Maps/Maps.json, below the client folder.
std::filesystem::path GetMapsFile();

// A files folder without its Data/World<n> in the client folder is a warning.
void CheckFilesFolders(std::span<const MapEntry> maps, const std::string& source,
                       std::vector<Items::ItemDataIssue>& issues);

// Reads the file and checks its files folders.
std::vector<Items::ItemDataIssue> ReadMapsFile(std::vector<MapEntry>& maps);

// At start: the file into g_MapTable, its problems logged. False, with `errorMessage` describing them, on fatal ones.
bool LoadMapTable(std::string& errorMessage);
} // namespace Data::Maps
