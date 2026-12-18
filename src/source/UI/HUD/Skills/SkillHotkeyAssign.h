#pragma once

// Binds a skill to a hotkey (1-0) with a pointer that has no right button and a HUD without a keyboard: the left
// button held on a skill of the skill list arms it, and a click on one of the digit buttons the list then shows binds
// it -- what Ctrl and a digit do over the hovered skill. Only the timing and the state live here; CSkillList feeds it
// the presses and does the binding.

#include <cstdint>

namespace UI::Skills
{
// How long the button stays down on a skill before it is armed.
inline constexpr std::uint64_t HotkeyAssignHoldMs = 500;

class HotkeyAssign
{
public:
    static constexpr int NoSkill = -1;

    // The left button went down on a skill of the list.
    void Press(int skillIndex, std::uint64_t nowMs);
    // The pointer left the skill: its press can no longer arm it. A press that armed it already still swallows its
    // click.
    void Leave();
    // Every frame: arms the pressed skill once it was held for HotkeyAssignHoldMs.
    void Update(std::uint64_t nowMs);
    // For the click that ends a press: false when that press armed the skill, so the click must
    // not also pick it as the current skill.
    [[nodiscard]] bool TakeClick();

    // The skill waiting for a digit, or NoSkill.
    [[nodiscard]] int Armed() const;
    void Disarm();

private:
    int m_PressedSkill = NoSkill;
    std::uint64_t m_PressedAtMs = 0;
    // The current press armed its skill (its click is swallowed).
    bool m_PressArmed = false;
    int m_ArmedSkill = NoSkill;
};
} // namespace UI::Skills
