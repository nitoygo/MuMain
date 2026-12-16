#include "UI/HUD/Skills/SkillDamageLine.h"

#include "Core/Platform/WinCompat.h" // BYTE, used by _enum.h
#include "Core/Globals/_enum.h"

namespace UI::Skills::Tooltip
{
namespace
{
DamageLine LineOfClass(int heroBaseClass)
{
    switch (heroBaseClass)
    {
    case CLASS_WIZARD:
    case CLASS_SUMMONER:
        return DamageLine::Magical;
    case CLASS_KNIGHT:
    case CLASS_DARK:
    case CLASS_ELF:
    case CLASS_DARK_LORD:
    case CLASS_RAGEFIGHTER:
        return DamageLine::Physical;
    default:
        return DamageLine::None;
    }
}
} // namespace

DamageLine ChooseDamageLine(SkillDamageType damageType, int heroBaseClass)
{
    switch (damageType)
    {
    case SkillDamageType::Wizardry:
        return DamageLine::Magical;
    case SkillDamageType::Physical:
        return DamageLine::Physical;
    default:
        return LineOfClass(heroBaseClass);
    }
}
} // namespace UI::Skills::Tooltip
