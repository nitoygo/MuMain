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

// A files folder without its Data/World<n> in the client folder is a warning. Data Checks only: a web client gets a
// map's folder with the map's files, after the start.
void CheckFilesFolders(std::span<const MapEntry> maps, const std::string& source,
                       std::vector<Items::ItemDataIssue>& issues);

// Reads the file.
std::vector<Items::ItemDataIssue> ReadMapsFile(std::vector<MapEntry>& maps);

// At start: the file into g_MapTable, its problems logged. False, with `errorMessage` describing them, on fatal ones.
bool LoadMapTable(std::string& errorMessage);
} // namespace Data::Maps
