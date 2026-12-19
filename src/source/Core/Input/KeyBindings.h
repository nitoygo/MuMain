#pragma once

#include "Core/Input/KeyBindingTable.h"

#include <string>
#include <string_view>
#include <vector>

// The player's keys: the actions of Data/Input/KeyActions.json with the defaults there, and the [KeyBindings] section
// of config.ini for what the player changed. Only changed actions are written there, one line each:
//
//   [KeyBindings]
//   MuHelperToggle=K
//   Inventory=I,V
//   ShopRepairAll=Ctrl+L
//
// The key is the action's id (Core::Input::KeyActionIds()), the value its chords by name (FormatKeys()); an empty
// value leaves the action without a key. A line with an unknown action or key is ignored: that action keeps its
// default.
//
// Reading the keyboard: an action counts only while its context is on (SetContextQuery()). Of the actions whose
// chord matches what is pressed, the one of the highest context wins, and within a context the chord with the most
// modifiers: Shift+1 runs a pet command, not skill slot 1. A chord without modifiers still counts with other
// modifiers held, so a hotkey works while Ctrl force-attacks.
namespace Core::Input
{

// Takes the actions once they are read (Data::InputData::LoadKeyActions()), each with its default keys.
void SetKeyActionCatalog(KeyActionCatalog catalog);
// Reads the player's keys from config.ini (after SetKeyActionCatalog()); an old [Render] WasdMovement=1 becomes the
// walking actions on W, S, A and D (TakeMovedByWalkingKeys()).
void LoadPlayerKeyBindings();
[[nodiscard]] bool HasKeyActionCatalog();

// Whether a context of Data/Input/KeyActions.json is on now; a context without a query is always on.
using ContextQuery = bool (*)();
void SetContextQuery(std::string_view context, ContextQuery query);

// The player's table; only after SetKeyActionCatalog().
const KeyBindingTable& KeyBindings();

// Changes one action's chord in a column (0 Primary, 1 Secondary; a chord that is not set clears it) and writes it
// and the actions that lost the chord to config.ini at once (a default removes its line). Returns those actions.
std::vector<KeyAction> BindKey(KeyAction action, int column, const KeyChord& chord);
void ResetKeyBinding(KeyAction action);
void ResetAllKeyBindings();

// The actions the WASD-movement setting gave its keys to the walking actions took them from, once: the game says so
// in the chat the first time it enters the world after reading an old config.ini. Empty after the first call.
std::vector<KeyAction> TakeMovedByWalkingKeys();

// The key as the Keys tab shows it: what it prints on the player's keyboard for a letter or punctuation key once the
// platform knows the layout (on the web, after the key was pressed once; else the US symbol), the name for the others
// ("F1", "Home").
std::wstring KeyLabel(int virtualKey);
// "Ctrl+F" with KeyLabel()'s key.
std::wstring ChordLabel(const KeyChord& chord);

// The modifiers held now, as KeyModifier bits.
std::uint8_t HeldModifiers();

// While the Keys tab waits for a key, no action counts: the key pressed is the new key, not a command.
void SetActionsSuspended(bool suspended);

// Whether a chord of the action went down this frame (as IsPress() reads keys) and the action wins it.
bool IsActionPressed(KeyAction action);
// Whether a chord of the action is held now and the action wins it.
bool IsActionDown(KeyAction action);

} // namespace Core::Input
