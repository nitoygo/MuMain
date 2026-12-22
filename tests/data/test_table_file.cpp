#include "doctest.h"

#include "../core/ContentMemoryStorage.h"
#include "Core/Content/ContentStore.h"
#include "Data/DataHandler/ContentSave.h"
#include "Data/DataHandler/ItemData/ItemJsonStorage.h"
#include "Data/DataHandler/TableFile.h"
#include "Data/GameData/Common/DataJson.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace
{
using Data::Json::OrderedJson;

// The content for one test case, with the default mounts, closed again at its end.
class MemoryContent
{
public:
    explicit MemoryContent(ContentMemoryStorage::Files files)
    {
        Content::SetMounts(Content::DefaultMounts());
        Content::Open(ContentMemoryStorage::Open(std::make_shared<ContentMemoryStorage::Files>(std::move(files))));
    }
    ~MemoryContent()
    {
        Content::Close();
        Content::SetMounts(Content::DefaultMounts());
    }
};

const Data::TableLayout Items{"items", "number"};

OrderedJson Read(const char* path, std::vector<std::string>& problems)
{
    const std::optional<std::string> text = Data::ReadTableFile(path, Items, problems);
    REQUIRE(text);
    return OrderedJson::parse(*text);
}

std::vector<int> Numbers(const OrderedJson& table)
{
    std::vector<int> numbers;
    for (const OrderedJson& entry : table["items"])
    {
        numbers.push_back(entry["number"].get<int>());
    }
    return numbers;
}

const char* Base = R"({"formatVersion": 1, "group": 8, "items": [
    {"number": 0, "name": "Bronze"}, {"number": 1, "name": "Dragon"}, {"number": 2, "name": "Pad"}]})";
} // namespace

TEST_CASE("a table with one copy reads as it is stored [table]")
{
    MemoryContent content({{"Data/Items/Group08_Armor.json", Base}});
    std::vector<std::string> problems;
    CHECK(Data::ReadTableFile("Data/Items/Group08_Armor.json", Items, problems) == std::string(Base));
    CHECK(problems.empty());
}

TEST_CASE("a mount's copy of a table replaces entries by key and adds new ones after the others [table]")
{
    MemoryContent content({{"Data/Items/Group08_Armor.json", Base},
                           {"Override/Data/Items/Group08_Armor.json",
                            R"({"formatVersion": 1, "items": [{"number": 7, "name": "New"},
                                {"number": 1, "name": "Dragon 2", "level": 5}]})"}});
    std::vector<std::string> problems;
    const OrderedJson table = Read("Data/Items/Group08_Armor.json", problems);
    CHECK(problems.empty());
    CHECK(Numbers(table) == std::vector<int>{0, 1, 2, 7});
    // Replaced whole: the new entry's fields only.
    CHECK(table["items"][1] == OrderedJson::parse(R"({"number": 1, "name": "Dragon 2", "level": 5})"));
    CHECK(table["group"] == 8);
}

TEST_CASE("a table's copies merge in mount order, the mount read first on top [table]")
{
    MemoryContent content({{"Data/Items/Group08_Armor.json", Base},
                           {"Override/Data/Items/Group08_Armor.json",
                            R"({"formatVersion": 1, "items": [{"number": 1, "name": "Override"}]})"},
                           {"Mod/Data/Items/Group08_Armor.json",
                            R"({"formatVersion": 1, "items": [{"number": 1, "name": "Mod"}, {"number": 9}]})"}});
    Content::SetMounts({{"Mod", ""}, {"Override", ""}});
    std::vector<std::string> problems;
    const OrderedJson table = Read("Data/Items/Group08_Armor.json", problems);
    CHECK(table["items"][1]["name"] == "Mod");
    CHECK(Numbers(table) == std::vector<int>{0, 1, 2, 9});
}

