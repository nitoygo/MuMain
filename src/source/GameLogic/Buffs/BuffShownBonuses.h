#pragma once

class Buff;

// What the hero's owner buffs add to the damage and defense lines of the character window (Data/Buffs/Buffs.json,
// docs/buff-data.md). Today only the Elf Soldier's buff (number 3) has these power-ups.
namespace GameLogic::Buffs
{
// OpenMU's final defense is half of its base defense, and the character window shows the base defense
// (OpenMU's BuffItems.cs says so for the Scroll of Defense), so one point of defenseFinal is two shown points.
constexpr int ShownDefensePerFinalDefense = 2;

struct ShownBuffBonuses
{
    // greaterDamageBonus: OpenMU adds it to every hit after the damage type's own formula, so the window adds it to
    // the physical, wizardry and curse ranges alike.
    int damage = 0;
    // defenseFinal on the shown (base) defense's scale. OpenMU adds it after every multiplier, so the window adds it
    // after the ring's and the full set's percentages, which must not scale it.
    int defense = 0;
};

// A damage line of the character window: its range, and the bracket a book adds (its percentage of the maximum).
struct ShownDamageLine
{
    int min = 0;
    int max = 0;
    int bracket = 0;
};

// Adds the buffs' damage to a range that already has its percentages (Berserker, pets) in. The damage is flat, so
// nothing scales it: the bracket is `bracketPercent` of the maximum from before the bonus.
ShownDamageLine AddShownDamageBonus(int min, int max, float bracketPercent, const ShownBuffBonuses& bonuses);

// The bonuses of the owner buffs in `buffs` (a character's m_BuffMap) with the hero's attributes.
ShownBuffBonuses GetShownBuffBonuses(const Buff& buffs);

// The same over the hero's buffs; nothing without a hero.
ShownBuffBonuses GetHeroShownBuffBonuses();
} // namespace GameLogic::Buffs
