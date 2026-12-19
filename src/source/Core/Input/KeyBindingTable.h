#pragma once

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Which keys do what: the game's shortcuts as a table of actions and the keys bound to them, so a
// player can choose their own keys (Options > Keys) instead of the fixed letters. Keys are
// virtual-key codes, as IsPress() takes them. This part is pure data, without the game or the
// config file: Core/Input/KeyBindings.h holds the player's table and saves it.
namespace Core::Input
{

enum class KeyAction : int
{
    Inventory,
    Character,
    Quest,
    Party,
    Guild,
    MasterSkillTree,
    WindowMenu,
    CommandWindow,
    Friends,
    Help,
    ChatCommands,
    MoveMap,
    MiniMap,
    GensRanking,
    MuHelperToggle,
    MuHelperWindow,
    ItemHotKey1,
    ItemHotKey2,
    ItemHotKey3,
    ItemHotKey4,
    Count
};

inline constexpr int KeyActionCount = static_cast<int>(KeyAction::Count);

// An action takes up to this many keys (the inventory opens with I and V). 0 marks no key.
inline constexpr int MaxKeysPerAction = 2;
using ActionKeys = std::array<int, MaxKeysPerAction>;

struct KeyActionInfo
{
    KeyAction action;
    // The action's key in config.ini's [KeyBindings] section.
    std::wstring_view id;
    ActionKeys defaults;
};

// Every action, in the order the Keys tab lists them.
std::span<const KeyActionInfo> KeyActionInfos();
const KeyActionInfo& InfoOf(KeyAction action);

// The keys a player can bind, in the order a key capture tries them: letters, F1 to F12, then Tab,
// Space, Insert, Delete, Home, End, Page Up, Page Down, the arrows and the punctuation keys
// (- = [ ] \ ; ' ` , . / and the two extra keys of ISO and Brazilian keyboards). Escape and Enter stay out
// (they close windows and open the chat), the digits too (the skill hotkeys), and so do keys the
// input layer cannot read.
std::span<const int> BindableKeys();
bool IsBindableKey(int virtualKey);

// The key's name as config.ini writes it ("I", "F1", "Home", "PageUp", "Semicolon"),
// empty for a key that cannot be bound.
std::wstring_view KeyName(int virtualKey);
// What a letter or punctuation key prints on a US keyboard ("A", ";"); empty for the others.
std::wstring_view KeySymbol(int virtualKey);
// The key a name stands for, in any case; 0 for an unknown name.
int KeyFromName(std::wstring_view name);

// "I,V" for an action's keys; empty when it has none.
std::wstring FormatKeys(const ActionKeys& keys);
// The keys "I,V" or "Home" stand for. An empty value is no key at all; a value with an unknown
// key, a repeated key or more keys than an action takes gives nothing, so the default stays.
std::optional<ActionKeys> ParseKeys(std::wstring_view text);

class KeyBindingTable
{
public:
    KeyBindingTable();

    const ActionKeys& Keys(KeyAction action) const;
    bool Uses(KeyAction action, int virtualKey) const;
    bool IsDefault(KeyAction action) const;

    // The action takes this one key from now on; 0 leaves it without a key.
    void Set(KeyAction action, int virtualKey);
    void SetKeys(KeyAction action, const ActionKeys& keys);
    void Reset(KeyAction action);
    void ResetAll();

    // The other actions that share a key with this one.
    std::vector<KeyAction> Conflicts(KeyAction action) const;

private:
    std::array<ActionKeys, KeyActionCount> m_keys;
};

} // namespace Core::Input
