#include "doctest.h"

#include "Core/Input/KeyBindingTable.h"
#include "Core/Input/PadKeys.h"

#include <optional>
#include <set>

using Core::Input::ActionId;
using Core::Input::ActionKeys;
using Core::Input::KeyAction;
using Core::Input::KeyActionCatalog;
using Core::Input::KeyBindingTable;
using Core::Input::KeyChord;
using Core::Input::KeyKind;

namespace
{
constexpr int KeyShift = 0x10;
constexpr int KeyCtrl = 0x11;
constexpr int KeyAlt = 0x12;
constexpr int KeyHome = 0x24;
constexpr int KeyF1 = 0x70;
constexpr int KeyF12 = 0x7B;
constexpr int KeyNumpad1 = 0x61;
constexpr int KeyEscape = 0x1B;
constexpr int KeyReturn = 0x0D;

KeyChord Chord(int key, std::uint8_t mods = Core::Input::ModNone)
{
    return KeyChord{key, mods};
}

// Every action in the World context without keys, then the few the tests use with keys and kinds of their own;
// an inventory context above World holds the personal shop.
KeyActionCatalog MakeCatalog()
{
    KeyActionCatalog catalog;
    catalog.contexts = {"Inventory", "World"};
    catalog.categories = {"Windows", "Skills", "Combat"};
    for (int i = 0; i < Core::Input::KeyActionCount; ++i)
    {
        Core::Input::KeyActionInfo info;
        info.id = std::string(Core::Input::IdOf(static_cast<KeyAction>(i)));
        info.category = "Windows";
        info.context = 1;
        catalog.actions.push_back(info);
    }
    const auto set = [&](KeyAction action, ActionKeys keys, KeyKind kind = KeyKind::Press, int context = 1)
    {
        auto& info = catalog.actions[static_cast<std::size_t>(action)];
        info.defaults = keys;
        info.kind = kind;
        info.context = context;
    };
    set(KeyAction::Inventory, {Chord('I'), Chord('V')});
    set(KeyAction::Character, {Chord('C')});
    set(KeyAction::MuHelperToggle, {Chord(KeyHome)});
    set(KeyAction::SkillSlot1, {Chord('1')});
    set(KeyAction::PetCommand1, {Chord('1', Core::Input::ModShift)});
    set(KeyAction::ForceAttack, {Chord(KeyCtrl)}, KeyKind::Modifier);
    set(KeyAction::AssignHotkey, {Chord(KeyCtrl)}, KeyKind::Modifier);
    set(KeyAction::PersonalShop, {Chord('S')}, KeyKind::Press, 0);
    return catalog;
}

KeyActionCatalog CheckedCatalog()
{
    KeyActionCatalog catalog = MakeCatalog();
    REQUIRE(Core::Input::CheckCatalog(catalog).empty());
    return catalog;
}
} // namespace

TEST_CASE("Every action has its own id, found again in any case")
{
    std::set<std::string_view> ids;
    for (int i = 0; i < Core::Input::KeyActionCount; ++i)
    {
        const auto action = static_cast<KeyAction>(i);
        CHECK_FALSE(Core::Input::IdOf(action).empty());
        CHECK(ids.insert(Core::Input::IdOf(action)).second);
        CHECK(Core::Input::ActionFromId(Core::Input::IdOf(action)) == action);
    }
    CHECK(Core::Input::ActionFromId("inventory") == KeyAction::Inventory);
    CHECK_FALSE(Core::Input::ActionFromId("NoSuchAction"));
}

