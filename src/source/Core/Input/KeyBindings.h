#pragma once

#include "Core/Input/KeyBindingTable.h"

// The player's keys: the [KeyBindings] section of config.ini, read the first time a key is asked
// for. Only the actions the player changed are written there, one line each:
//
//   [KeyBindings]
//   MuHelperToggle=K
//   Inventory=I,V
//
// The key is the action's id (Core::Input::KeyActionInfos()), the value its keys by name
// (Core::Input::KeyName()); an empty value leaves the action without a key. A line with an unknown
// action or key is ignored: that action keeps its default.
namespace Core::Input
{

const KeyBindingTable& KeyBindings();

// Changes one action and writes it to config.ini at once (a default removes its line).
void BindKey(KeyAction action, int virtualKey);
void ResetKeyBinding(KeyAction action);
void ResetAllKeyBindings();

// The key as the Keys tab shows it: what it prints on the player's keyboard for a letter or
// punctuation key once the platform knows the layout (on the web, after the key was pressed once;
// else the US symbol), the name for the others ("F1", "Home").
std::wstring KeyLabel(int virtualKey);

// Whether a key of the action went down this frame, as IsPress() reads keys.
bool IsActionPressed(KeyAction action);

} // namespace Core::Input
