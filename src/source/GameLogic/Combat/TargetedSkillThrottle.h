#pragma once

#include <cstdint>
#include <optional>

namespace GameLogic::Combat
{
// Keeps the client from sending the same targeted skill more than once per 300 ms. A different skill goes out at
// once: at a high attack speed a cast takes less than 300 ms, and the next skill of a combo would play its animation
// but never reach the server.
class TargetedSkillThrottle
{
public:
    static constexpr std::uint32_t RepeatMilliseconds = 300;

    // Whether `skill` may be sent at `tick` (milliseconds, may wrap around); if so, it counts as sent.
    bool TrySend(int skill, std::uint32_t tick)
    {
        if (m_lastSkill == skill && tick - m_lastTick <= RepeatMilliseconds)
        {
            return false;
        }
        m_lastSkill = skill;
        m_lastTick = tick;
        return true;
    }

private:
    std::optional<int> m_lastSkill;
    std::uint32_t m_lastTick = 0;
};
} // namespace GameLogic::Combat