TEST_CASE("A catalog needs every action once, known categories and contexts, and fitting default keys")
{
    KeyActionCatalog good = MakeCatalog();
    CHECK(Core::Input::CheckCatalog(good).empty());
    CHECK(&good.Info(KeyAction::Character) == &good.actions[static_cast<std::size_t>(KeyAction::Character)]);

    KeyActionCatalog missing = MakeCatalog();
    missing.actions.pop_back();
    CHECK_FALSE(Core::Input::CheckCatalog(missing).empty());

    KeyActionCatalog twice = MakeCatalog();
    twice.actions.push_back(twice.actions.front());
    CHECK_FALSE(Core::Input::CheckCatalog(twice).empty());

    KeyActionCatalog nameless = MakeCatalog();
    nameless.actions[0].id.clear();
    CHECK_FALSE(Core::Input::CheckCatalog(nameless).empty());

    KeyActionCatalog category = MakeCatalog();
    category.actions[0].category = "Nowhere";
    CHECK_FALSE(Core::Input::CheckCatalog(category).empty());

    KeyActionCatalog context = MakeCatalog();
    context.actions[0].context = 7;
    CHECK_FALSE(Core::Input::CheckCatalog(context).empty());

    // A modifier action takes a modifier alone; the others never a modifier alone.
    KeyActionCatalog kind = MakeCatalog();
    kind.actions[static_cast<std::size_t>(KeyAction::ForceAttack)].defaults = {Chord('F')};
    CHECK_FALSE(Core::Input::CheckCatalog(kind).empty());

    KeyActionCatalog shared = MakeCatalog();
    shared.actions[static_cast<std::size_t>(KeyAction::Quest)].defaults = {Chord('C')};
    CHECK_FALSE(Core::Input::CheckCatalog(shared).empty());
}

TEST_CASE("Key names go both ways and ignore case")
{
    CHECK(Core::Input::KeyName('A') == L"A");
    CHECK(Core::Input::KeyName('0') == L"0");
    CHECK(Core::Input::KeyName(KeyF1) == L"F1");
    CHECK(Core::Input::KeyName(KeyF12) == L"F12");
    CHECK(Core::Input::KeyName(KeyNumpad1) == L"Numpad1");
    CHECK(Core::Input::KeyName(KeyHome) == L"Home");
    CHECK(Core::Input::KeyName(0x2C) == L"PrintScreen");
    CHECK(Core::Input::KeyName(KeyCtrl) == L"Ctrl");
    CHECK(Core::Input::KeyName(KeyEscape).empty());
    CHECK(Core::Input::KeyName(KeyReturn).empty());

    for (const int key : Core::Input::BindableKeys())
        CHECK(Core::Input::KeyFromName(Core::Input::KeyName(key)) == key);
    CHECK(Core::Input::KeyFromName(L"home") == KeyHome);
    CHECK(Core::Input::KeyFromName(L" pageup ") == 0x21);
    CHECK(Core::Input::KeyFromName(L"Escape") == 0);
    CHECK(Core::Input::KeyFromName(L"") == 0);
}

TEST_CASE("Digits, the numpad and the punctuation keys can be bound, but not Escape, Enter or a modifier alone")
{
    constexpr int KeySemicolon = 0xBA; // VK_OEM_1
    constexpr int KeyBackslash = 0xDC; // VK_OEM_5

    CHECK(Core::Input::IsBindableKey('1'));
    CHECK(Core::Input::IsBindableKey(KeyNumpad1));
    CHECK(Core::Input::IsBindableKey(KeySemicolon));
    CHECK(Core::Input::KeySymbol(KeySemicolon) == L";");
    CHECK(Core::Input::KeySymbol(KeyBackslash) == L"\\");
    CHECK(Core::Input::KeySymbol('7') == L"7");
    CHECK(Core::Input::KeySymbol(KeyHome).empty());

    CHECK_FALSE(Core::Input::IsBindableKey(KeyEscape));
    CHECK_FALSE(Core::Input::IsBindableKey(KeyReturn));
    for (const int key : {KeyCtrl, KeyShift, KeyAlt})
    {
        CHECK_FALSE(Core::Input::IsBindableKey(key));
        CHECK(Core::Input::IsModifierKey(key));
    }
}

