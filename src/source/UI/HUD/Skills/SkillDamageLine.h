#pragma once

#include "Data/GameData/SkillData/SkillStructs.h"

// Which damage line a skill's tooltip shows, free of any game state so it can be unit-tested.
namespace UI::Skills::Tooltip
{
enum class DamageLine
{
    None,
    // The hero's wizardry damage with the skill's (and, for the Summoner's curses, the curse damage).
    Magical,
    // The hero's attack damage with the skill's.
    Physical,
};

// The line for a skill of `damageType` used by a hero of `heroBaseClass` (a CLASS_TYPE). A wizardry or physical skill
// shows its own kind of damage for every class. Any other skill shows the line of the hero's class, as the original
// client did for every skill: magical for the Dark Wizard and the Summoner, physical for the other classes.
DamageLine ChooseDamageLine(SkillDamageType damageType, int heroBaseClass);
} // namespace UI::Skills::Tooltip