TEST_CASE("a copy that can't merge is left out and named [table]")
{
    std::vector<std::string> problems;
    SUBCASE("not JSON")
    {
        MemoryContent content(
            {{"Data/Items/Group08_Armor.json", Base}, {"Override/Data/Items/Group08_Armor.json", "{"}});
        CHECK(Numbers(Read("Data/Items/Group08_Armor.json", problems)) == std::vector<int>{0, 1, 2});
    }
    SUBCASE("another format version")
    {
        MemoryContent content(
            {{"Data/Items/Group08_Armor.json", Base},
             {"Override/Data/Items/Group08_Armor.json", R"({"formatVersion": 2, "items": [{"number": 5}]})"}});
        CHECK(Numbers(Read("Data/Items/Group08_Armor.json", problems)) == std::vector<int>{0, 1, 2});
    }
    SUBCASE("an entry without its key")
    {
        MemoryContent content({{"Data/Items/Group08_Armor.json", Base},
                               {"Override/Data/Items/Group08_Armor.json",
                                R"({"formatVersion": 1, "items": [{"name": "keyless"}, {"number": 5}]})"}});
        CHECK(Numbers(Read("Data/Items/Group08_Armor.json", problems)) == std::vector<int>{0, 1, 2, 5});
    }
    REQUIRE(problems.size() == 1);
    CHECK(problems[0].starts_with("Override/Data/Items/Group08_Armor.json: "));
}

const char* Tables = R"({"formatVersion": 1, "tables": [
    {"files": "Data/Items/Group*.json", "entries": "items", "key": "number"},
    {"files": "Data/Items/Models/SharedModels.json", "entries": "models", "key": "name"}]})";

TEST_CASE("Data/Tables.json names the tables, a pattern's star within one name [table]")
{
    MemoryContent content({{"Data/Tables.json", Tables}});
    const std::optional<Data::TableLayout> items = Data::TableLayoutOf("data/items/group08_armor.json");
    REQUIRE(items);
    CHECK(items->entries == "items");
    CHECK(items->key == "number");
    CHECK(Data::TableLayoutOf("Data/Items/Models/SharedModels.json")->key == "name");
    // '*' does not reach into a subfolder, and a file no pattern names is no table.
    CHECK_FALSE(Data::TableLayoutOf("Data/Items/Models/Group08_Armor.json"));
    CHECK_FALSE(Data::TableLayoutOf("Data/Items/Stats/ItemStats.json"));
    CHECK(Data::TableLayoutOf("Data/Tables.json")->key == "files");
}

TEST_CASE("a mount's Tables.json adds tables to the shipped list [table]")
{
    MemoryContent content(
        {{"Data/Tables.json", Tables},
         {"Override/Data/Tables.json",
          R"({"formatVersion": 1, "tables": [{"files": "Data/Skills/Skills.json", "entries": "skills", "key": "number"}]})"}});
    CHECK(Data::TableLayoutOf("Data/Skills/Skills.json"));
    CHECK(Data::TableLayoutOf("Data/Items/Group00_Sword.json"));
}

TEST_CASE("the item loader reads a mount's sparse item table over the shipped one [table]")
{
    MemoryContent content(
        {{"Data/Tables.json", Tables},
         {"Data/Items/Group14_Potion.json",
          R"({"formatVersion": 1, "group": 14, "items": [{"number": 0, "name": {"en": "Apple"}, "width": 1, "height": 1}]})"},
         {"Override/Data/Items/Group14_Potion.json",
          R"({"formatVersion": 1, "group": 14, "items": [{"number": 1, "name": {"en": "Pear"}, "width": 1, "height": 1}]})"}});
    const Data::Items::ItemDataLoadResult result =
        Data::Items::LoadItemDataDirectory(Data::Items::GetItemDataDirectory());
    const auto named = [&](const char* name)
    { return std::ranges::any_of(result.items, [&](const auto& item) { return item.names.GetNeutral() == name; }); };
    CHECK(named("Apple"));
    CHECK(named("Pear"));
}

namespace
{
// Saves go to `folder` while it lives, then to the game's own files again.
class SavingTo
{
public:
    explicit SavingTo(std::string folder)
    {
        Data::SetSaveLayer(std::move(folder));
    }
    ~SavingTo()
    {
        Data::SetSaveLayer("");
    }
    SavingTo(const SavingTo&) = delete;
    SavingTo& operator=(const SavingTo&) = delete;
};

const Data::LayOutJson DumpTwo = [](const OrderedJson& json) { return json.dump(2); };

const char* Armor = "Data/Items/Group08_Armor.json";

std::optional<Data::ContentSave> Plan(const char* text, std::string& problem, const Data::LayOutJson* layOut = &DumpTwo)
{
    return Data::PlanContentSave(Armor, text, layOut, problem);
}

const char* Edited = R"({"formatVersion": 1, "group": 8, "items": [
    {"number": 0, "name": "Bronze"}, {"number": 1, "name": "Dragon 2"}, {"number": 2, "name": "Pad"},
    {"number": 5, "name": "New"}]})";
} // namespace