TEST_CASE("A chord is written with its modifiers first and read back in any case")
{
    CHECK(Core::Input::FormatChord(Chord('F', Core::Input::ModCtrl | Core::Input::ModShift)) == L"Ctrl+Shift+F");
    CHECK(Core::Input::FormatChord(Chord(KeyAlt)) == L"Alt");
    CHECK(Core::Input::FormatChord({}).empty());

    CHECK(Core::Input::ParseChord(L"shift+ctrl+f") == Chord('F', Core::Input::ModCtrl | Core::Input::ModShift));
    CHECK(Core::Input::ParseChord(L"Ctrl") == Chord(KeyCtrl));
    CHECK(Core::Input::ParseChord(L"Alt+1") == Chord('1', Core::Input::ModAlt));
    CHECK_FALSE(Core::Input::ParseChord(L"F+Ctrl"));
    CHECK_FALSE(Core::Input::ParseChord(L"Ctrl+"));
    CHECK_FALSE(Core::Input::ParseChord(L"Ctrl+Escape"));

    CHECK(Core::Input::FitsKind(KeyKind::Modifier, Chord(KeyCtrl)));
    CHECK_FALSE(Core::Input::FitsKind(KeyKind::Modifier, Chord('F')));
    CHECK_FALSE(Core::Input::FitsKind(KeyKind::Press, Chord(KeyCtrl)));
    CHECK(Core::Input::FitsKind(KeyKind::Hold, Chord('W', Core::Input::ModShift)));
}

TEST_CASE("A config value is one or two known chords, or none at all")
{
    CHECK(Core::Input::FormatKeys({Chord('I'), Chord('V')}) == L"I,V");
    CHECK(Core::Input::FormatKeys({Chord(KeyHome, Core::Input::ModCtrl)}) == L"Ctrl+Home");
    CHECK(Core::Input::FormatKeys({}).empty());
    CHECK(Core::Input::FormatKeys({KeyChord{}, Chord('P')}) == L",P");

    CHECK(Core::Input::ParseKeys(L"I,V") == ActionKeys{Chord('I'), Chord('V')});
    CHECK(Core::Input::ParseKeys(L" k ") == ActionKeys{Chord('K')});
    CHECK(Core::Input::ParseKeys(L"f5, ctrl+Home") == ActionKeys{Chord(0x74), Chord(KeyHome, Core::Input::ModCtrl)});
    CHECK(Core::Input::ParseKeys(L"Comma,Minus") == ActionKeys{Chord(0xBC), Chord(0xBD)});
    CHECK(Core::Input::ParseKeys(L"") == ActionKeys{});

    CHECK_FALSE(Core::Input::ParseKeys(L"Escape"));
    CHECK_FALSE(Core::Input::ParseKeys(L"K,K"));
    CHECK_FALSE(Core::Input::ParseKeys(L"A,B,C"));
    // An empty part is an empty column: the second key alone stays second.
    CHECK(Core::Input::ParseKeys(L",P") == ActionKeys{KeyChord{}, Chord('P')});
    CHECK(Core::Input::ParseKeys(L"A,") == ActionKeys{Chord('A')});
    CHECK_FALSE(Core::Input::ParseKeys(L",,"));
}

