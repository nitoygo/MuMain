#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Which keys do what: the game's player actions and the keys bound to them, so a player can choose their own keys
// (Options > Controls). The actions' categories, contexts, kinds, features and default keys come from
// Data/Input/KeyActions.json and its extra files (KeyActionCatalog); the code knows each action by its KeyAction
// value, or by its id for an action only an extra file has. Keys are virtual-key codes, as IsPress()
// takes them. This part is pure data, without the game or the config file: Core/Input/KeyBindings.h holds the
// player's table, saves it and reads the keyboard.
namespace Core::Input
{

// The order matches KeyActionIds(); the file lists the same ids (a test checks both).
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
    InGameShop,
    MuHelperToggle,
    MuHelperWindow,
    HideWindows,
    ItemHotKey1,
    ItemHotKey2,
    ItemHotKey3,
    ItemHotKey4,
    PickUpItems,
    InventoryExtension,
    RepairMode,
    PersonalShop,
    StorageExtension,
    ShopRepair,
    ShopRepairAll,
    SkillSlot1,
    SkillSlot2,
    SkillSlot3,
    SkillSlot4,
    SkillSlot5,
    SkillSlot6,
    SkillSlot7,
    SkillSlot8,
    SkillSlot9,
    SkillSlot10,
    AssignHotkey,
    PetCommand1,
    PetCommand2,
    PetCommand3,
    PetCommand4,
    ForceAttack,
    StandAndAttack,
    GuildSkill,
    ItemNames,
    WalkForward,
    WalkBack,
    WalkLeft,
    WalkRight,
    ChatMessagesOnly,
    ChatWhisperLock,
    ChatResize,
    ChatFrame,
    ChatScrollUp,
    ChatScrollDown,
    Chat,
    ChatMacro1,
    ChatMacro2,
    ChatMacro3,
    ChatMacro4,
    ChatMacro5,
    ChatMacro6,
    ChatMacro7,
    ChatMacro8,
    ChatMacro9,
    ChatMacro10,
    CameraNextMode,
    CameraResetView,
    CameraZoomLock,
    FreeCameraForward,
    FreeCameraBack,
    FreeCameraLeft,
    FreeCameraRight,
    FreeCameraUp,
    FreeCameraDown,
    FreeCameraFast,
    MonsterHealthBars,
    Screenshot,
    Interact,
    Count
};

inline constexpr int KeyActionCount = static_cast<int>(KeyAction::Count);

// Each action's id, in KeyAction order: its name in Data/Input/KeyActions.json and in config.ini's [KeyBindings].
std::span<const std::string_view> KeyActionIds();
std::string_view IdOf(KeyAction action);
// The action with this id (case ignored); nothing for an unknown id.
std::optional<KeyAction> ActionFromId(std::string_view id);

// How an action reads its keys.
enum class KeyKind : std::uint8_t
{
    Press,   // once, when the key goes down (opens a window)
    Hold,    // as long as the key is down (walks)
    Modifier // a modifier key held with something else (Ctrl force-attacks); takes only Ctrl, Shift, Alt or PadRT
};

// Modifier keys held with a key, as bits.
enum KeyModifier : std::uint8_t
{
    ModNone = 0,
    ModCtrl = 1,
    ModShift = 2,
    ModAlt = 4,
    ModPad = 8, // a gamepad's right trigger, held for a second set of buttons
};

// One key with the modifiers held with it ("Ctrl+F"). key 0 is no key.
struct KeyChord
{
    int key = 0;
    std::uint8_t mods = ModNone;

    [[nodiscard]] bool IsSet() const
    {
        return key != 0;
    }
    bool operator==(const KeyChord&) const = default;
};

// An action takes up to this many chords: the table's Primary and Secondary columns, keyboard keys, and its
// Controller column, a gamepad button (Core/Input/PadKeys.h) alone or with the right trigger held.
inline constexpr int KeyboardColumns = 2;
inline constexpr int PadColumn = 2;
inline constexpr int MaxKeysPerAction = 3;
using ActionKeys = std::array<KeyChord, MaxKeysPerAction>;

// An action: a KeyAction, or one an extra file adds (Data/Input/KeyActions.*.json) that the game's code finds by its
// id (KeyActionCatalog::Find()). A KeyAction's id is its value; the others follow, in the order they are read.
struct ActionId
{
    int value = -1;

    constexpr ActionId() = default;
    constexpr ActionId(KeyAction action) : value(static_cast<int>(action)) {}
    constexpr explicit ActionId(int index) : value(index) {}

    bool operator==(const ActionId&) const = default;
};

struct KeyActionInfo
{
    ActionId action;
    std::string id;       // its name in the files and in config.ini
    std::string category; // one of KeyActionCatalog::categories: the table's section
    int context = 0;      // index into KeyActionCatalog::contexts
    KeyKind kind = KeyKind::Press;
    ActionKeys defaults{}; // the Controller column from the file's "pad"
    // A feature the action needs ("InGameShop"), empty for none. While the game says it is off, the action is not
    // listed, never counts and shares its keys with no one (KeyBindingTable's availability).
    std::string feature;
};

// Data/Input/KeyActions.json and its extra files, read: the contexts (highest priority first), the categories in the
// order the table shows them, and the actions in the order the table lists them. Every KeyAction is in it exactly
// once; the extra files' actions follow them.
struct KeyActionCatalog
{
    std::vector<std::string> contexts;
    std::vector<std::string> categories;
    std::vector<KeyActionInfo> actions; // table order

