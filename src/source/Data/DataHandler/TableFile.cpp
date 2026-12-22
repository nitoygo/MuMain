#include "stdafx.h"

#include "TableFile.h"

#include "Core/Content/ContentStore.h"
#include "Data/GameData/Common/DataJson.h"

#include <cctype>
#include <map>
#include <ranges>

namespace Data
{
namespace
{
using Data::Json::OrderedJson;

constexpr std::string_view Utf8ByteOrderMark = "\xEF\xBB\xBF";

std::optional<std::string> WithoutByteOrderMark(std::optional<std::string> text)
{
    if (text && text->starts_with(Utf8ByteOrderMark))
    {
        text->erase(0, Utf8ByteOrderMark.size());
    }
    return text;
}

std::optional<Content::Path> AsContent(const std::filesystem::path& path)
{
    if (!path.is_relative())
    {
        return std::nullopt;
    }
    return Content::Path::From(reinterpret_cast<const char*>(path.generic_u8string().c_str()));
}

// Whether `name` matches `pattern`, in any case; '*' stands for any run of characters other than '/'.
bool Matches(std::string_view pattern, std::string_view name)
{
    const auto same = [](char left, char right)
    { return std::tolower(static_cast<unsigned char>(left)) == std::tolower(static_cast<unsigned char>(right)); };
    std::size_t p = 0;
    std::size_t n = 0;
    std::size_t star = std::string_view::npos;
    std::size_t resume = 0;
    while (n < name.size())
    {
        if (p < pattern.size() && pattern[p] == '*')
        {
            star = p++;
            resume = n;
        }
        else if (p < pattern.size() && same(pattern[p], name[n]))
        {
            ++p;
            ++n;
        }
        else if (star != std::string_view::npos && name[resume] != '/')
        {
            p = star + 1;
            n = ++resume;
        }
        else
        {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*')
    {
        ++p;
    }
    return p == pattern.size();
}

// The copy parsed, or nullopt with the reason in `problems`.
std::optional<OrderedJson> ParseCopy(const Content::Path& path, std::string_view text, const TableLayout& layout,
                                     std::vector<std::string>& problems)
{
    OrderedJson json = OrderedJson::parse(text, nullptr, false);
    if (json.is_discarded() || !json.is_object())
    {
        problems.push_back(path.str() + ": not a JSON object, left out");
        return std::nullopt;
    }
    if (!json.contains(layout.entries) || !json[layout.entries].is_array())
    {
        problems.push_back(path.str() + ": no \"" + layout.entries + "\" array, left out");
        return std::nullopt;
    }
    return json;
}

// Adds `upper` over `merged`, as ReadTableFile describes.
void MergeCopy(OrderedJson& merged, OrderedJson upper, const Content::Path& path, const TableLayout& layout,
               std::vector<std::string>& problems)
{
    if (upper.value("formatVersion", OrderedJson()) != merged.value("formatVersion", OrderedJson()))
    {
        problems.push_back(path.str() + ": another formatVersion than the table below it, left out");
        return;
    }

    OrderedJson& lower = merged[layout.entries];
    std::map<std::string, std::size_t> places;
    for (std::size_t index = 0; index < lower.size(); ++index)
    {
        if (lower[index].is_object() && lower[index].contains(layout.key))
        {
            places.emplace(lower[index][layout.key].dump(), index);
        }
    }
    for (OrderedJson& entry : upper[layout.entries])
    {
        if (!entry.is_object() || !entry.contains(layout.key))
        {
            problems.push_back(path.str() + ": an entry without \"" + layout.key + "\", left out");
            continue;
        }
        const std::string name = entry[layout.key].dump();
        if (const auto place = places.find(name); place != places.end())
        {
            lower[place->second] = std::move(entry);
        }
        else
        {
            places.emplace(name, lower.size());
            lower.push_back(std::move(entry));
        }
    }
    for (auto& [field, value] : upper.items())
    {
        if (field != layout.entries)
        {
            merged[field] = std::move(value);
        }
    }
}
} // namespace

std::optional<TableLayout> TableLayoutOf(std::string_view path)
{
    if (Matches(TablesFile, path))
    {
        return TableLayout{"tables", "files"};
    }
    std::vector<std::string> problems;
    const std::optional<std::string> text =
        ReadTableFile(std::filesystem::path(TablesFile), TableLayout{"tables", "files"}, problems);
    if (!text)
    {
        return std::nullopt;
    }
    const OrderedJson tables = OrderedJson::parse(*text, nullptr, false);
    if (tables.is_discarded() || !tables.contains("tables") || !tables["tables"].is_array())
    {
        return std::nullopt;
    }
    for (const OrderedJson& table : tables["tables"])
    {
        if (table.is_object() && table.value("files", "") != "" && Matches(table.value("files", ""), path))
        {
            return TableLayout{table.value("entries", ""), table.value("key", "")};
        }
    }
    return std::nullopt;
}

std::optional<OrderedJson> MergeTable(std::span<const Content::Path> copies, const TableLayout& layout,
                                      std::vector<std::string>& problems)
{
    // The bottom copy that reads and parses is the base; the ones above it merge over it in turn.
    std::optional<OrderedJson> merged;
    for (const Content::Path& copy : copies | std::views::reverse)
    {
        const std::optional<std::string> text = WithoutByteOrderMark(Content::ReadStored(copy));
        if (!text)
        {
            problems.push_back(copy.str() + ": cannot be read, left out");
            continue;
        }
        std::optional<OrderedJson> json = ParseCopy(copy, *text, layout, problems);
        if (!json)
        {
            continue;
        }
        if (!merged)
        {
            merged = std::move(json);
        }
        else
        {
            MergeCopy(*merged, std::move(*json), copy, layout, problems);
        }
    }
    return merged;
}

std::optional<std::string> ReadTableFile(const std::filesystem::path& path, const TableLayout& layout,
                                         std::vector<std::string>& problems)
{
    const std::optional<Content::Path> content = AsContent(path);
    if (!content)
    {
        return WithoutByteOrderMark(Content::ReadFile(path));
    }
    const std::vector<Content::Path> copies = Content::Stack(*content);
    if (copies.size() < 2)
    {
        return WithoutByteOrderMark(Content::ReadAll(*content));
    }

    const std::optional<OrderedJson> merged = MergeTable(copies, layout, problems);
    if (!merged)
    {
        // The table's own reader tells what is wrong with the copy read first.
        return WithoutByteOrderMark(Content::ReadAll(*content));
    }
    return merged->dump(2);
}
} // namespace Data
