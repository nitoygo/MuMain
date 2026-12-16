#pragma once

#include "Core/Globals/_enum.h"

namespace Data::Skills
{
// The largest skill number: skill numbers travel as 16-bit words, and 0xFFFF is the packets' "no skill".
constexpr int MaxSkillNumber = 0xFFFE;

// The skill a character learns for a skill number. Nova's charge (AT_SKILL_NOVA_BEGIN) is no skill of its own: a
// character learns Nova (AT_SKILL_NOVA), and its skill list holds that number for both.
constexpr int GetLearnedSkill(int skill)
{
    return skill == AT_SKILL_NOVA_BEGIN ? static_cast<int>(AT_SKILL_NOVA) : skill;
}
} // namespace Data::Skills