    // The action's entry; the catalog has every action (CheckCatalog).
    [[nodiscard]] const KeyActionInfo& Info(ActionId action) const;
    [[nodiscard]] std::size_t Size() const
    {
        return actions.size();
    }
    // The action with this id (case ignored), nothing for an unknown one.
    [[nodiscard]] std::optional<ActionId> Find(std::string_view id) const;
    // A context's index, or -1.
    [[nodiscard]] int ContextIndex(std::string_view id) const;

private:
    friend std::vector<std::string> CheckCatalog(KeyActionCatalog& catalog);
    std::vector<int> m_index; // by ActionId: the action's place in `actions`
};

// What is wrong with the catalog (every KeyAction once, no id twice, known categories and contexts, keys an action of
// its kind can take, no two actions sharing a chord in one context); empty when it is good. Also gives the actions
// that are not KeyActions their ActionId, in their order, and indexes the catalog for Info().
std::vector<std::string> CheckCatalog(KeyActionCatalog& catalog);

// The keys a player can bind, in the order a key capture tries them: letters, digits, F1 to F12, the numpad, then
// Tab, Space, Insert, Delete, Home, End, Page Up, Page Down, the arrows, Print Screen and the punctuation keys (- = [ ]
// \ ; ' ` , . / and the two extra keys of ISO and Brazilian keyboards), then a gamepad's buttons. Escape and Enter
// stay out (they close windows and open the chat), and so do keys the input layer cannot read. The modifiers are in
// ModifierKeys().
std::span<const int> BindableKeys();
bool IsBindableKey(int virtualKey);
// Ctrl, Shift, Alt and a gamepad's right trigger, the keys a Modifier action takes.
std::span<const int> ModifierKeys();
bool IsModifierKey(int virtualKey);
// The modifier bit of Ctrl, Shift or Alt; ModNone for any other key.
std::uint8_t ModifierBit(int virtualKey);

// The key's name as config.ini writes it ("I", "1", "F1", "Numpad1", "Home", "Semicolon", "Ctrl"), empty for a key
// that cannot be bound.
std::wstring_view KeyName(int virtualKey);
// What a letter, digit or punctuation key prints on a US keyboard ("A", "1", ";"); empty for the others.
std::wstring_view KeySymbol(int virtualKey);
// The key a name stands for, in any case; 0 for an unknown name.
int KeyFromName(std::wstring_view name);

// "Ctrl+Shift+F" for a chord; empty for no key.
std::wstring FormatChord(const KeyChord& chord);
// The chord "Ctrl+F", "F" or "Ctrl" stands for; nothing for an unknown key or modifier.
std::optional<KeyChord> ParseChord(std::wstring_view text);
// "I,V" for an action's chords; empty when it has none.
std::wstring FormatKeys(const ActionKeys& keys);
// The chords "I,V" or "Ctrl+Home" stand for. An empty value is no key at all; a value with an unknown key, a repeated
// chord or more chords than an action takes gives nothing, so the default stays.
std::optional<ActionKeys> ParseKeys(std::wstring_view text);
// Whether an action of this kind can take the chord: a Modifier action takes a modifier key alone, the others a
// bindable key with or without modifiers.
bool FitsKind(KeyKind kind, const KeyChord& chord);
// Whether a column takes the chord: the keyboard columns keys with Ctrl, Shift or Alt; the Controller column a
// gamepad's buttons with its right trigger.
bool FitsColumn(int column, const KeyChord& chord);
// A gamepad button's short label as the pad prints it ("A", "LB", "RT"); empty for any other key.
std::wstring_view PadKeyLabel(int virtualKey);

class KeyBindingTable
{
public:
    explicit KeyBindingTable(const KeyActionCatalog& catalog);

    [[nodiscard]] const KeyActionCatalog& Catalog() const
    {
        return *m_catalog;
    }
    [[nodiscard]] const ActionKeys& Keys(ActionId action) const;
    [[nodiscard]] bool Uses(ActionId action, const KeyChord& chord) const;
    [[nodiscard]] bool IsDefault(ActionId action) const;
    // Whether the keyboard columns, or the Controller column, are the defaults (each has its config.ini section).
    [[nodiscard]] bool KeyboardIsDefault(ActionId action) const;
    [[nodiscard]] bool PadIsDefault(ActionId action) const;
    [[nodiscard]] bool HasKey(ActionId action) const;

    // The action's chord in this column (0 Primary, 1 Secondary) from now on; a chord that is not set clears it.
    // Another action of the same context that had the chord loses it, whether its feature is on or not, so no two
    // actions ever share a key; those actions are returned. A chord the action's kind cannot take changes nothing.
    std::vector<ActionId> Bind(ActionId action, int column, const KeyChord& chord);
    void SetKeys(ActionId action, const ActionKeys& keys);
    void Reset(ActionId action);
    void ResetAll();

    // The other actions of the same context that share a chord with this one: none after Bind(), only defaults
    // can (CheckCatalog()). Modifier actions never
    // conflict: one Ctrl can force-attack and assign skills at once.
    [[nodiscard]] std::vector<ActionId> Conflicts(ActionId action) const;

private:
    [[nodiscard]] bool Clashes(ActionId a, ActionId b, const KeyChord& chord) const;
    [[nodiscard]] std::size_t Slot(ActionId action) const;

    const KeyActionCatalog* m_catalog;
    std::vector<ActionKeys> m_keys; // by ActionId
};

} // namespace Core::Input
