#include "stdafx.h"

#include "KeyActionsStorage.h"

#include "Core/Content/ContentStore.h"
#include "Core/Input/KeyBindings.h"
#include "Data/DataHandler/DataIssueReport.h"
#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/InputData/KeyActionsJson.h"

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

    // The extra files (KeyActions.<name>.json), in name order (List sorts).
    for (const Content::Entry& entry : Content::List(KeyActionsFolder))
    {
        if (!entry.folder && entry.name.starts_with("KeyActions.") && entry.name.ends_with(".json") &&
            entry.name != file.filename().string())
            add(std::filesystem::path(KeyActionsFolder) / entry.name);
    }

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
