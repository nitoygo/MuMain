#include "Core/Input/KeyBindingTable.h"

#include "Core/Input/PadKeys.h"

#include <algorithm>
#include <cwctype>

namespace Core::Input
{
namespace
{
// Virtual-key codes (winuser.h); letters and digits are their ASCII codes. Spelled out here so the table needs
// neither windows.h nor the platform shim.
constexpr int KeyTab = 0x09;
constexpr int KeyShift = 0x10;
constexpr int KeyCtrl = 0x11;
constexpr int KeyAlt = 0x12;
constexpr int KeySpace = 0x20;
constexpr int KeyPageUp = 0x21;
constexpr int KeyPageDown = 0x22;
constexpr int KeyEnd = 0x23;
constexpr int KeyHome = 0x24;
constexpr int KeyLeft = 0x25;
constexpr int KeyUp = 0x26;
constexpr int KeyRight = 0x27;
constexpr int KeyDown = 0x28;
constexpr int KeyPrintScreen = 0x2C;
constexpr int KeyInsert = 0x2D;
constexpr int KeyDelete = 0x2E;
constexpr int KeyNumpad0 = 0x60;
constexpr int KeyNumpadMultiply = 0x6A;
constexpr int KeyNumpadAdd = 0x6B;
constexpr int KeyNumpadSubtract = 0x6D;
constexpr int KeyNumpadDecimal = 0x6E;
constexpr int KeyNumpadDivide = 0x6F;
constexpr int KeyF1 = 0x70;
// The punctuation keys (VK_OEM_*), named by where they sit on a US keyboard; the same physical key prints another
// symbol on other layouts (the Controls tab asks the platform for it, KeyLabel).
constexpr int KeySemicolon = 0xBA;     // VK_OEM_1
constexpr int KeyEquals = 0xBB;        // VK_OEM_PLUS
constexpr int KeyComma = 0xBC;         // VK_OEM_COMMA
constexpr int KeyMinus = 0xBD;         // VK_OEM_MINUS
constexpr int KeyPeriod = 0xBE;        // VK_OEM_PERIOD
constexpr int KeySlash = 0xBF;         // VK_OEM_2
constexpr int KeyGrave = 0xC0;         // VK_OEM_3
constexpr int KeyIntlRo = 0xC1;        // VK_ABNT_C1, the extra key by the right Shift (Brazilian ABNT2)
constexpr int KeyLeftBracket = 0xDB;   // VK_OEM_4
constexpr int KeyBackslash = 0xDC;     // VK_OEM_5
constexpr int KeyRightBracket = 0xDD;  // VK_OEM_6
constexpr int KeyApostrophe = 0xDE;    // VK_OEM_7
constexpr int KeyIntlBackslash = 0xE2; // VK_OEM_102, the extra key by the left Shift (ISO, ABNT2)

// In KeyAction order.
// clang-format off
constexpr std::array<std::string_view, KeyActionCount> s_Ids{
    "Inventory", "Character", "Quest", "Party", "Guild", "MasterSkillTree", "WindowMenu", "CommandWindow", "Friends",
    "Help", "ChatCommands", "MoveMap", "MiniMap", "GensRanking", "InGameShop", "MuHelperToggle", "MuHelperWindow",
    "HideWindows",
    "ItemHotKey1", "ItemHotKey2", "ItemHotKey3", "ItemHotKey4", "PickUpItems", "InventoryExtension", "RepairMode",
    "PersonalShop", "StorageExtension", "ShopRepair", "ShopRepairAll",
    "SkillSlot1", "SkillSlot2", "SkillSlot3", "SkillSlot4", "SkillSlot5", "SkillSlot6", "SkillSlot7", "SkillSlot8",
    "SkillSlot9", "SkillSlot10", "AssignHotkey", "PetCommand1", "PetCommand2", "PetCommand3", "PetCommand4",
    "ForceAttack", "StandAndAttack", "GuildSkill", "ItemNames",
    "WalkForward", "WalkBack", "WalkLeft", "WalkRight",
    "ChatMessagesOnly", "ChatWhisperLock", "ChatResize", "ChatFrame", "ChatScrollUp", "ChatScrollDown", "Chat",
    "ChatMacro1", "ChatMacro2", "ChatMacro3", "ChatMacro4", "ChatMacro5", "ChatMacro6", "ChatMacro7", "ChatMacro8",
    "ChatMacro9", "ChatMacro10",
    "CameraNextMode", "CameraResetView", "CameraZoomLock", "FreeCameraForward", "FreeCameraBack", "FreeCameraLeft",
    "FreeCameraRight", "FreeCameraUp", "FreeCameraDown", "FreeCameraFast",
    "MonsterHealthBars", "Screenshot", "Interact",
};
// clang-format on

struct NamedKey
{
    int key;
    std::wstring_view name;
    std::wstring_view symbol; // what the key prints on a US keyboard; empty for a key that prints nothing
};

// The keys past letters, digits, F-keys and the numpad digits, in the order BindableKeys() lists them.
// clang-format off
constexpr std::array<NamedKey, 31> s_NamedKeys{{
    {KeyNumpadMultiply, L"NumpadMultiply", {}},
    {KeyNumpadAdd, L"NumpadAdd", {}},
    {KeyNumpadSubtract, L"NumpadSubtract", {}},
    {KeyNumpadDecimal, L"NumpadDecimal", {}},
    {KeyNumpadDivide, L"NumpadDivide", {}},
    {KeyTab, L"Tab", {}},
    {KeySpace, L"Space", {}},
    {KeyInsert, L"Insert", {}},
    {KeyDelete, L"Delete", {}},
    {KeyHome, L"Home", {}},
    {KeyEnd, L"End", {}},
    {KeyPageUp, L"PageUp", {}},
    {KeyPageDown, L"PageDown", {}},
    {KeyUp, L"Up", {}},
    {KeyDown, L"Down", {}},
    {KeyLeft, L"Left", {}},
    {KeyRight, L"Right", {}},
    {KeyPrintScreen, L"PrintScreen", {}},
    {KeyMinus, L"Minus", L"-"},
    {KeyEquals, L"Equals", L"="},
    {KeyLeftBracket, L"LeftBracket", L"["},
    {KeyRightBracket, L"RightBracket", L"]"},
    {KeyBackslash, L"Backslash", L"\\"},
    {KeySemicolon, L"Semicolon", L";"},
    {KeyApostrophe, L"Apostrophe", L"'"},
    {KeyGrave, L"Grave", L"`"},
    {KeyComma, L"Comma", L","},
    {KeyPeriod, L"Period", L"."},
    {KeySlash, L"Slash", L"/"},
    {KeyIntlBackslash, L"IntlBackslash", L"\\"},
    {KeyIntlRo, L"IntlRo", L"/"},
}};
// clang-format on

// Ctrl, Shift, Alt and a gamepad's right trigger: the order a chord writes them in.
constexpr std::array<NamedKey, 4> s_Modifiers{{
    {KeyCtrl, L"Ctrl", {}},
    {KeyShift, L"Shift", {}},
    {KeyAlt, L"Alt", {}},
    {PadRT, L"PadRT", L"RT"},
}};
constexpr std::array<std::uint8_t, 4> s_ModifierBits{ModCtrl, ModShift, ModAlt, ModPad};
constexpr std::array<int, 4> s_ModifierKeys{KeyCtrl, KeyShift, KeyAlt, PadRT};

// A gamepad's buttons past the right trigger (a modifier above), in the order BindableKeys() lists them; the symbol
// is the short label the pad prints.
// clang-format off
constexpr std::array<NamedKey, 23> s_PadKeys{{
    {PadA, L"PadA", L"A"}, {PadB, L"PadB", L"B"}, {PadX, L"PadX", L"X"}, {PadY, L"PadY", L"Y"},
    {PadLB, L"PadLB", L"LB"}, {PadRB, L"PadRB", L"RB"}, {PadLT, L"PadLT", L"LT"},
    {PadUp, L"PadUp", L"D-Up"}, {PadDown, L"PadDown", L"D-Down"}, {PadLeft, L"PadLeft", L"D-Left"},
    {PadRight, L"PadRight", L"D-Right"}, {PadMenu, L"PadMenu", L"Menu"}, {PadView, L"PadView", L"View"},
    {PadL3, L"PadL3", L"LS"}, {PadR3, L"PadR3", L"RS"},
    {PadLSUp, L"PadLSUp", L"LS Up"}, {PadLSDown, L"PadLSDown", L"LS Down"},
    {PadLSRight, L"PadLSRight", L"LS Right"}, {PadLSLeft, L"PadLSLeft", L"LS Left"},
    {PadRSUp, L"PadRSUp", L"RS Up"}, {PadRSDown, L"PadRSDown", L"RS Down"},
    {PadRSRight, L"PadRSRight", L"RS Right"}, {PadRSLeft, L"PadRSLeft", L"RS Left"},
}};
// clang-format on

constexpr std::array<std::wstring_view, 12> s_FunctionKeyNames{L"F1", L"F2", L"F3", L"F4",  L"F5",  L"F6",
                                                               L"F7", L"F8", L"F9", L"F10", L"F11", L"F12"};

constexpr std::array<std::wstring_view, 26> s_LetterKeyNames{L"A", L"B", L"C", L"D", L"E", L"F", L"G", L"H", L"I",
                                                             L"J", L"K", L"L", L"M", L"N", L"O", L"P", L"Q", L"R",
                                                             L"S", L"T", L"U", L"V", L"W", L"X", L"Y", L"Z"};
constexpr std::array<std::wstring_view, 10> s_DigitKeyNames{L"0", L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9"};
constexpr std::array<std::wstring_view, 10> s_NumpadKeyNames{L"Numpad0", L"Numpad1", L"Numpad2", L"Numpad3",
                                                             L"Numpad4", L"Numpad5", L"Numpad6", L"Numpad7",
                                                             L"Numpad8", L"Numpad9"};

std::vector<int> MakeBindableKeys()
{
    std::vector<int> keys;
    for (int key = 'A'; key <= 'Z'; ++key)
        keys.push_back(key);
    for (int key = '0'; key <= '9'; ++key)
        keys.push_back(key);
    for (int key = KeyF1; key < KeyF1 + static_cast<int>(s_FunctionKeyNames.size()); ++key)
        keys.push_back(key);
    for (int key = KeyNumpad0; key < KeyNumpad0 + static_cast<int>(s_NumpadKeyNames.size()); ++key)
        keys.push_back(key);
    for (const NamedKey& named : s_NamedKeys)
        keys.push_back(named.key);
    for (const NamedKey& named : s_PadKeys)
        keys.push_back(named.key);
    return keys;
}

template <typename Char> bool SameName(std::basic_string_view<Char> a, std::basic_string_view<Char> b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
                                              [](Char x, Char y) { return std::towupper(x) == std::towupper(y); });
}

std::wstring_view Trimmed(std::wstring_view text)
{
    while (!text.empty() && std::iswspace(text.front()))
        text.remove_prefix(1);
    while (!text.empty() && std::iswspace(text.back()))
        text.remove_suffix(1);
    return text;
}

std::size_t Index(KeyAction action)
{
    return static_cast<std::size_t>(action);
}

std::string ActionText(const KeyActionInfo& info)
{
    return "action \"" + info.id + "\"";
}
} // namespace

std::span<const std::string_view> KeyActionIds()
{
    return s_Ids;
}

std::string_view IdOf(KeyAction action)
{
    return Index(action) < s_Ids.size() ? s_Ids[Index(action)] : std::string_view{};
}

std::optional<KeyAction> ActionFromId(std::string_view id)
{
    for (std::size_t i = 0; i < s_Ids.size(); ++i)
    {
        if (SameName(s_Ids[i], id))
            return static_cast<KeyAction>(i);
    }
    return std::nullopt;
}

const KeyActionInfo& KeyActionCatalog::Info(ActionId action) const
{
    return actions[static_cast<std::size_t>(m_index[static_cast<std::size_t>(action.value)])];
}

std::optional<ActionId> KeyActionCatalog::Find(std::string_view id) const
{
    for (const KeyActionInfo& info : actions)
    {
        if (SameName(std::string_view(info.id), id))
            return info.action;
    }
    return std::nullopt;
}

int KeyActionCatalog::ContextIndex(std::string_view id) const
{
    for (std::size_t i = 0; i < contexts.size(); ++i)
    {
        if (contexts[i] == id)
            return static_cast<int>(i);
    }
    return -1;
}

std::vector<std::string> CheckCatalog(KeyActionCatalog& catalog)
{
    std::vector<std::string> problems;
    if (catalog.contexts.empty())
        problems.emplace_back("there is no context");

    // A KeyAction keeps its value as its ActionId; the other actions follow in their order.
    std::vector<int> index(static_cast<std::size_t>(KeyActionCount), -1);
    for (std::size_t i = 0; i < catalog.actions.size(); ++i)
    {
        KeyActionInfo& info = catalog.actions[i];
        if (info.id.empty())
        {
            problems.emplace_back("an action without an id");
            continue;
        }
        if (std::any_of(catalog.actions.begin(), catalog.actions.begin() + static_cast<std::ptrdiff_t>(i),
                        [&](const KeyActionInfo& before) { return SameName<char>(before.id, info.id); }))
        {
            problems.push_back(ActionText(info) + " is listed twice");
            continue;
        }
        if (const std::optional<KeyAction> known = ActionFromId(info.id))
        {
            info.action = *known;
        }
        else
        {
            info.action = ActionId(static_cast<int>(index.size()));
            index.push_back(-1);
        }
        index[static_cast<std::size_t>(info.action.value)] = static_cast<int>(i);

        if (std::find(catalog.categories.begin(), catalog.categories.end(), info.category) == catalog.categories.end())
            problems.push_back(ActionText(info) + " has an unknown category \"" + info.category + "\"");
        if (info.context < 0 || info.context >= static_cast<int>(catalog.contexts.size()))
            problems.push_back(ActionText(info) + " has an unknown context");
        for (std::size_t column = 0; column < info.defaults.size(); ++column)
        {
            const KeyChord& chord = info.defaults[column];
            if (chord.IsSet() && (!FitsKind(info.kind, chord) || !FitsColumn(static_cast<int>(column), chord)))
                problems.push_back(ActionText(info) + " has a default key its kind or column cannot take");
        }
    }
    for (int i = 0; i < KeyActionCount; ++i)
    {
        if (index[static_cast<std::size_t>(i)] == -1)
            problems.push_back("action \"" + std::string(IdOf(static_cast<KeyAction>(i))) + "\" is missing");
    }
    if (!problems.empty())
        return problems;

    catalog.m_index = std::move(index);
    const KeyBindingTable defaults(catalog);
    for (const KeyActionInfo& info : catalog.actions)
    {
        for (const ActionId other : defaults.Conflicts(info.action))
        {
            if (other.value > info.action.value)
                problems.push_back(ActionText(info) + " and " + ActionText(catalog.Info(other)) +
                                   " share a default key");
        }
    }
    return problems;
}

std::span<const int> BindableKeys()
{
    static const std::vector<int> keys = MakeBindableKeys();
    return keys;
}

bool IsBindableKey(int virtualKey)
{
    return !IsModifierKey(virtualKey) && !KeyName(virtualKey).empty();
}

std::span<const int> ModifierKeys()
{
    return s_ModifierKeys;
}

bool IsModifierKey(int virtualKey)
{
    return ModifierBit(virtualKey) != ModNone;
}

std::uint8_t ModifierBit(int virtualKey)
{
    for (std::size_t i = 0; i < s_ModifierKeys.size(); ++i)
    {
        if (s_ModifierKeys[i] == virtualKey)
            return s_ModifierBits[i];
    }
    return ModNone;
}

std::wstring_view KeyName(int virtualKey)
{
    if (virtualKey >= 'A' && virtualKey <= 'Z')
        return s_LetterKeyNames[static_cast<std::size_t>(virtualKey - 'A')];
    if (virtualKey >= '0' && virtualKey <= '9')
        return s_DigitKeyNames[static_cast<std::size_t>(virtualKey - '0')];
    if (virtualKey >= KeyF1 && virtualKey < KeyF1 + static_cast<int>(s_FunctionKeyNames.size()))
        return s_FunctionKeyNames[static_cast<std::size_t>(virtualKey - KeyF1)];
    if (virtualKey >= KeyNumpad0 && virtualKey < KeyNumpad0 + static_cast<int>(s_NumpadKeyNames.size()))
        return s_NumpadKeyNames[static_cast<std::size_t>(virtualKey - KeyNumpad0)];
    for (const NamedKey& named : s_NamedKeys)
    {
        if (named.key == virtualKey)
            return named.name;
    }
    for (const NamedKey& named : s_PadKeys)
    {
        if (named.key == virtualKey)
            return named.name;
    }
    for (const NamedKey& named : s_Modifiers)
    {
        if (named.key == virtualKey)
            return named.name;
    }
    return {};
}

std::wstring_view PadKeyLabel(int virtualKey)
{
    for (const NamedKey& named : s_PadKeys)
    {
        if (named.key == virtualKey)
            return named.symbol;
    }
    return virtualKey == PadRT ? s_Modifiers.back().symbol : std::wstring_view{};
}

std::wstring_view KeySymbol(int virtualKey)
{
    if (virtualKey >= 'A' && virtualKey <= 'Z')
        return s_LetterKeyNames[static_cast<std::size_t>(virtualKey - 'A')];
    if (virtualKey >= '0' && virtualKey <= '9')
        return s_DigitKeyNames[static_cast<std::size_t>(virtualKey - '0')];
    for (const NamedKey& named : s_NamedKeys)
    {
        if (named.key == virtualKey)
            return named.symbol;
    }
    return {};
}

int KeyFromName(std::wstring_view name)
{
    name = Trimmed(name);
    if (name.empty())
        return 0;
    for (const int key : BindableKeys())
    {
        if (SameName(KeyName(key), name))
            return key;
    }
    for (const int key : s_ModifierKeys)
    {
        if (SameName(KeyName(key), name))
            return key;
    }
    return 0;
}

std::wstring FormatChord(const KeyChord& chord)
{
    if (!chord.IsSet())
        return {};
    std::wstring text;
    for (std::size_t i = 0; i < s_Modifiers.size(); ++i)
    {
        if ((chord.mods & s_ModifierBits[i]) != 0 && s_ModifierKeys[i] != chord.key)
        {
            text += s_Modifiers[i].name;
            text += L'+';
        }
    }
    text += KeyName(chord.key);
    return text;
}

std::optional<KeyChord> ParseChord(std::wstring_view text)
{
    KeyChord chord;
    while (true)
    {
        const std::size_t plus = text.find(L'+');
        const int key = KeyFromName(text.substr(0, plus));
        if (key == 0)
            return std::nullopt;
        if (plus == std::wstring_view::npos)
        {
            chord.key = key;
            // A modifier alone is its own key; the bits only say what is held with another one.
            if (IsModifierKey(key))
                chord.mods = ModNone;
            return chord;
        }
        if (!IsModifierKey(key))
            return std::nullopt;
        chord.mods = static_cast<std::uint8_t>(chord.mods | ModifierBit(key));
        text.remove_prefix(plus + 1);
    }
}

std::wstring FormatKeys(const ActionKeys& keys)
{
    // By column: ",P" is P in the second column alone, so it comes back there.
    if (!keys[1].IsSet())
        return keys[0].IsSet() ? FormatChord(keys[0]) : std::wstring();
    return (keys[0].IsSet() ? FormatChord(keys[0]) : std::wstring()) + L',' + FormatChord(keys[1]);
}

std::optional<ActionKeys> ParseKeys(std::wstring_view text)
{
    ActionKeys keys{};
    text = Trimmed(text);
    if (text.empty())
        return keys;

    // A column per comma-separated part; an empty part is an empty column. The Controller column has a line of its
    // own (ParseChord()).
    std::size_t column = 0;
    while (true)
    {
        const std::size_t comma = text.find(L',');
        if (column == static_cast<std::size_t>(KeyboardColumns))
            return std::nullopt;
        const std::wstring_view part = Trimmed(text.substr(0, comma));
        if (!part.empty())
        {
            const std::optional<KeyChord> chord = ParseChord(part);
            if (!chord || !FitsColumn(static_cast<int>(column), *chord) ||
                std::find(keys.begin(), keys.end(), *chord) != keys.end())
                return std::nullopt;
            keys[column] = *chord;
        }
        ++column;
        if (comma == std::wstring_view::npos)
            return keys;
        text.remove_prefix(comma + 1);
    }
}

bool FitsKind(KeyKind kind, const KeyChord& chord)
{
    if (kind == KeyKind::Modifier)
        return IsModifierKey(chord.key) && chord.mods == ModNone;
    return IsBindableKey(chord.key);
}

bool FitsColumn(int column, const KeyChord& chord)
{
    if (!chord.IsSet())
        return true;
    if (column == PadColumn)
        return IsPadKey(chord.key) && (chord.mods & ~ModPad) == 0;
    return !IsPadKey(chord.key) && (chord.mods & ModPad) == 0;
}

KeyBindingTable::KeyBindingTable(const KeyActionCatalog& catalog) : m_catalog(&catalog), m_keys(catalog.Size())
{
    ResetAll();
}

std::size_t KeyBindingTable::Slot(ActionId action) const
{
    return static_cast<std::size_t>(action.value);
}

const ActionKeys& KeyBindingTable::Keys(ActionId action) const
{
    return m_keys[Slot(action)];
}

bool KeyBindingTable::Uses(ActionId action, const KeyChord& chord) const
{
    const ActionKeys& keys = Keys(action);
    return chord.IsSet() && std::find(keys.begin(), keys.end(), chord) != keys.end();
}

bool KeyBindingTable::IsDefault(ActionId action) const
{
    return Keys(action) == m_catalog->Info(action).defaults;
}

bool KeyBindingTable::KeyboardIsDefault(ActionId action) const
{
    const ActionKeys& keys = Keys(action);
    const ActionKeys& defaults = m_catalog->Info(action).defaults;
    return std::equal(keys.begin(), keys.begin() + KeyboardColumns, defaults.begin());
}

bool KeyBindingTable::PadIsDefault(ActionId action) const
{
    return Keys(action)[PadColumn] == m_catalog->Info(action).defaults[PadColumn];
}

bool KeyBindingTable::HasKey(ActionId action) const
{
    const ActionKeys& keys = Keys(action);
    return std::any_of(keys.begin(), keys.end(), [](const KeyChord& chord) { return chord.IsSet(); });
}

std::vector<ActionId> KeyBindingTable::Bind(ActionId action, int column, const KeyChord& chord)
{
    std::vector<ActionId> losers;
    if (column < 0 || column >= MaxKeysPerAction)
        return losers;
    ActionKeys& keys = m_keys[Slot(action)];
    if (!chord.IsSet())
    {
        keys[static_cast<std::size_t>(column)] = {};
        return losers;
    }
    if (!FitsKind(m_catalog->Info(action).kind, chord) || !FitsColumn(column, chord))
        return losers;

    for (const KeyActionInfo& info : m_catalog->actions)
    {
        if (info.action != action && Clashes(action, info.action, chord))
        {
            for (KeyChord& other : m_keys[Slot(info.action)])
            {
                if (other == chord)
                    other = {};
            }
            losers.push_back(info.action);
        }
    }
    // The chord moves to this column when the action had it in another one.
    for (KeyChord& own : keys)
    {
        if (own == chord)
            own = {};
    }
    keys[static_cast<std::size_t>(column)] = chord;
    return losers;
}

void KeyBindingTable::SetKeys(ActionId action, const ActionKeys& keys)
{
    m_keys[Slot(action)] = keys;
}

void KeyBindingTable::Reset(ActionId action)
{
    SetKeys(action, m_catalog->Info(action).defaults);
}

void KeyBindingTable::ResetAll()
{
    for (const KeyActionInfo& info : m_catalog->actions)
        Reset(info.action);
}

bool KeyBindingTable::Clashes(ActionId a, ActionId b, const KeyChord& chord) const
{
    const KeyActionInfo& infoA = m_catalog->Info(a);
    const KeyActionInfo& infoB = m_catalog->Info(b);
    return infoA.context == infoB.context && infoA.kind != KeyKind::Modifier && infoB.kind != KeyKind::Modifier &&
           Uses(b, chord);
}

std::vector<ActionId> KeyBindingTable::Conflicts(ActionId action) const
{
    std::vector<ActionId> others;
    for (const KeyActionInfo& info : m_catalog->actions)
    {
        if (info.action == action)
            continue;
        const ActionKeys& keys = Keys(action);
        if (std::any_of(keys.begin(), keys.end(),
                        [&](const KeyChord& chord) { return Clashes(action, info.action, chord); }))
            others.push_back(info.action);
    }
    return others;
}

} // namespace Core::Input
