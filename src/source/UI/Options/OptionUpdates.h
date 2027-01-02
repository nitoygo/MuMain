#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "Core/Input/KeyBindingTable.h"

// Game options kept by the options window.
namespace UI::Options
{
// Options the server saved for this character.
void ApplySaved(bool autoAttack, bool whisperSound, bool slideHelp);
// The chat box size and transparency the server saved for this character (the key configuration's chat box byte,
// see GameLogic/KeyConfiguration/ChatBoxConfiguration.h); a value the byte doesn't store stays as it is. True when
// both were restored.
bool ApplySavedChatBox(std::uint8_t chatBox);
// The options of the key configuration at the values a character starts with: auto attack on, whisper sound off,
// slide help on, and the chat box at its default size and transparency. The options window and the chat box live
// across character switches, so without this a character with no stored configuration (a new one) would keep and
// save the one before's.
void ResetForNewCharacter();
bool IsWhisperSoundOn();
// The login and character scenes skip the window manager's frame, so while the option window is shown they run its
// frame themselves: its input and update, then its drawing.
void UpdateWindowOutsideGame();
void RenderWindowOutsideGame();
// The action's name as the Controls tab shows it, in the current language; an extra file's action shows its registered
// text (RegisterKeyLabel()), else its id.
std::wstring KeyActionLabel(Core::Input::ActionId action);
// The text an action or a category of an extra file (Data/Input/KeyActions.<name>.json) shows, by its id or name: a
// text of I18N, so it follows the language. Registered by the code that has the action's feature.
void RegisterKeyLabel(std::string_view name, const wchar_t* const* text);
// Says once in the chat which actions lost a key while the player's keys were read: to an old WASD movement setting,
// or to a key the player gave another action (Core::Input::TakeKeysMovedAtLoad()); nothing when none did.
void ReportKeysMovedAtLoad();
}
