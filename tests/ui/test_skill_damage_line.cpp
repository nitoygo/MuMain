#include <doctest.h>

#include "Core/Platform/WinCompat.h" // BYTE, used by _enum.h
#include "Core/Globals/_enum.h"
#include "UI/HUD/Skills/SkillDamageLine.h"

using UI::Skills::Tooltip::ChooseDamageLine;
using UI::Skills::Tooltip::DamageLine;

TEST_CASE("a wizardry skill shows the magical damage for every class [ui][skills]")
{
    CHECK(ChooseDamageLine(SkillDamageType::Wizardry, CLASS_DARK) == DamageLine::Magical);
    CHECK(ChooseDamageLine(SkillDamageType::Wizardry, CLASS_WIZARD) == DamageLine::Magical);
    CHECK(ChooseDamageLine(SkillDamageType::Wizardry, CLASS_SUMMONER) == DamageLine::Magical);
}

TEST_CASE("a physical skill shows the physical damage for every class [ui][skills]")
{
    CHECK(ChooseDamageLine(SkillDamageType::Physical, CLASS_DARK) == DamageLine::Physical);
    CHECK(ChooseDamageLine(SkillDamageType::Physical, CLASS_KNIGHT) == DamageLine::Physical);
    CHECK(ChooseDamageLine(SkillDamageType::Physical, CLASS_WIZARD) == DamageLine::Physical);
}

TEST_CASE("a skill of no wizardry or physical damage shows the line of the hero's class [ui][skills]")
{
    for (const SkillDamageType type : {SkillDamageType::None, SkillDamageType::Curse, SkillDamageType::Fenrir})
    {
        CHECK(ChooseDamageLine(type, CLASS_WIZARD) == DamageLine::Magical);
        CHECK(ChooseDamageLine(type, CLASS_SUMMONER) == DamageLine::Magical);
        CHECK(ChooseDamageLine(type, CLASS_KNIGHT) == DamageLine::Physical);
        CHECK(ChooseDamageLine(type, CLASS_ELF) == DamageLine::Physical);
        CHECK(ChooseDamageLine(type, CLASS_DARK) == DamageLine::Physical);
        CHECK(ChooseDamageLine(type, CLASS_DARK_LORD) == DamageLine::Physical);
        CHECK(ChooseDamageLine(type, CLASS_RAGEFIGHTER) == DamageLine::Physical);
    }
    CHECK(ChooseDamageLine(SkillDamageType::None, CLASS_UNDEFINED) == DamageLine::None);
}