TEST_CASE("Binding a key takes it from the action of the same context that had it")
{
    const KeyActionCatalog catalog = CheckedCatalog();
    KeyBindingTable table(catalog);
    for (const auto& info : catalog.actions)
    {
        CHECK(table.IsDefault(info.action));
        CHECK(table.Conflicts(info.action).empty());
    }

    CHECK(table.Bind(KeyAction::MuHelperToggle, 0, Chord('K')).empty());
    CHECK(table.Keys(KeyAction::MuHelperToggle) == ActionKeys{Chord('K')});
    CHECK_FALSE(table.IsDefault(KeyAction::MuHelperToggle));

    // V leaves the inventory for the character window; I stays.
    CHECK(table.Bind(KeyAction::Character, 0, Chord('V')) == std::vector<ActionId>{KeyAction::Inventory});
    CHECK(table.Keys(KeyAction::Inventory) == ActionKeys{Chord('I')});
    CHECK(table.Conflicts(KeyAction::Character).empty());

    // A key of another context stays where it is: the shop's S only counts while the inventory is open.
    CHECK(table.Bind(KeyAction::Quest, 0, Chord('S')).empty());
    CHECK(table.Uses(KeyAction::PersonalShop, Chord('S')));

    // Ctrl+1 is not 1: skill slot 1 keeps its key.
    CHECK(table.Bind(KeyAction::Party, 1, Chord('1', Core::Input::ModCtrl)).empty());
    CHECK(table.Uses(KeyAction::SkillSlot1, Chord('1')));

    // The same chord moves to the other column instead of sitting in both.
    table.Bind(KeyAction::Party, 0, Chord('1', Core::Input::ModCtrl));
    CHECK(table.Keys(KeyAction::Party) == ActionKeys{Chord('1', Core::Input::ModCtrl)});

    // A chord the kind can't take changes nothing; an unset chord clears the column.
    table.Bind(KeyAction::ForceAttack, 0, Chord('F'));
    CHECK(table.IsDefault(KeyAction::ForceAttack));
    table.Bind(KeyAction::Party, 0, {});
    CHECK_FALSE(table.HasKey(KeyAction::Party));

    table.ResetAll();
    for (const auto& info : catalog.actions)
        CHECK(table.IsDefault(info.action));
}

TEST_CASE("Modifier actions share their modifier without a conflict")
{
    const KeyActionCatalog catalog = CheckedCatalog();
    KeyBindingTable table(catalog);
    CHECK(table.Conflicts(KeyAction::ForceAttack).empty());
    CHECK(table.Bind(KeyAction::StandAndAttack, 0, Chord(KeyCtrl)).empty());
    CHECK(table.Uses(KeyAction::ForceAttack, Chord(KeyCtrl)));
}

TEST_CASE("A table loaded with shared keys shows them as conflicts")
{
    const KeyActionCatalog catalog = CheckedCatalog();
    KeyBindingTable table(catalog);
    table.SetKeys(KeyAction::Character, {Chord('V')});
    CHECK(table.Conflicts(KeyAction::Character) == std::vector<ActionId>{KeyAction::Inventory});
    CHECK(table.Conflicts(KeyAction::Inventory) == std::vector<ActionId>{KeyAction::Character});
    table.Reset(KeyAction::Character);
    CHECK(table.Conflicts(KeyAction::Inventory).empty());
}

TEST_CASE("An action the game has no KeyAction for follows the others and is found by its id")
{
    KeyActionCatalog catalog = MakeCatalog();
    Core::Input::KeyActionInfo extra;
    extra.id = "MuunInventory";
    extra.category = "Windows";
    extra.context = 1;
    extra.defaults = {Chord('C')};
    catalog.actions.push_back(extra);
    // Sharing C with the character window is a problem like any other.
    CHECK_FALSE(Core::Input::CheckCatalog(catalog).empty());

    catalog.actions.back().defaults = {Chord('Y')};
    REQUIRE(Core::Input::CheckCatalog(catalog).empty());
    const std::optional<ActionId> found = catalog.Find("muuninventory");
    REQUIRE(found);
    CHECK(found->value == Core::Input::KeyActionCount);
    CHECK(catalog.Info(*found).id == "MuunInventory");
    CHECK(catalog.Find("Character") == std::optional<ActionId>(KeyAction::Character));
    CHECK_FALSE(catalog.Find("NoSuchAction"));

    KeyBindingTable table(catalog);
    CHECK(table.Keys(*found) == ActionKeys{Chord('Y')});
    CHECK(table.Bind(KeyAction::Character, 0, Chord('Y')) == std::vector<ActionId>{*found});
}

