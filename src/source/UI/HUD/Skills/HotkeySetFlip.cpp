#include "UI/HUD/Skills/HotkeySetFlip.h"

namespace UI::Skills
{
void HotkeySetFlip::Toggle(int currentSkill, bool upperShown)
{
    m_flippedFor = currentSkill;
    m_upper = !upperShown;
}

std::optional<bool> HotkeySetFlip::ShownSet(int currentSkill)
{
    if (m_flippedFor && *m_flippedFor != currentSkill)
        m_flippedFor.reset();
    if (!m_flippedFor)
        return std::nullopt;
    return m_upper;
}

void HotkeySetFlip::Press(std::uint64_t nowMs)
{
    m_pressedAtMs = nowMs;
    m_pressOpenedList = false;
}

void HotkeySetFlip::Leave()
{
    m_pressedAtMs.reset();
}

bool HotkeySetFlip::HeldToOpenList(std::uint64_t nowMs)
{
    if (!m_pressedAtMs || m_pressOpenedList || nowMs - *m_pressedAtMs < HotkeySetFlipHoldMs)
        return false;
    m_pressOpenedList = true;
    return true;
}

bool HotkeySetFlip::TakeClick()
{
    const bool swallow = m_pressOpenedList;
    m_pressedAtMs.reset();
    m_pressOpenedList = false;
    return !swallow;
}

void HotkeySetFlip::OnEvent(std::string_view phase, std::uint64_t nowMs, std::optional<int> currentSkill,
                            bool upperShown)
{
    if (phase == "press")
        Press(nowMs);
    else if (phase == "leave")
        Leave();
    else if (phase == "click" && TakeClick() && currentSkill)
        Toggle(*currentSkill, upperShown);
}
} // namespace UI::Skills
