#include "doctest.h"

#include "GameLogic/Combat/TargetedSkillThrottle.h"

using GameLogic::Combat::TargetedSkillThrottle;

namespace
{
constexpr int Slash = 23;
constexpr int DeathStab = 43;
} // namespace

TEST_CASE("The next skill of a combo is sent however soon it follows [gamelogic][combat]")
{
    TargetedSkillThrottle throttle;
    CHECK(throttle.TrySend(Slash, 1000));
    CHECK(throttle.TrySend(DeathStab, 1190));
    CHECK(throttle.TrySend(Slash, 1380));
}

TEST_CASE("The same skill is sent again only after the repeat time [gamelogic][combat]")
{
    TargetedSkillThrottle throttle;
    CHECK(throttle.TrySend(DeathStab, 1000));
    CHECK_FALSE(throttle.TrySend(DeathStab, 1300));
    CHECK(throttle.TrySend(DeathStab, 1301));
}

TEST_CASE("The throttle works across the wrap-around of the tick counter [gamelogic][combat]")
{
    TargetedSkillThrottle throttle;
    CHECK(throttle.TrySend(DeathStab, 0xFFFFFFF0u));
    CHECK_FALSE(throttle.TrySend(DeathStab, 0x10u));
    CHECK(throttle.TrySend(DeathStab, 0x200u));
}
