#include "stdafx.h"
#include "doctest.h"

#include "Data/DataHandler/TextFile.h"
#include "Data/GameData/InputData/KeyActionsJson.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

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

    CHECK(catalog.Info(KeyAction::Inventory).defaults == Core::Input::ActionKeys{KeyChord{'I'}, KeyChord{'V'}});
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
    broken("\"context\": \"Inventory\"", "\"context\": \"Nowhere\"");
}