TEST_CASE("A key bound to one action leaves another that had it, even one whose feature is off")
{
    KeyActionCatalog catalog = MakeCatalog();
    catalog.actions[static_cast<std::size_t>(KeyAction::Quest)].feature = "Quests";
    catalog.actions[static_cast<std::size_t>(KeyAction::Quest)].defaults = {Chord('C')};
    // Defaults never share a key, feature or not: both may be on in one game.
    CHECK_FALSE(Core::Input::CheckCatalog(catalog).empty());
    catalog.actions[static_cast<std::size_t>(KeyAction::Quest)].defaults = {Chord('Y')};
    REQUIRE(Core::Input::CheckCatalog(catalog).empty());

    KeyBindingTable table(catalog);
    CHECK(table.Bind(KeyAction::Party, 0, Chord('Y')) == std::vector<ActionId>{KeyAction::Quest});
    CHECK_FALSE(table.HasKey(KeyAction::Quest));
}

TEST_CASE("The Controller column takes gamepad buttons, with RT held as a second set, and the keyboard's none")
{
    using namespace Core::Input;
    const KeyChord padX = Chord(PadX);
    const KeyChord secondX = Chord(PadX, ModPad);

    CHECK(FitsColumn(PadColumn, padX));
    CHECK(FitsColumn(PadColumn, secondX));
    CHECK_FALSE(FitsColumn(PadColumn, Chord('X')));
    CHECK_FALSE(FitsColumn(PadColumn, Chord(PadX, ModShift)));
    CHECK_FALSE(FitsColumn(0, padX));
    CHECK_FALSE(FitsColumn(1, Chord('X', ModPad)));

    CHECK(FormatChord(secondX) == L"PadRT+PadX");
    CHECK(ParseChord(L"padrt+padx") == secondX);
    CHECK(PadKeyLabel(PadX) == L"X");
    CHECK(PadKeyLabel(PadUp) == L"D-Up");
    CHECK(PadKeyLabel('X').empty());
    // A config line of keyboard keys holds no button.
    CHECK_FALSE(ParseKeys(L"PadA"));

    KeyActionCatalog catalog = MakeCatalog();
    catalog.actions[static_cast<std::size_t>(KeyAction::SkillSlot1)].defaults[PadColumn] = padX;
    catalog.actions[static_cast<std::size_t>(KeyAction::SkillSlot6)].defaults[PadColumn] = secondX;
    REQUIRE(CheckCatalog(catalog).empty());
    // A default in the wrong column is caught.
    KeyActionCatalog wrong = catalog;
    wrong.actions[static_cast<std::size_t>(KeyAction::Party)].defaults[0] = Chord(PadB);
    CHECK_FALSE(CheckCatalog(wrong).empty());

    KeyBindingTable table(catalog);
    // RT+X and X are two chords: both stay.
    CHECK(table.Uses(KeyAction::SkillSlot1, padX));
    CHECK(table.Uses(KeyAction::SkillSlot6, secondX));
    CHECK(table.Conflicts(KeyAction::SkillSlot1).empty());

    // A button in a keyboard column, or a key in the Controller column, changes nothing.
    table.Bind(KeyAction::Party, 0, Chord(PadB));
    table.Bind(KeyAction::Party, PadColumn, Chord('B'));
    CHECK(table.IsDefault(KeyAction::Party));

    // Taking X for another action moves it there; the keyboard keys and their default state stay.
    CHECK(table.Bind(KeyAction::Party, PadColumn, padX) == std::vector<ActionId>{KeyAction::SkillSlot1});
    CHECK(table.Keys(KeyAction::SkillSlot1)[0] == Chord('1'));
    CHECK(table.KeyboardIsDefault(KeyAction::SkillSlot1));
    CHECK_FALSE(table.PadIsDefault(KeyAction::SkillSlot1));
    CHECK(table.PadIsDefault(KeyAction::Inventory));
}
