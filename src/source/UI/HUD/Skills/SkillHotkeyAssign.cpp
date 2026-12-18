#include "UI/HUD/Skills/SkillHotkeyAssign.h"

namespace UI::Skills
{
void HotkeyAssign::Press(int skillIndex, std::uint64_t nowMs)
{
    m_PressedSkill = skillIndex;
    m_PressedAtMs = nowMs;
    m_PressArmed = false;
}

void HotkeyAssign::Leave()
{
    // A press that already armed its skill keeps swallowing its click: the pointer may leave and come back on the way.
    if (!m_PressArmed)
        m_PressedSkill = NoSkill;
}

void HotkeyAssign::Update(std::uint64_t nowMs)
{
    if (m_PressedSkill == NoSkill || m_PressArmed)
        return;
    if (nowMs - m_PressedAtMs < HotkeyAssignHoldMs)
        return;
    m_ArmedSkill = m_PressedSkill;
    m_PressArmed = true;
}

bool HotkeyAssign::TakeClick()
{
    const bool swallow = m_PressArmed;
    m_PressedSkill = NoSkill;
    m_PressArmed = false;
    return !swallow;
}

int HotkeyAssign::Armed() const
{
    return m_ArmedSkill;
}

void HotkeyAssign::Disarm()
{
    m_ArmedSkill = NoSkill;
}
} // namespace UI::Skills
