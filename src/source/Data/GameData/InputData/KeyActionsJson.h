#pragma once

#include "Core/Input/KeyBindingTable.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

// Data/Input/KeyActions.json: the player actions the Controls tab lists, with their category,
// context, kind and default keys.
//
//   { "formatVersion": 1,
//     "contexts": ["NpcShop", ..., "World"],         // highest priority first
//     "categories": ["Windows", ...],                // the table's sections, in order
//     "actions": [ { "id": "Inventory", "category": "Windows", "context": "World", "kind": "press",
//                    "keys": ["I", "V"] }, ... ] }   // the table's rows, in order
//
// "kind" is press (the default), hold or modifier; "keys" holds up to two chords as config.ini writes them
// ("Ctrl+F", "Shift"); "feature" names a feature the action needs, which the game's code says is on or off
// (Core::Input::SetFeatureQuery()).
//
// Extra files beside it, Data/Input/KeyActions.<name>.json, read in name order after it, add actions and categories
// (no contexts) for features the main file doesn't know: { "formatVersion": 1, "categories": [...], "actions": [...] }.
// An action whose id is no KeyAction is one of those; the code finds it by its id.
namespace Data::InputData
{
constexpr int KeyActionsFormatVersion = 1;

// The files, relative to the client folder.
constexpr const char* KeyActionsFolder = "Data/Input";
constexpr const char* KeyActionsFile = "Data/Input/KeyActions.json";

struct KeyActionsText
{
    std::string source;
    std::string text;
};

// Reads the main file, then the extra ones, into `catalog`, which stays as it was when an issue is fatal.
void ReadKeyActionsJson(std::span<const KeyActionsText> files, Core::Input::KeyActionCatalog& catalog,
                        std::vector<Items::ItemDataIssue>& issues);
// The main file alone.
void ReadKeyActionsJson(std::string_view text, const std::string& source, Core::Input::KeyActionCatalog& catalog,
                        std::vector<Items::ItemDataIssue>& issues);
} // namespace Data::InputData
