#include "stdafx.h"

#include "ContentSave.h"

#include "Core/Content/ContentStore.h"
#include "Data/DataHandler/TableFile.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <span>
#include <vector>

namespace Data
{
namespace
{
using Json::OrderedJson;

constexpr std::string_view Utf8ByteOrderMark = "\xEF\xBB\xBF";

std::string& SaveLayerFolder()
{
    static std::string folder;
    return folder;
}

bool SameFolder(std::string_view left, std::string_view right)
{
    return std::ranges::equal(
        left, right, [](char a, char b)
        { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); });
}

std::filesystem::path OnDisk(const Content::Path& path)
{
    return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(path.str().data()), path.str().size()));
}

std::string LayerName(std::string_view folder)
{
    return folder.empty() ? std::string("the game's own files") : "\"" + std::string(folder) + "\"";
}

// The part of the table `own` that the save layer's copy holds over the merged copies `below`: its entries that are
// new or differ. Empty when the copy would hold nothing they lack. nullopt with `problem` when it can't be saved so.
std::optional<OrderedJson> TablePart(OrderedJson own, const OrderedJson& below, const TableLayout& layout,
                                     const std::string& name, std::string& problem)
{
    if (!own.is_object() || !own.contains(layout.entries) || !own[layout.entries].is_array())
    {
        problem = name + ": the text saved has no \"" + layout.entries + "\" array";
        return std::nullopt;
    }

    std::map<std::string, const OrderedJson*> under;
    for (const OrderedJson& entry : below[layout.entries])
    {
        if (entry.is_object() && entry.contains(layout.key))
        {
            under.emplace(entry[layout.key].dump(), &entry);
        }
    }

    OrderedJson entries = OrderedJson::array();
    std::set<std::string> saved;
    for (OrderedJson& entry : own[layout.entries])
    {
        if (!entry.is_object() || !entry.contains(layout.key))
        {
            problem = name + ": an entry saved has no \"" + layout.key + "\"";
            return std::nullopt;
        }
        const std::string key = entry[layout.key].dump();
        saved.insert(key);
        if (const auto found = under.find(key); found == under.end() || *found->second != entry)
        {
            entries.push_back(std::move(entry));
        }
    }
    for (const auto& [key, entry] : under)
    {
        if (!saved.contains(key))
        {
            problem = name + ": entry " + layout.key + " " + key +
                      " is left out, and a copy over another can't take an entry away";
            return std::nullopt;
        }
    }

    bool fieldsDiffer = false;
    for (const auto& [field, value] : own.items())
    {
        fieldsDiffer = fieldsDiffer || (field != layout.entries && (!below.contains(field) || below[field] != value));
    }
    if (entries.empty() && !fieldsDiffer)
    {
        return OrderedJson();
    }
    own[layout.entries] = std::move(entries);
    return own;
}
} // namespace

void SetSaveLayer(std::string folder)
{
    SaveLayerFolder() = std::move(folder);
}

const std::string& SaveLayer()
{
    return SaveLayerFolder();
}

std::optional<ContentSave> PlanContentSave(const std::filesystem::path& path, std::string text,
                                           const LayOutJson* layOut, std::string& problem)
{
    const std::u8string written = path.generic_u8string();
    const std::string_view name(reinterpret_cast<const char*>(written.data()), written.size());
    const std::optional<Content::Path> content =
        path.is_relative() ? Content::Path::From(name) : std::optional<Content::Path>();
    if (!content)
    {
        return ContentSave{path, Content::ReadFile(path), std::move(text)};
    }

    const std::vector<Content::Layer> layers = Content::Layers(*content);
    const auto target =
        std::ranges::find_if(layers, [](const Content::Layer& layer) { return SameFolder(layer.folder, SaveLayer()); });
    if (target == layers.end())
    {
        problem = content->str() + ": the save layer " + LayerName(SaveLayer()) +
                  " is not a mount over it ([Content] SaveTo and Mounts)";
        return std::nullopt;
    }
    for (auto layer = layers.begin(); layer != target; ++layer)
    {
        if (layer->stored)
        {
            problem = content->str() + ": " + layer->stored->str() + " lies over the save layer " +
                      LayerName(SaveLayer()) + " and would hide the save; save to " + LayerName(layer->folder) +
                      " ([Content] SaveTo)";
            return std::nullopt;
        }
    }

    const Content::Path& place = target->stored ? *target->stored : target->place;
    ContentSave save{OnDisk(place), target->stored ? Content::ReadStored(place) : std::nullopt, std::move(text)};
    std::vector<Content::Path> below;
    for (auto layer = target + 1; layer != layers.end(); ++layer)
    {
        if (layer->stored)
        {
            below.push_back(*layer->stored);
        }
    }
    if (below.empty())
    {
        return save;
    }

    const std::optional<TableLayout> layout = TableLayoutOf(content->str());
    if (!layout)
    {
        std::optional<std::string> under = Content::ReadStored(below.front());
        if (under && under->starts_with(Utf8ByteOrderMark))
        {
            under->erase(0, Utf8ByteOrderMark.size());
        }
        if (under == save.text)
        {
            save.text.reset();
        }
        return save;
    }

    std::vector<std::string> problems;
    const std::optional<OrderedJson> under = MergeTable(below, *layout, problems);
    if (!under)
    {
        // Nothing under it reads as a table: the copy holds the whole of it.
        return save;
    }
    const OrderedJson own = OrderedJson::parse(*save.text, nullptr, false);
    std::optional<OrderedJson> part = TablePart(own, *under, *layout, content->str(), problem);
    if (!part)
    {
        return std::nullopt;
    }
    if (part->is_null())
    {
        save.text.reset();
        return save;
    }
    if (layOut == nullptr || !*layOut)
    {
        problem = content->str() + ": part of the table is saved over " + below.front().str() +
                  ", and its writer gives no layout for a part";
        return std::nullopt;
    }
    save.text = (*layOut)(*part);
    return save;
}
} // namespace Data
