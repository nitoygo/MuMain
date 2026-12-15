#include "stdafx.h"

#include "doctest.h"

#include "ClientDataScope.h"

#include "Core/Globals/_enum.h"
#include "Data/DataHandler/ItemData/ItemDataHandler.h"
#include "Data/DataHandler/SkillData/SkillStorage.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"
#include "Data/GameData/ItemData/ItemDatabase.h"
#include "UI/HUD/Skills/SkillDamageLine.h"

#include <array>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace
{
using UI::Skills::Tooltip::ChooseDamageLine;
using UI::Skills::Tooltip::DamageLine;

const std::filesystem::path ClientDirectory = std::filesystem::path(MU_TEST_DATA_DIR).parent_path();

using ClassSet = std::array<bool, MAX_CLASS>;

// The wizardry skills a Magic Gladiator learns.
constexpr int MagicGladiatorWizardrySkills = 26;
// Falling Slash, Cyclone, Slash and Fire Breath for the Dark Wizard, Fire Breath for the Summoner.
constexpr int PhysicalSkillsFromItems = 5;

// A skill whose tooltip shows another damage line for a class than the class's own line.
struct LineChange
{
    int skill;
    int heroClass;
    SkillDamageType damageType;
    // The class gets the skill from an item only: it doesn't learn it.
    bool fromItem;
};

ClassSet ClassesThatLearn(const SKILL_ATTRIBUTE& skill)
{
    ClassSet classes{};
    for (int heroClass = CLASS_START; heroClass < MAX_CLASS; ++heroClass)
    {
        classes[heroClass] = skill.RequireClass[heroClass] != 0;
    }
    return classes;
}

// The classes that can use an item giving `skill` (a weapon, the Dinorant).
ClassSet ClassesWithItemOf(int skill, std::span<const Data::Items::ItemDefinition> items)
{
    ClassSet classes{};
    for (const Data::Items::ItemDefinition& item : items)
    {
        if (!item.Exists() || item.skill != skill)
        {
            continue;
        }
        for (int heroClass = CLASS_START; heroClass < MAX_CLASS; ++heroClass)
        {
            classes[heroClass] = classes[heroClass] || item.classRequirements[heroClass] != 0;
        }
    }
    return classes;
}

// Before the damage types, the tooltip chose the damage line by the hero's class for every skill: the line a skill of
// no damage type gets. The changes of the shipped data against that, for every class that learns a skill or can use
// an item that gives it.
std::vector<LineChange> ShippedLineChanges()
{
    const Data::Skills::SkillsLoadResult loaded = Data::Skills::LoadSkillsFile(Data::Skills::GetSkillsFile());
    REQUIRE_FALSE(Data::Items::HasFatal(loaded.issues));
    std::string error;
    REQUIRE_MESSAGE(g_ItemDataHandler.Load(error), error);
    const std::span<const Data::Items::ItemDefinition> items = g_ItemDatabase.GetAllSlots();

    std::vector<LineChange> changes;
    for (const Data::Skills::SkillDefinition& skill : loaded.skills)
    {
        const auto damageType = static_cast<SkillDamageType>(skill.attribute.DamageType);
        const ClassSet learn = ClassesThatLearn(skill.attribute);
        const ClassSet withItem = ClassesWithItemOf(skill.number, items);
        for (int heroClass = CLASS_START; heroClass < MAX_CLASS; ++heroClass)
        {
            if (!learn[heroClass] && !withItem[heroClass])
            {
                continue;
            }
            if (ChooseDamageLine(damageType, heroClass) != ChooseDamageLine(SkillDamageType::None, heroClass))
            {
                changes.push_back({skill.number, heroClass, damageType, !learn[heroClass]});
            }
        }
    }
    return changes;
}
} // namespace

// The tooltip now shows the damage the server computes in two cases, and changes nowhere else:
// - the Magic Gladiator's wizardry skills (its spells, their strengtheners, the staff passives, Mana Rays and the
//   Doppelganger's self explosion) show its wizardry damage instead of its attack damage;
// - the physical skills the Dark Wizard and the Summoner get from an item (the slashes of early weapons, the
//   Dinorant's Fire Breath) show their attack damage instead of their wizardry damage.
TEST_CASE("Skills.json: the shipped damage types change only the lines the server computes otherwise")
{
    ClientDataScope client(ClientDirectory);
    int magicGladiatorWizardry = 0;
    int physicalFromItem = 0;
    for (const LineChange& change : ShippedLineChanges())
    {
        const bool isMagicGladiatorWizardry =
            change.heroClass == CLASS_DARK && change.damageType == SkillDamageType::Wizardry;
        const bool isPhysicalFromItem = change.fromItem && change.damageType == SkillDamageType::Physical &&
                                        (change.heroClass == CLASS_WIZARD || change.heroClass == CLASS_SUMMONER);
        CHECK_MESSAGE((isMagicGladiatorWizardry || isPhysicalFromItem),
                      "skill " << change.skill << ", class " << change.heroClass);
        magicGladiatorWizardry += isMagicGladiatorWizardry ? 1 : 0;
        physicalFromItem += isPhysicalFromItem ? 1 : 0;
    }
    CHECK(magicGladiatorWizardry == MagicGladiatorWizardrySkills);
    CHECK(physicalFromItem == PhysicalSkillsFromItems);
}
