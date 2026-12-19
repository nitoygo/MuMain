#include "stdafx.h"

#include "KeyActionsStorage.h"

#include "Core/Input/KeyBindings.h"
#include "Data/DataHandler/DataIssueReport.h"
#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/InputData/KeyActionsJson.h"

namespace Data::InputData
{
bool LoadKeyActions(std::string& errorMessage)
{
    const std::filesystem::path file = KeyActionsFile;
    const std::string source = file.generic_string();
    std::vector<Items::ItemDataIssue> issues;
    Core::Input::KeyActionCatalog catalog;
    if (const std::optional<std::string> text = ReadTextFile(file))
    {
        ReadKeyActionsJson(*text, source, catalog, issues);
    }
    else
    {
        issues.push_back({Items::ItemDataIssueSeverity::Fatal, source, Items::ItemDataIssue::NoItem,
                          Items::ItemDataIssue::NoItem, "", "could not be read"});
    }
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
