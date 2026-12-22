#include "stdafx.h"

#include "EffectSystemStorage.h"

#include "Core/Content/ContentStore.h"

#include <string>

namespace Data::Effects
{
namespace
{
constexpr std::string_view JsonExtension = ".json";

void ReadFolder(const std::string& folder, std::vector<Systems::SystemSource>& sources,
                std::vector<Items::ItemDataIssue>& issues)
{
    for (const Content::Entry& entry : Content::List(folder))
    {
        const std::string path = folder + "/" + entry.name;
        if (entry.folder)
        {
            ReadFolder(path, sources, issues);
            continue;
        }
        if (!entry.name.ends_with(JsonExtension))
        {
            continue;
        }
        std::string error = "not a content path";
        const std::optional<Content::Path> content = Content::Path::From(path);
        std::optional<std::string> text = content ? Content::ReadAll(*content, &error) : std::nullopt;
        if (!text)
        {
            issues.push_back({Items::ItemDataIssueSeverity::Fatal, path, Items::ItemDataIssue::NoItem,
                              Items::ItemDataIssue::NoItem, "", "could not be read: " + error});
            continue;
        }
        sources.push_back({entry.name.substr(0, entry.name.size() - JsonExtension.size()), path, std::move(*text)});
    }
}
} // namespace

std::vector<Systems::SystemSource> ReadEffectSystemFiles(std::string_view folder,
                                                         std::vector<Items::ItemDataIssue>& issues)
{
    std::vector<Systems::SystemSource> sources;
    ReadFolder(std::string(folder), sources, issues);
    return sources;
}
} // namespace Data::Effects
