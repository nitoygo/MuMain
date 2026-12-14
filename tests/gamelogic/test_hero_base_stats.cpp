// Tests that the hero's base stats keep values above 65535, which OpenMU sends with F3 32.

#include "stdafx.h"
#include "doctest.h"

#include "Engine/Object/ZzzInventory.h"
#include "../data/HeroScope.h"

#include <limits>

namespace
{
constexpr int AboveSixteenBit = 70000;
constexpr int ItemBonus = 100;
} // namespace

TEST_CASE("the hero keeps base stats above 65535 [gamelogic][stats]")
{
    static_assert(std::numeric_limits<decltype(CHARACTER_ATTRIBUTE::Strength)>::max() > 0xFFFF);

    HeroScope hero;
    hero.Hero().Strength = AboveSixteenBit;
    hero.Hero().Dexterity = AboveSixteenBit;
    hero.Hero().Vitality = AboveSixteenBit;
    hero.Hero().Energy = AboveSixteenBit;
    hero.Hero().Charisma = AboveSixteenBit;

    CHECK(hero.Hero().Strength == AboveSixteenBit);
    CHECK(hero.Hero().Charisma == AboveSixteenBit);
}

TEST_CASE("the item requirements are compared with the full stats above 65535 [gamelogic][stats]")
{
    HeroScope hero;
    hero.Hero().Strength = AboveSixteenBit;
    hero.Hero().AddStrength = ItemBonus;
    hero.Hero().Dexterity = AboveSixteenBit;
    hero.Hero().Energy = AboveSixteenBit;
    hero.Hero().Vitality = AboveSixteenBit;
    hero.Hero().Charisma = AboveSixteenBit;

    const ItemInfoHeroStats stats = GetItemInfoHeroStats();

    CHECK(stats.strength == AboveSixteenBit + ItemBonus);
    CHECK(stats.dexterity == AboveSixteenBit);
    CHECK(stats.energy == AboveSixteenBit);
    CHECK(stats.vitality == AboveSixteenBit);
    CHECK(stats.charisma == AboveSixteenBit);
}
