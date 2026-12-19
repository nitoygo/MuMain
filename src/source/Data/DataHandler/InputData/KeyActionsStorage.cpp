#include "stdafx.h"

#include "KeyActionsStorage.h"

#include "Core/Input/KeyBindings.h"
#include "Data/DataHandler/DataIssueReport.h"
#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/InputData/KeyActionsJson.h"

#include <algorithm>
#include <filesystem>

namespace Data::InputData
{
bool LoadKeyActions(std::string& errorMessage)
{
    const std::filesystem::path file = KeyActionsFile;
    std::vector<Items::ItemDataIssue> issues;
    Core::Input::KeyActionCatalog catalog;
    std::vector<KeyActionsText> files;
    const auto add = [&](const std::filesystem::path& path)
    {
        const std::string source = path.generic_string();
        if (const std::optional<std::string> text = ReadTextFile(path))
            files.push_back({source, *text});
        else
            issues.push_back({Items::ItemDataIssueSeverity::Fatal, source, Items::ItemDataIssue::NoItem,
                              Items::ItemDataIssue::NoItem, "", "could not be read"});
    };
    add(file);

    // The extra files (KeyActions.<name>.json), in name order.
    std::vector<std::filesystem::path> extra;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(KeyActionsFolder, error))
    {
        const std::string name = entry.path().filename().string();
        if (entry.is_regular_file() && name.starts_with("KeyActions.") && name.ends_with(".json") &&
            name != file.filename().string())
            extra.push_back(entry.path());
    }
    std::sort(extra.begin(), extra.end());
    for (const std::filesystem::path& path : extra)
        add(path);

    if (!Items::HasFatal(issues))
        ReadKeyActionsJson(files, catalog, issues);
    LogDataIssues("KeyActions", issues);
    if (Items::HasFatal(issues))
    {
        errorMessage = DescribeFatalIssues("key actions", file, issues);
        return false;
    }
    Core::Input::SetKeyActionCatalog(std::move(catalog));
    Core::Input::LoadPlayerKeyBindings();
    return true;
}
} // namespace Data::InputData
