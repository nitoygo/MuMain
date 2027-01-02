#include "stdafx.h"
#include "doctest.h"

#include "Core/Input/KeyBindings.h"
#include "Core/Input/PadKeys.h"
#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/InputData/KeyActionsJson.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"
#include "UserConfigFile.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{
using Core::Input::KeyAction;
using Core::Input::KeyActionCatalog;
using Core::Input::KeyChord;
using Data::Items::HasFatal;
using Data::Items::ItemDataIssue;

KeyActionCatalog Read(const std::string& text, std::vector<ItemDataIssue>& issues)
{
    KeyActionCatalog catalog;
    Data::InputData::ReadKeyActionsJson(text, "test", catalog, issues);
    return catalog;
}

KeyActionCatalog Shipped(std::vector<ItemDataIssue>& issues)
{
    const auto text = Data::ReadTextFile(std::filesystem::path(MU_TEST_DATA_DIR) / "Input" / "KeyActions.json");
    REQUIRE(text);
    return Read(*text, issues);
}
} // namespace

TEST_CASE("The shipped key actions list every action the game reads, with the game's own keys [key_actions]")
{
    std::vector<ItemDataIssue> issues;
    const KeyActionCatalog catalog = Shipped(issues);
    for (const ItemDataIssue& issue : issues)
        INFO(issue.ToString());
    CHECK(issues.empty());
    REQUIRE(catalog.actions.size() == static_cast<std::size_t>(Core::Input::KeyActionCount));

    CHECK(catalog.Info(KeyAction::Inventory).defaults ==
          Core::Input::ActionKeys{KeyChord{'I'}, KeyChord{'V'}, KeyChord{Core::Input::PadView}});
    // A controller reaches the game's actions: the face buttons and bumpers choose skill slots, RT held is the second
    // set, the d-pad uses potions, the right stick's click opens the chat.
    CHECK(catalog.Info(KeyAction::SkillSlot1).defaults[Core::Input::PadColumn] == KeyChord{Core::Input::PadX});
    CHECK(catalog.Info(KeyAction::SkillSlot6).defaults[Core::Input::PadColumn] ==
          KeyChord{Core::Input::PadX, Core::Input::ModPad});
    CHECK(catalog.Info(KeyAction::ItemHotKey1).defaults[Core::Input::PadColumn] == KeyChord{Core::Input::PadUp});
    CHECK(catalog.Info(KeyAction::Chat).defaults[Core::Input::PadColumn] == KeyChord{Core::Input::PadR3});
    CHECK_FALSE(catalog.Info(KeyAction::Chat).defaults[0].IsSet());
    CHECK(catalog.Info(KeyAction::SkillSlot10).defaults[0] == KeyChord{'0'});
    CHECK(catalog.Info(KeyAction::PetCommand2).defaults[0] == KeyChord{'2', Core::Input::ModShift});
    CHECK(catalog.Info(KeyAction::ChatMacro1).defaults[0] == KeyChord{'1', Core::Input::ModAlt});
    CHECK(catalog.Info(KeyAction::ForceAttack).kind == Core::Input::KeyKind::Modifier);
    // Walking with the keyboard is the player's choice: no key until one is given.
    for (const KeyAction walk :
         {KeyAction::WalkForward, KeyAction::WalkBack, KeyAction::WalkLeft, KeyAction::WalkRight})
    {
        CHECK_FALSE(catalog.Info(walk).defaults[0].IsSet());
        CHECK(catalog.Info(walk).kind == Core::Input::KeyKind::Hold);
    }
    // A window's own keys count only while it is open, above the world's.
    CHECK(catalog.Info(KeyAction::PersonalShop).context == catalog.ContextIndex("Inventory"));
    CHECK(catalog.ContextIndex("NpcShop") < catalog.ContextIndex("Inventory"));
    CHECK(catalog.ContextIndex("Inventory") < catalog.ContextIndex("World"));
}

