#include "stdafx.h"

#include "MapTableStorage.h"

#include "Core/Content/ContentStore.h"
#include "Core/Utilities/Log/MuLogger.h"
#include "Data/DataHandler/DataIssueReport.h"
#include "Data/DataHandler/TextFile.h"

namespace Data::Maps
{
std::filesystem::path GetMapsFile()
{
    return "Data/Maps/Maps.json";
}

void CheckFilesFolders(std::span<const MapEntry> maps, const std::string& source,
                       std::vector<Items::ItemDataIssue>& issues)
{
    for (const MapEntry& entry : maps)
    {
        const int folder = entry.filesFolder;
        const std::string world = "Data/World" + std::to_string(folder);
        if (folder != 0 && Content::List(world).empty())
        {
            issues.push_back({Items::ItemDataIssueSeverity::Warning, source, Items::ItemDataIssue::NoItem,
                              Items::ItemDataIssue::NoItem, "map " + std::to_string(entry.map) + " filesFolder",
                              world + " is not in the client folder: the map has no terrain"});
        }
    }
}

std::vector<Items::ItemDataIssue> ReadMapsFile(std::vector<MapEntry>& maps)
{
    const std::filesystem::path file = GetMapsFile();
    const std::string source = file.generic_string();
    std::vector<Items::ItemDataIssue> issues;
    const std::optional<std::string> text = ReadTextFile(file);
    if (!text)
    {
        issues.push_back({Items::ItemDataIssueSeverity::Fatal, source, Items::ItemDataIssue::NoItem,
                          Items::ItemDataIssue::NoItem, "", "could not be read"});
        return issues;
    }
    ReadMapsJson(*text, source, maps, issues);
    CheckFilesFolders(maps, source, issues);
    return issues;
}

bool LoadMapTable(std::string& errorMessage)
{
    std::vector<MapEntry> maps;
    const std::vector<Items::ItemDataIssue> issues = ReadMapsFile(maps);
    LogDataIssues("Maps", issues);
    if (Items::HasFatal(issues))
    {
        errorMessage = DescribeFatalIssues("maps", GetMapsFile(), issues);
        return false;
    }
    g_MapTable.Build(maps);
    MU_LOG_INFO(mu::log::Get("data"), "Loaded {} maps from {}", maps.size(), GetMapsFile().generic_string());
    return true;
}
} // namespace Data::Maps
