#include "stdafx.h"
#include "GameLogic/Automation/ServerReplyWatch.h"

namespace GameLogic::Automation
{

void ServerReplyWatch::OnServerPacket(Clock::time_point /*now*/)
{
    m_unansweredSince.reset();
}

void ServerReplyWatch::OnAttackSent(Clock::time_point now)
{
    if (!m_unansweredSince)
    {
        m_unansweredSince = now;
    }

    m_lastAttackAt = now;
}

bool ServerReplyWatch::ShouldHold(Clock::time_point now) const
{
    if (!m_unansweredSince || now - *m_unansweredSince < Patience)
    {
        return false;
    }

    return now - m_lastAttackAt < ProbeInterval;
}

void ServerReplyWatch::Reset()
{
    m_unansweredSince.reset();
}

} // namespace GameLogic::Automation
