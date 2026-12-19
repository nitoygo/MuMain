#include "doctest.h"

#include "Core/Input/KeyBindingTable.h"

#include <set>

using Core::Input::ActionKeys;
using Core::Input::KeyAction;
using Core::Input::KeyBindingTable;

namespace
{
constexpr int KeyTab = 0x09;
constexpr int KeyHome = 0x24;
constexpr int KeyF1 = 0x70;
constexpr int KeyF12 = 0x7B;
constexpr int KeyEscape = 0x1B;
constexpr int KeyReturn = 0x0D;
} // namespace

TEST_CASE("Every action is listed once, in its own place, with its own config key")
{
    const auto infos = Core::Input::KeyActionInfos();
    REQUIRE(infos.size() == static_cast<std::size_t>(Core::Input::KeyActionCount));
    std::set<std::wstring_view> ids;
    for (std::size_t i = 0; i < infos.size(); ++i)
    {
        CHECK(static_cast<std::size_t>(infos[i].action) == i);
        CHECK_FALSE(infos[i].id.empty());
        CHECK(ids.insert(infos[i].id).second);
    }
}

TEST_CASE("The default keys are the game's own and no two actions share one")
{
    const KeyBindingTable table;
    CHECK(table.Keys(KeyAction::Inventory) == ActionKeys{'I', 'V'});
    CHECK(table.Keys(KeyAction::Character) == ActionKeys{'C', 0});
    CHECK(table.Keys(KeyAction::MiniMap) == ActionKeys{KeyTab, 0});
    CHECK(table.Keys(KeyAction::MuHelperToggle) == ActionKeys{KeyHome, 0});
    CHECK(table.Keys(KeyAction::ItemHotKey2) == ActionKeys{'W', 0});
    for (const auto& info : Core::Input::KeyActionInfos())
    {
        CHECK(table.IsDefault(info.action));
        CHECK(table.Conflicts(info.action).empty());
        for (const int key : info.defaults)
            CHECK((key == 0 || Core::Input::IsBindableKey(key)));
    }
}

TEST_CASE("Key names go both ways and ignore case")
{
    CHECK(Core::Input::KeyName('A') == L"A");
    CHECK(Core::Input::KeyName('0').empty());
    CHECK(Core::Input::KeyName('9').empty());
    CHECK(Core::Input::KeyName(KeyF1) == L"F1");
    CHECK(Core::Input::KeyName(KeyF12) == L"F12");
    CHECK(Core::Input::KeyName(KeyHome) == L"Home");
    CHECK(Core::Input::KeyName(KeyEscape).empty());
    CHECK(Core::Input::KeyName(KeyReturn).empty());

    for (const int key : Core::Input::BindableKeys())
        CHECK(Core::Input::KeyFromName(Core::Input::KeyName(key)) == key);
    CHECK(Core::Input::KeyFromName(L"home") == KeyHome);
    CHECK(Core::Input::KeyFromName(L" pageup ") == 0x21);
    CHECK(Core::Input::KeyFromName(L"Escape") == 0);
    CHECK(Core::Input::KeyFromName(L"") == 0);
}

TEST_CASE("The punctuation keys can be bound, by name and by symbol")
{
    constexpr int KeySemicolon = 0xBA; // VK_OEM_1
    constexpr int KeyComma = 0xBC;     // VK_OEM_COMMA
    constexpr int KeyMinus = 0xBD;     // VK_OEM_MINUS
    constexpr int KeyIntlRo = 0xC1;    // VK_ABNT_C1
    constexpr int KeyBackslash = 0xDC; // VK_OEM_5

    CHECK(Core::Input::IsBindableKey(KeySemicolon));
    CHECK(Core::Input::IsBindableKey(KeyIntlRo));
    CHECK(Core::Input::KeyName(KeySemicolon) == L"Semicolon");
    CHECK(Core::Input::KeySymbol(KeySemicolon) == L";");
    CHECK(Core::Input::KeySymbol(KeyBackslash) == L"\\");
    CHECK(Core::Input::KeySymbol('Q') == L"Q");
    CHECK(Core::Input::KeySymbol(KeyHome).empty());
    CHECK(Core::Input::KeyFromName(L"comma") == KeyComma);

    // The comma that splits a config value never clashes with the Comma key's name.
    CHECK(Core::Input::FormatKeys({KeyComma, KeyMinus}) == L"Comma,Minus");
    CHECK(Core::Input::ParseKeys(L"Comma,Minus") == ActionKeys{KeyComma, KeyMinus});

    // Still out: the digits under ! @ # and the keys that close windows and open the chat.
    CHECK_FALSE(Core::Input::IsBindableKey('1'));
    CHECK_FALSE(Core::Input::IsBindableKey(0x1B));
    CHECK_FALSE(Core::Input::IsBindableKey(0x0D));
}

TEST_CASE("A config value is one or two known keys, or none at all")
{
    CHECK(Core::Input::FormatKeys({'I', 'V'}) == L"I,V");
    CHECK(Core::Input::FormatKeys({KeyHome, 0}) == L"Home");
    CHECK(Core::Input::FormatKeys({0, 0}).empty());

    CHECK(Core::Input::ParseKeys(L"I,V") == ActionKeys{'I', 'V'});
    CHECK(Core::Input::ParseKeys(L" k ") == ActionKeys{'K', 0});
    CHECK(Core::Input::ParseKeys(L"f5, Home") == ActionKeys{0x74, KeyHome});
    CHECK(Core::Input::ParseKeys(L"") == ActionKeys{0, 0});

    CHECK_FALSE(Core::Input::ParseKeys(L"Escape"));
    CHECK_FALSE(Core::Input::ParseKeys(L"K,K"));
    CHECK_FALSE(Core::Input::ParseKeys(L"A,B,C"));
    CHECK_FALSE(Core::Input::ParseKeys(L"A,"));
}

TEST_CASE("A new key replaces the action's keys and shows the actions it now shares a key with")
{
    KeyBindingTable table;
    table.Set(KeyAction::MuHelperToggle, 'K');
    CHECK(table.Keys(KeyAction::MuHelperToggle) == ActionKeys{'K', 0});
    CHECK_FALSE(table.IsDefault(KeyAction::MuHelperToggle));
    CHECK(table.Uses(KeyAction::MuHelperToggle, 'K'));
    CHECK_FALSE(table.Uses(KeyAction::MuHelperToggle, KeyHome));
    CHECK(table.Conflicts(KeyAction::MuHelperToggle).empty());

    table.Set(KeyAction::Character, 'V');
    CHECK(table.Conflicts(KeyAction::Character) == std::vector<KeyAction>{KeyAction::Inventory});
    CHECK(table.Conflicts(KeyAction::Inventory) == std::vector<KeyAction>{KeyAction::Character});

    table.Set(KeyAction::Quest, KeyEscape);
    CHECK(table.Keys(KeyAction::Quest) == ActionKeys{0, 0});
    CHECK_FALSE(table.Uses(KeyAction::Quest, 0));

    table.Reset(KeyAction::Character);
    CHECK(table.IsDefault(KeyAction::Character));
    CHECK(table.Conflicts(KeyAction::Inventory).empty());

    table.ResetAll();
    for (const auto& info : Core::Input::KeyActionInfos())
        CHECK(table.IsDefault(info.action));
}