TEST_CASE("a save to the game's own files writes the whole text there [table save]")
{
    MemoryContent content({{"Data/Tables.json", Tables}, {Armor, Base}});
    std::string problem;
    const std::optional<Data::ContentSave> save = Plan(Edited, problem);
    REQUIRE(save);
    CHECK(save->file.generic_string() == Armor);
    CHECK(save->current == std::string(Base));
    CHECK(save->text == std::string(Edited));
}

TEST_CASE("a save to a mount keeps only the entries that differ from the copies under it [table save]")
{
    MemoryContent content({{"Data/Tables.json", Tables}, {Armor, Base}});
    const SavingTo saving("Override");
    std::string problem;
    const std::optional<Data::ContentSave> save = Plan(Edited, problem);
    REQUIRE(save);
    CHECK(save->file.generic_string() == "Override/Data/Items/Group08_Armor.json");
    CHECK_FALSE(save->current);
    REQUIRE(save->text);
    const OrderedJson part = OrderedJson::parse(*save->text);
    CHECK(Numbers(part) == std::vector<int>{1, 5});
    CHECK(part["group"] == 8);
    // Laid out by the format's own layout.
    CHECK(*save->text == part.dump(2));
}

TEST_CASE("a mount's copy that would hold nothing new goes [table save]")
{
    MemoryContent content({{"Data/Tables.json", Tables},
                           {Armor, Base},
                           {"Override/Data/Items/Group08_Armor.json",
                            R"({"formatVersion": 1, "group": 8, "items": [{"number": 1, "name": "Dragon 2"}]})"}});
    const SavingTo saving("override");
    std::string problem;
    const std::optional<Data::ContentSave> save = Plan(Base, problem);
    REQUIRE(save);
    CHECK(save->file.generic_string() == "Override/Data/Items/Group08_Armor.json");
    CHECK(save->current);
    CHECK_FALSE(save->text);
}

TEST_CASE("a save that can't be kept in its layer is refused, with the reason [table save]")
{
    std::string problem;
    SUBCASE("an entry of a copy under it left out")
    {
        MemoryContent content({{"Data/Tables.json", Tables}, {Armor, Base}});
        const SavingTo saving("Override");
        CHECK_FALSE(Plan(R"({"formatVersion": 1, "group": 8, "items": [{"number": 0, "name": "Bronze"}]})", problem));
        CHECK(problem.find("entry number 1 is left out") != std::string::npos);
    }
    SUBCASE("a copy over the save layer")
    {
        MemoryContent content({{"Data/Tables.json", Tables},
                               {Armor, Base},
                               {"Override/Data/Items/Group08_Armor.json", R"({"formatVersion": 1, "items": []})"}});
        CHECK_FALSE(Plan(Edited, problem));
        CHECK(problem.find("Override/Data/Items/Group08_Armor.json lies over") != std::string::npos);
    }
    SUBCASE("a save layer that is not mounted")
    {
        MemoryContent content({{"Data/Tables.json", Tables}, {Armor, Base}});
        const SavingTo saving("Mod");
        CHECK_FALSE(Plan(Edited, problem));
        CHECK(problem.find("\"Mod\" is not a mount over it") != std::string::npos);
    }
    SUBCASE("part of a table with no layout for it")
    {
        MemoryContent content({{"Data/Tables.json", Tables}, {Armor, Base}});
        const SavingTo saving("Override");
        CHECK_FALSE(Plan(Edited, problem, nullptr));
        CHECK(problem.find("no layout") != std::string::npos);
    }
}

TEST_CASE("a file that is no table is saved to a mount whole, or not at all when it is the same [table save]")
{
    const char* stats = "Data/Items/Stats/ItemStats.json";
    MemoryContent content({{"Data/Tables.json", Tables}, {stats, "\xEF\xBB\xBF{\"a\": 1}"}});
    const SavingTo saving("Override");
    std::string problem;
    const std::optional<Data::ContentSave> same = Data::PlanContentSave(stats, R"({"a": 1})", nullptr, problem);
    REQUIRE(same);
    CHECK_FALSE(same->text);
    const std::optional<Data::ContentSave> changed = Data::PlanContentSave(stats, R"({"a": 2})", nullptr, problem);
    REQUIRE(changed);
    CHECK(changed->file.generic_string() == "Override/Data/Items/Stats/ItemStats.json");
    CHECK(changed->text == std::string(R"({"a": 2})"));
}

