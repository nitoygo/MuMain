#pragma once

#include "Data/GameData/Common/DataJson.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace Data
{
// The mount folder that saves of the game's content go to (GameConfig [Content] SaveTo): a fork or a mod names its
// own, such as "Override", so its changes stay apart from the game's files; empty, the default, saves into the
// game's own files.
void SetSaveLayer(std::string folder);
const std::string& SaveLayer();

// How a format lays out its file's text from the file's JSON, as its writer does: for a save that writes part of a
// table.
using LayOutJson = std::function<std::string(const Json::OrderedJson&)>;

// Where a save of a content file goes and what it puts there.
struct ContentSave
{
    // The file on disk.
    std::filesystem::path file;
    // What it holds now; nullopt when there is none.
    std::optional<std::string> current;
    // What the save writes; nullopt when the file goes, as it would hold nothing the copies under it lack.
    std::optional<std::string> text;
};

// The save of `text` as the content file `path`. It goes to the save layer's copy, which holds only what the copies
// under it (Content::Layers) lack:
// - a table (TableFile.h) keeps the entries that are new or differ from the entries under it, laid out by `layOut`;
// - any other file is written whole, unless the copy under it has the same text.
// With no copy under it, the text is written whole. An absolute path, or one outside the content, is that file.
// nullopt, with the reason in `problem`, when the save layer is not mounted over `path`, when a copy over the save
// layer would hide what is saved, when the text leaves out an entry a copy under it has (a copy over another adds
// and replaces entries, it can't take one away), or when part of a table is to be written and there is no `layOut`.
std::optional<ContentSave> PlanContentSave(const std::filesystem::path& path, std::string text,
                                           const LayOutJson* layOut, std::string& problem);
} // namespace Data