TEST_CASE("A key actions file with a problem keeps the catalog as it was [key_actions]")
{
    std::vector<ItemDataIssue> shippedIssues;
    const KeyActionCatalog shipped = Shipped(shippedIssues);
    const auto text = Data::ReadTextFile(std::filesystem::path(MU_TEST_DATA_DIR) / "Input" / "KeyActions.json");
    REQUIRE(text);

    const auto broken = [&](const std::string& from, const std::string& to)
    {
        std::string changed = *text;
        // A checkout may have CRLF line ends; the patterns below are written with \n.
        std::erase(changed, '\r');
        const std::size_t at = changed.find(from);
        REQUIRE(at != std::string::npos);
        changed.replace(at, from.size(), to);
        std::vector<ItemDataIssue> issues;
        KeyActionCatalog catalog = shipped;
        Data::InputData::ReadKeyActionsJson(changed, "test", catalog, issues);
        CHECK(HasFatal(issues));
        CHECK(catalog.actions.size() == shipped.actions.size());
    };
    broken("\"id\": \"Character\"", "\"id\": \"NoSuchAction\"");
    broken("\"id\": \"Character\"", "\"id\": \"Inventory\"");
    broken("\"keys\": [\n        \"C\"\n      ]", "\"keys\": [\n        \"Escape\"\n      ]");
    broken("\"keys\": [\n        \"C\"\n      ]", "\"keys\": [\n        \"I\"\n      ]");
    broken("\"kind\": \"modifier\"", "\"kind\": \"sometimes\"");
    // The pad's button is a gamepad button; the keyboard's keys are not.
    broken("\"pad\": \"PadView\"", "\"pad\": \"V\"");
    broken("\"keys\": [\n        \"C\"\n      ]", "\"keys\": [\n        \"PadB\"\n      ]");
    broken("\"context\": \"Inventory\"", "\"context\": \"Nowhere\"");
}

TEST_CASE("An extra key actions file adds categories and actions, never contexts [key_actions]")
{
    const auto text = Data::ReadTextFile(std::filesystem::path(MU_TEST_DATA_DIR) / "Input" / "KeyActions.json");
    REQUIRE(text);
    const auto read = [&](const std::string& extra, std::vector<ItemDataIssue>& issues)
    {
        const Data::InputData::KeyActionsText files[] = {{"KeyActions.json", *text}, {"KeyActions.Muun.json", extra}};
        KeyActionCatalog catalog;
        Data::InputData::ReadKeyActionsJson(files, catalog, issues);
        return catalog;
    };

    std::vector<ItemDataIssue> issues;
    const KeyActionCatalog catalog = read(R"({ "formatVersion": 1, "categories": ["Muun"], "actions": [
        { "id": "MuunInventory", "category": "Muun", "context": "World", "feature": "Muun", "keys": ["Y"] } ] })",
                                          issues);
    REQUIRE_FALSE(HasFatal(issues));
    const auto muun = catalog.Find("MuunInventory");
    REQUIRE(muun);
    CHECK(catalog.Info(*muun).feature == "Muun");
    CHECK(catalog.Info(*muun).defaults[0] == KeyChord{'Y'});
    CHECK(catalog.categories.back() == "Muun");
    CHECK(catalog.Info(KeyAction::InGameShop).feature == "InGameShop");

    std::vector<ItemDataIssue> contexts;
    read(R"({ "formatVersion": 1, "contexts": ["Muun"], "actions": [] })", contexts);
    CHECK_FALSE(contexts.empty());

    std::vector<ItemDataIssue> again;
    read(R"({ "formatVersion": 1, "actions": [ { "id": "Character", "category": "Windows", "context": "World" } ] })",
         again);
    CHECK(HasFatal(again));
}

TEST_CASE("A key the player gave an action leaves the action that had it by default [key_actions]")
{
    std::vector<ItemDataIssue> issues;
    Core::Input::SetKeyActionCatalog(Shipped(issues));
    REQUIRE_FALSE(HasFatal(issues));

    const UserConfigFile config;
    config.Write("[KeyBindings]\nParty=C\n");
    Core::Input::LoadPlayerKeyBindings();
    const Core::Input::KeyBindingTable& table = Core::Input::KeyBindings();
    CHECK(table.Keys(KeyAction::Party) == Core::Input::ActionKeys{KeyChord{'C'}});
    CHECK_FALSE(table.HasKey(KeyAction::Character));
    CHECK(Core::Input::TakeKeysMovedAtLoad() == std::vector<Core::Input::ActionId>{KeyAction::Character});
    CHECK(Core::Input::TakeKeysMovedAtLoad().empty());

    // The loss was saved: the next start moves nothing.
    Core::Input::LoadPlayerKeyBindings();
    CHECK_FALSE(Core::Input::KeyBindings().HasKey(KeyAction::Character));
    CHECK(Core::Input::TakeKeysMovedAtLoad().empty());
}