namespace
{
// A folder of its own, worked in while it lives: content read from disk, as the editor reads and saves it.
class InTemporaryFolder
{
public:
    InTemporaryFolder()
        : m_previous(std::filesystem::current_path()),
          m_folder(std::filesystem::temp_directory_path() / "mu_table_save_test")
    {
        std::filesystem::remove_all(m_folder);
        std::filesystem::create_directories(m_folder);
        std::filesystem::current_path(m_folder);
        Content::Close();
        Content::SetMounts(Content::DefaultMounts());
    }
    ~InTemporaryFolder()
    {
        std::filesystem::current_path(m_previous);
        std::error_code ignored;
        std::filesystem::remove_all(m_folder, ignored);
        Content::Refresh();
    }
    InTemporaryFolder(const InTemporaryFolder&) = delete;
    InTemporaryFolder& operator=(const InTemporaryFolder&) = delete;

private:
    std::filesystem::path m_previous;
    std::filesystem::path m_folder;
};

void Put(const std::filesystem::path& path, std::string_view text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string Get(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::vector<Data::Items::ItemDefinition> LoadPotions()
{
    Data::Items::ItemDataLoadResult loaded = Data::Items::LoadItemDataDirectory(Data::Items::GetItemDataDirectory());
    return std::move(loaded.items);
}

Data::Items::ItemDataSaveResult SavePotions(std::span<const Data::Items::ItemDefinition> items,
                                            std::vector<Data::Items::ItemDataIssue>& issues)
{
    return Data::Items::WriteItemAndModelDataDirectories(Data::Items::GetItemDataDirectory(), items,
                                                         Data::Items::ItemModelSave{}, issues);
}

Data::Items::ItemDefinition& Numbered(std::vector<Data::Items::ItemDefinition>& items, int number)
{
    const auto found = std::ranges::find_if(items, [&](const Data::Items::ItemDefinition& item)
                                            { return item.group == 14 && item.number == number; });
    REQUIRE(found != items.end());
    return *found;
}
} // namespace

TEST_CASE("the item editor's save keeps a fork's changes in its mount and the game's files as they were [table save]")
{
    const InTemporaryFolder folder;
    Put("Data/Tables.json", Tables);
    Put("Data/Items/Group14_Potion.json",
        R"({"formatVersion": 1, "group": 14, "items": [{"number": 0, "name": {"en": "Apple"}, "width": 1, "height": 1},
            {"number": 1, "name": {"en": "Pear"}, "width": 1, "height": 1}]})");
    const std::filesystem::path shipped = "Data/Items/Group14_Potion.json";
    const std::filesystem::path forked = "Override/Data/Items/Group14_Potion.json";
    std::vector<Data::Items::ItemDataIssue> issues;

    // The game's own files in the writer's layout, as a shipped client has them.
    std::vector<Data::Items::ItemDefinition> items = LoadPotions();
    REQUIRE(SavePotions(items, issues) == Data::Items::ItemDataSaveResult::Saved);
    const std::string shippedText = Get(shipped);

    const SavingTo saving("Override");
    items = LoadPotions();
    Numbered(items, 1).width = 2;
    REQUIRE(SavePotions(items, issues) == Data::Items::ItemDataSaveResult::Saved);
    CHECK(Get(shipped) == shippedText);
    REQUIRE(std::filesystem::exists(forked));
    CHECK(Numbers(OrderedJson::parse(Get(forked))) == std::vector<int>{1});
    // The groups it did not change get no copy in the mount.
    CHECK_FALSE(std::filesystem::exists("Override/Data/Items/Group00_Sword.json"));

    items = LoadPotions();
    CHECK(Numbered(items, 1).width == 2);
    Numbered(items, 1).width = 1;
    REQUIRE(SavePotions(items, issues) == Data::Items::ItemDataSaveResult::Saved);
    CHECK_FALSE(std::filesystem::exists(forked));

    items = LoadPotions();
    std::erase_if(items, [](const Data::Items::ItemDefinition& item) { return item.group == 14 && item.number == 0; });
    CHECK(SavePotions(items, issues) == Data::Items::ItemDataSaveResult::InvalidData);
    CHECK(Get(shipped) == shippedText);
}
