#include "Core/Input/KeyBindingTable.h"

#include <algorithm>
#include <cwctype>

namespace Core::Input
{
namespace
{
// Virtual-key codes (winuser.h); letters are their ASCII codes. Spelled out here so the
// table needs neither windows.h nor the platform shim.
constexpr int KeyTab = 0x09;
constexpr int KeySpace = 0x20;
constexpr int KeyPageUp = 0x21;
constexpr int KeyPageDown = 0x22;
constexpr int KeyEnd = 0x23;
constexpr int KeyHome = 0x24;
constexpr int KeyLeft = 0x25;
constexpr int KeyUp = 0x26;
constexpr int KeyRight = 0x27;
constexpr int KeyDown = 0x28;
constexpr int KeyInsert = 0x2D;
constexpr int KeyDelete = 0x2E;
constexpr int KeyF1 = 0x70;
// The punctuation keys (VK_OEM_*), named by where they sit on a US keyboard; the same physical key
// prints another symbol on other layouts (the Keys tab asks the platform for it, KeyLabel).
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

// clang-format off
constexpr std::array<KeyActionInfo, KeyActionCount> s_Actions{{
    {KeyAction::Inventory,       L"Inventory",       {'I', 'V'}},
    {KeyAction::Character,       L"Character",       {'C', 0}},
    {KeyAction::Quest,           L"Quest",           {'T', 0}},
    {KeyAction::Party,           L"Party",           {'P', 0}},
    {KeyAction::Guild,           L"Guild",           {'G', 0}},
    {KeyAction::MasterSkillTree, L"MasterSkillTree", {'A', 0}},
    {KeyAction::WindowMenu,      L"WindowMenu",      {'U', 0}},
    {KeyAction::CommandWindow,   L"CommandWindow",   {'D', 0}},
    {KeyAction::Friends,         L"Friends",         {'F', 0}},
    {KeyAction::Help,            L"Help",            {KeyF1, 0}},
    {KeyAction::ChatCommands,    L"ChatCommands",    {'J', 0}},
    {KeyAction::MoveMap,         L"MoveMap",         {'M', 0}},
    {KeyAction::MiniMap,         L"MiniMap",         {KeyTab, 0}},
    {KeyAction::GensRanking,     L"GensRanking",     {'B', 0}},
    {KeyAction::MuHelperToggle,  L"MuHelperToggle",  {KeyHome, 0}},
    {KeyAction::MuHelperWindow,  L"MuHelperWindow",  {'Z', 0}},
    {KeyAction::ItemHotKey1,     L"ItemHotKey1",     {'Q', 0}},
    {KeyAction::ItemHotKey2,     L"ItemHotKey2",     {'W', 0}},
    {KeyAction::ItemHotKey3,     L"ItemHotKey3",     {'E', 0}},
    {KeyAction::ItemHotKey4,     L"ItemHotKey4",     {'R', 0}},
}};
// clang-format on

struct NamedKey
{
    int key;
    std::wstring_view name;
    std::wstring_view symbol; // what the key prints on a US keyboard; empty for a key that prints nothing
};

// The keys past letters and F-keys, in the order BindableKeys() lists them.
// clang-format off
constexpr std::array<NamedKey, 25> s_NamedKeys{{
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

constexpr std::array<std::wstring_view, 12> s_FunctionKeyNames{L"F1", L"F2", L"F3", L"F4",  L"F5",  L"F6",
                                                               L"F7", L"F8", L"F9", L"F10", L"F11", L"F12"};

constexpr std::array<std::wstring_view, 26> s_LetterKeyNames{L"A", L"B", L"C", L"D", L"E", L"F", L"G", L"H", L"I",
                                                             L"J", L"K", L"L", L"M", L"N", L"O", L"P", L"Q", L"R",
                                                             L"S", L"T", L"U", L"V", L"W", L"X", L"Y", L"Z"};

std::vector<int> MakeBindableKeys()
{
    std::vector<int> keys;
    for (int key = 'A'; key <= 'Z'; ++key)
        keys.push_back(key);
    for (int key = KeyF1; key < KeyF1 + static_cast<int>(s_FunctionKeyNames.size()); ++key)
        keys.push_back(key);
    for (const NamedKey& named : s_NamedKeys)
        keys.push_back(named.key);
    return keys;
}

bool SameName(std::wstring_view a, std::wstring_view b)
{
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](wchar_t x, wchar_t y)
                                              { return std::towupper(x) == std::towupper(y); });
}

std::wstring_view Trimmed(std::wstring_view text)
{
    while (!text.empty() && std::iswspace(text.front()))
        text.remove_prefix(1);
    while (!text.empty() && std::iswspace(text.back()))
        text.remove_suffix(1);
    return text;
}

int Index(KeyAction action)
{
    return static_cast<int>(action);
}
} // namespace

std::span<const KeyActionInfo> KeyActionInfos()
{
    return s_Actions;
}

const KeyActionInfo& InfoOf(KeyAction action)
{
    return s_Actions[static_cast<std::size_t>(Index(action))];
}

std::span<const int> BindableKeys()
{
    static const std::vector<int> keys = MakeBindableKeys();
    return keys;
}

bool IsBindableKey(int virtualKey)
{
    return !KeyName(virtualKey).empty();
}

std::wstring_view KeyName(int virtualKey)
{
    if (virtualKey >= 'A' && virtualKey <= 'Z')
        return s_LetterKeyNames[static_cast<std::size_t>(virtualKey - 'A')];
    if (virtualKey >= KeyF1 && virtualKey < KeyF1 + static_cast<int>(s_FunctionKeyNames.size()))
        return s_FunctionKeyNames[static_cast<std::size_t>(virtualKey - KeyF1)];
    for (const NamedKey& named : s_NamedKeys)
    {
        if (named.key == virtualKey)
            return named.name;
    }
    return {};
}

std::wstring_view KeySymbol(int virtualKey)
{
    if (virtualKey >= 'A' && virtualKey <= 'Z')
        return s_LetterKeyNames[static_cast<std::size_t>(virtualKey - 'A')];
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
    return 0;
}

std::wstring FormatKeys(const ActionKeys& keys)
{
    std::wstring text;
    for (const int key : keys)
    {
        if (key == 0)
            continue;
        if (!text.empty())
            text += L',';
        text += KeyName(key);
    }
    return text;
}

std::optional<ActionKeys> ParseKeys(std::wstring_view text)
{
    ActionKeys keys{};
    text = Trimmed(text);
    if (text.empty())
        return keys;

    std::size_t count = 0;
    while (true)
    {
        const std::size_t comma = text.find(L',');
        const int key = KeyFromName(text.substr(0, comma));
        if (key == 0 || count == keys.size() || std::find(keys.begin(), keys.end(), key) != keys.end())
            return std::nullopt;
        keys[count++] = key;
        if (comma == std::wstring_view::npos)
            return keys;
        text.remove_prefix(comma + 1);
    }
}

KeyBindingTable::KeyBindingTable()
{
    ResetAll();
}

const ActionKeys& KeyBindingTable::Keys(KeyAction action) const
{
    return m_keys[static_cast<std::size_t>(Index(action))];
}

bool KeyBindingTable::Uses(KeyAction action, int virtualKey) const
{
    const ActionKeys& keys = Keys(action);
    return virtualKey != 0 && std::find(keys.begin(), keys.end(), virtualKey) != keys.end();
}

bool KeyBindingTable::IsDefault(KeyAction action) const
{
    return Keys(action) == InfoOf(action).defaults;
}

void KeyBindingTable::Set(KeyAction action, int virtualKey)
{
    SetKeys(action, ActionKeys{IsBindableKey(virtualKey) ? virtualKey : 0, 0});
}

void KeyBindingTable::SetKeys(KeyAction action, const ActionKeys& keys)
{
    m_keys[static_cast<std::size_t>(Index(action))] = keys;
}

void KeyBindingTable::Reset(KeyAction action)
{
    SetKeys(action, InfoOf(action).defaults);
}

void KeyBindingTable::ResetAll()
{
    for (const KeyActionInfo& info : s_Actions)
        Reset(info.action);
}

std::vector<KeyAction> KeyBindingTable::Conflicts(KeyAction action) const
{
    std::vector<KeyAction> others;
    for (const KeyActionInfo& info : s_Actions)
    {
        if (info.action == action)
            continue;
        const ActionKeys& keys = Keys(action);
        if (std::any_of(keys.begin(), keys.end(), [&](int key) { return Uses(info.action, key); }))
            others.push_back(info.action);
    }
    return others;
}

} // namespace Core::Input
