#include "stdafx.h"

#include "KeyActionsJson.h"

#include "Data/GameData/ItemData/ItemJsonCommon.h"

#include <algorithm>

namespace Data::InputData
{
namespace
{
using Core::Input::KeyActionCatalog;
using Core::Input::KeyActionInfo;
using Core::Input::KeyKind;
using Items::ItemDataIssue;
using Items::ItemDataIssueSeverity;
using Items::Json::OrderedJson;

constexpr const char* ContextsKey = "contexts";
constexpr const char* CategoriesKey = "categories";
constexpr const char* ActionsKey = "actions";
constexpr const char* IdKey = "id";
constexpr const char* CategoryKey = "category";
constexpr const char* ContextKey = "context";
constexpr const char* KindKey = "kind";
constexpr const char* KeysKey = "keys";
// The Controller column's default: one gamepad button ("PadA"), with the right trigger held ("PadRT+PadX").
constexpr const char* PadKey = "pad";
constexpr const char* FeatureKey = "feature";

void AddFatal(std::vector<ItemDataIssue>& issues, const std::string& source, const std::string& field,
              const std::string& message)
{
    Items::Json::AddFileIssue(issues, source, ItemDataIssue::NoItem, field, message);
}

// A list of distinct, non-empty names.
bool ReadNames(const OrderedJson& root, const char* key, const std::string& source, std::vector<std::string>& names,
               std::vector<ItemDataIssue>& issues)
{
    const auto found = root.find(key);
    if (found == root.end() || !found->is_array() || found->empty())
    {
        AddFatal(issues, source, key, "must be a list of names");
        return false;
    }
    for (const OrderedJson& name : *found)
    {
        if (!name.is_string() || name.get<std::string>().empty() ||
            std::find(names.begin(), names.end(), name.get<std::string>()) != names.end())
        {
            AddFatal(issues, source, key, "must hold distinct, non-empty names");
            return false;
        }
        names.push_back(name.get<std::string>());
    }
    return true;
}

std::optional<KeyKind> KindFromName(std::string_view name)
{
    if (name == "press")
        return KeyKind::Press;
    if (name == "hold")
        return KeyKind::Hold;
    if (name == "modifier")
        return KeyKind::Modifier;
    return std::nullopt;
}

std::wstring Widened(const std::string& text)
{
    // Key names are ASCII.
    return std::wstring(text.begin(), text.end());
}

bool ReadAction(const OrderedJson& json, const std::string& field, const std::string& source,
                const KeyActionCatalog& catalog, KeyActionInfo& info, std::vector<ItemDataIssue>& issues)
{
    if (!json.is_object())
    {
        AddFatal(issues, source, field, "must be an object");
        return false;
    }
    Items::Json::WarnAboutUnknownKeys(
        json, {IdKey, CategoryKey, ContextKey, KindKey, KeysKey, PadKey, FeatureKey}, field + ".",
        [&](const std::string& warningField, const std::string& message)
        {
            issues.push_back({ItemDataIssueSeverity::Warning, source, ItemDataIssue::NoItem, ItemDataIssue::NoItem,
                              warningField, message});
        });

    const auto text = [&](const char* key) -> std::optional<std::string>
    {
        const auto found = json.find(key);
        if (found == json.end() || !found->is_string())
            return std::nullopt;
        return found->get<std::string>();
    };

    const std::optional<std::string> id = text(IdKey);
    if (!id || id->empty())
    {
        AddFatal(issues, source, field + "." + IdKey, "must be the action's name");
        return false;
    }
    info.id = *id;

    bool valid = true;
    if (const std::optional<std::string> category = text(CategoryKey))
        info.category = *category;
    else
    {
        AddFatal(issues, source, field + "." + CategoryKey, "must be one of the categories");
        valid = false;
    }

    const std::optional<std::string> context = text(ContextKey);
    info.context = context ? catalog.ContextIndex(*context) : -1;
    if (info.context < 0)
    {
        AddFatal(issues, source, field + "." + ContextKey, "must be one of the contexts");
        valid = false;
    }

    if (json.contains(KindKey))
    {
        const std::optional<std::string> kindName = text(KindKey);
        const std::optional<KeyKind> kind = kindName ? KindFromName(*kindName) : std::nullopt;
        if (kind)
            info.kind = *kind;
        else
        {
            AddFatal(issues, source, field + "." + KindKey, "must be press, hold or modifier");
            valid = false;
        }
    }

    if (json.contains(FeatureKey))
    {
        const std::optional<std::string> feature = text(FeatureKey);
        if (feature && !feature->empty())
            info.feature = *feature;
        else
        {
            AddFatal(issues, source, field + "." + FeatureKey, "must be the name of a feature");
            valid = false;
        }
    }

    const auto keys = json.find(KeysKey);
    if (keys != json.end())
    {
        if (!keys->is_array() || keys->size() > static_cast<std::size_t>(Core::Input::KeyboardColumns))
        {
            AddFatal(issues, source, field + "." + KeysKey,
                     "must be a list of at most " + std::to_string(Core::Input::KeyboardColumns) + " keys");
            return false;
        }
        std::size_t column = 0;
        for (const OrderedJson& key : *keys)
        {
            const std::optional<Core::Input::KeyChord> chord =
                key.is_string() ? Core::Input::ParseChord(Widened(key.get<std::string>())) : std::nullopt;
            if (!chord)
            {
                AddFatal(issues, source, field + "." + KeysKey, "has a key the game cannot read");
                valid = false;
                continue;
            }
            info.defaults[column++] = *chord;
        }
    }

    if (const std::optional<std::string> pad = text(PadKey))
    {
        const std::optional<Core::Input::KeyChord> chord = Core::Input::ParseChord(Widened(*pad));
        if (!chord || !Core::Input::FitsColumn(Core::Input::PadColumn, *chord))
        {
            AddFatal(issues, source, field + "." + PadKey, "must be a gamepad button");
            valid = false;
        }
        else
            info.defaults[Core::Input::PadColumn] = *chord;
    }
    else if (json.contains(PadKey))
    {
        AddFatal(issues, source, field + "." + PadKey, "must be a gamepad button");
        valid = false;
    }
    return valid;
}
} // namespace

namespace
{
// One file into `read`: the main file sets the contexts and categories, an extra file adds categories; both add
// actions. False on a fatal problem.
bool ReadFile(std::string_view text, const std::string& source, bool extra, KeyActionCatalog& read,
              std::vector<ItemDataIssue>& issues)
{
    OrderedJson root;
    if (!Items::Json::ReadFileVersion(text, source, KeyActionsFormatVersion, root, issues))
        return false;

    Items::Json::KeySet known{Items::Json::Keys::FormatVersion, CategoriesKey, ActionsKey};
    if (!extra)
        known.insert(ContextsKey);
    Items::Json::WarnAboutUnknownKeys(root, known, "",
                                      [&](const std::string& field, const std::string& message)
                                      {
                                          issues.push_back({ItemDataIssueSeverity::Warning, source,
                                                            ItemDataIssue::NoItem, ItemDataIssue::NoItem, field,
                                                            message});
                                      });

    bool valid = true;
    if (!extra)
        valid = ReadNames(root, ContextsKey, source, read.contexts, issues);
    if (!extra || root.contains(CategoriesKey))
    {
        std::vector<std::string> categories;
        if (ReadNames(root, CategoriesKey, source, categories, issues))
        {
            for (std::string& category : categories)
            {
                if (std::find(read.categories.begin(), read.categories.end(), category) == read.categories.end())
                    read.categories.push_back(std::move(category));
            }
        }
        else
            valid = false;
    }
    if (!valid)
        return false;

    const auto actions = root.find(ActionsKey);
    if (actions == root.end() || !actions->is_array())
    {
        AddFatal(issues, source, ActionsKey, "must be a list of actions");
        return false;
    }
    for (std::size_t i = 0; i < actions->size(); ++i)
    {
        KeyActionInfo info;
        const std::string field = std::string(ActionsKey) + "[" + std::to_string(i) + "]";
        if (ReadAction((*actions)[i], field, source, read, info, issues))
            read.actions.push_back(std::move(info));
        else
            valid = false;
    }
    return valid;
}
} // namespace

void ReadKeyActionsJson(std::span<const KeyActionsText> files, KeyActionCatalog& catalog,
                        std::vector<ItemDataIssue>& issues)
{
    if (files.empty())
        return;
    KeyActionCatalog read;
    bool valid = true;
    for (std::size_t i = 0; i < files.size(); ++i)
        valid = ReadFile(files[i].text, files[i].source, i > 0, read, issues) && valid;
    if (!valid)
        return;

    for (const std::string& problem : Core::Input::CheckCatalog(read))
        AddFatal(issues, files.front().source, ActionsKey, problem);
    if (!Items::HasFatal(issues))
        catalog = std::move(read);
}

void ReadKeyActionsJson(std::string_view text, const std::string& source, KeyActionCatalog& catalog,
                        std::vector<ItemDataIssue>& issues)
{
    const KeyActionsText file{source, std::string(text)};
    ReadKeyActionsJson(std::span<const KeyActionsText>(&file, 1), catalog, issues);
}
} // namespace Data::InputData
