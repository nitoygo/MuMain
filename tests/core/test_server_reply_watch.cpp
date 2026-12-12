// doctest unit tests for the helper's watch on server answers: attacks are held while the server stays silent
// after an attack, and resume on the first packet.
//
// Run: ctest --test-dir <build directory> --build-config Release -R "\[core\]\[automation\]"

#include "doctest.h"

#include "GameLogic/Automation/ServerReplyWatch.h"

using GameLogic::Automation::ServerReplyWatch;
using namespace std::chrono_literals;

namespace
{
const ServerReplyWatch::Clock::time_point Start{std::chrono::seconds(1000)};
}

TEST_CASE("A quiet server alone does not hold the helper [core][automation]")
{
    ServerReplyWatch watch;
    CHECK_FALSE(watch.ShouldHold(Start));
    CHECK_FALSE(watch.ShouldHold(Start + 60s));
}

TEST_CASE("An attack answered in time never holds [core][automation]")
{
    ServerReplyWatch watch;
    for (int i = 0; i < 20; ++i)
    {
        const auto at = Start + i * 545ms;
        watch.OnAttackSent(at);
        watch.OnServerPacket(at + 80ms);
        CHECK_FALSE(watch.ShouldHold(at + 545ms));
    }
}

TEST_CASE("Attacks are held once an attack goes unanswered for a while [core][automation]")
{
    ServerReplyWatch watch;
    watch.OnAttackSent(Start);
    CHECK_FALSE(watch.ShouldHold(Start + 545ms));
    watch.OnAttackSent(Start + 545ms);
    watch.OnAttackSent(Start + 1090ms);
    CHECK_FALSE(watch.ShouldHold(Start + 1400ms));
    CHECK(watch.ShouldHold(Start + ServerReplyWatch::Patience));
    CHECK(watch.ShouldHold(Start + 5s));
}

TEST_CASE("The first packet after the stall releases the hold [core][automation]")
{
    ServerReplyWatch watch;
    watch.OnAttackSent(Start);
    REQUIRE(watch.ShouldHold(Start + 2s));
    watch.OnServerPacket(Start + 12s);
    CHECK_FALSE(watch.ShouldHold(Start + 12s));
}

TEST_CASE("A long stall lets one probe attack through now and then [core][automation]")
{
    ServerReplyWatch watch;
    auto lastAttack = Start + 1090ms;
    watch.OnAttackSent(Start);
    watch.OnAttackSent(Start + 545ms);
    watch.OnAttackSent(lastAttack);

    // Over a 30 s stall the helper sends a handful of attacks instead of one every 545 ms.
    int sent = 3;
    for (auto now = lastAttack; now < Start + 30s; now += 100ms)
    {
        if (!watch.ShouldHold(now) && now - lastAttack >= 545ms)
        {
            watch.OnAttackSent(now);
            lastAttack = now;
            ++sent;
        }
    }

    CHECK(sent <= 10);
    CHECK(sent >= 5);
}

TEST_CASE("Reset forgets an unanswered attack [core][automation]")
{
    ServerReplyWatch watch;
    watch.OnAttackSent(Start);
    watch.Reset();
    CHECK_FALSE(watch.ShouldHold(Start + 3s));
}
