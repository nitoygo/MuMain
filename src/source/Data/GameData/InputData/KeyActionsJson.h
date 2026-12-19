#pragma once

#include "Core/Input/KeyBindingTable.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <string>
#include <string_view>
#include <vector>

// Data/Input/KeyActions.json: the player actions the Keys tab lists, with their category,
// context, kind and default keys.
//
//   { "formatVersion": 1,
//     "contexts": ["NpcShop", ..., "World"],         // highest priority first
//     "categories": ["Windows", ...],                // the table's sections, in order
//     "actions": [ { "id": "Inventory", "category": "Windows", "context": "World", "kind": "press",
//                    "keys": ["I", "V"] }, ... ] }   // the table's rows, in order
//
// "kind" is press (the default), hold or modifier; "keys" holds up to two chords as config.ini writes them
// ("Ctrl+F", "Shift").
namespace Data::InputData
{
constexpr int KeyActionsFormatVersion = 1;

// The file, relative to the client folder.
constexpr const char* KeyActionsFile = "Data/Input/KeyActions.json";

// Reads the file's text into `catalog`, which stays as it was when an issue is fatal.
void ReadKeyActionsJson(std::string_view text, const std::string& source, Core::Input::KeyActionCatalog& catalog,
                        std::vector<Items::ItemDataIssue>& issues);
} // namespace Data::InputData
