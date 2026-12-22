#pragma once

#include "Core/Content/ContentPath.h"
#include "Data/GameData/Common/DataJson.h"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Data
{
// How a data table keeps its entries: the top-level array that holds them and the field that tells them apart, such as
// {"items", "number"} for an item group file.
struct TableLayout
{
    std::string entries;
    std::string key;
};

// Data/Tables.json: which content files are tables whose mounts' copies merge by key, each with its layout.
inline constexpr std::string_view TablesFile = "Data/Tables.json";

// The layout Data/Tables.json gives the content file at `path` (a pattern's '*' stands for any part of one name), in
// any case; nullopt for a file that is no table. Tables.json is a table itself, of "tables" by "files".
std::optional<TableLayout> TableLayoutOf(std::string_view path);

// A data table as the game reads it. Each mount over the content can hold its own copy of the table
// (Content::Stack): the copies are merged from the content's own up to the mount read first.
// - An entry replaces the entry below it with the same key, whole, and keeps its place; an entry with a new key is
//   added after the others.
// - Any other top-level field takes the value of the highest copy that has it.
// - A copy that does not parse, has no entries array, or another formatVersion than the bottom copy is left out,
//   with a line in `problems`; so is an entry without a key.
// So a mod or fork's copy holds only the entries it adds or changes. One copy is returned as it is, unparsed. An
// absolute path is one file on disk. When no copy parses, the copy read first is returned as it is, for the table's own
// reader to say what is wrong; nullopt when none can be read. Without a byte order mark, as ReadTextFile.
std::optional<std::string> ReadTableFile(const std::filesystem::path& path, const TableLayout& layout,
                                         std::vector<std::string>& problems);

// The copies (content paths as Content::Stack gives them, the one read first first) merged as ReadTableFile merges
// them; nullopt when none parses.
std::optional<Json::OrderedJson> MergeTable(std::span<const Content::Path> copies, const TableLayout& layout,
                                            std::vector<std::string>& problems);
} // namespace Data
