#include "doctest.h"

#include "../core/ContentMemoryStorage.h"
#include "Core/Content/ContentStore.h"
#include "Data/DataHandler/ItemData/ItemJsonStorage.h"
#include "Data/DataHandler/TableFile.h"
#include "Data/GameData/Common/DataJson.h"

#include <algorithm>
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
