#pragma once

#include <chrono>
#include <optional>

namespace GameLogic::Automation
{

// Tells the helper when the server has gone quiet after it attacked. While the connection stalls the client
// still plays every attack locally, but nothing reaches the server; when the connection recovers the whole
// backlog arrives in one burst, and the server's attack speed check drops most of it. The player sees the
// skill animate over and over and the monsters take no damage. The server answers every accepted attack (at
// least with the skill animation it sends to the attacker too), so an attack with no packet at all coming back
// for a while means the connection is stalled, and further attacks only grow the burst.
class ServerReplyWatch
{
public:
    using Clock = std::chrono::steady_clock;

    // How long an attack may go without any packet from the server before the helper holds its attacks.
    static constexpr auto Patience = std::chrono::milliseconds(1500);
    // While holding, one attack is let through this often, so a server which really has nothing to say
    // (and so no packet to clear the hold) never stops the helper for good.
    static constexpr auto ProbeInterval = std::chrono::seconds(5);

    // Any packet from the game server.
    void OnServerPacket(Clock::time_point now);

    // The helper sent an attack.
    void OnAttackSent(Clock::time_point now);

    // Whether the helper should not attack now.
    bool ShouldHold(Clock::time_point now) const;

    void Reset();

private:
    std::optional<Clock::time_point> m_unansweredSince;
    Clock::time_point m_lastAttackAt{};
};

} // namespace GameLogic::Automation
