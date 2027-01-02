//////////////////////////////////////////////////////////////////////////
//  UIGateKeeper.cpp
//////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "Network/ServerCommands.h"
#include "UIGateKeeper.h"

#include "Network/Server/WSclient.h"

CUIGateKeeper::CUIGateKeeper()
{
    m_bPublic = false;
    m_byType = TOUCH_TYPE_NONE;
    m_nEntranceFee = 0;
    m_iAddEntranceFee = 0;
    m_iMaxEnteranceFee = 0;

    m_iViewEntranceFee = m_nEntranceFee;
}

CUIGateKeeper::~CUIGateKeeper() {}

void CUIGateKeeper::SendPublicSetting()
{
    Network::GameServer::SendCastleSiegeHuntingZoneEntranceSetting(m_bPublic ^ true);
}

void CUIGateKeeper::SendEnteranceFee()
{
    Network::GameServer::SendCastleSiegeTaxChangeRequest(CastleSiegeTaxType::HuntingZoneEntranceFee,
                                                         m_iViewEntranceFee);
}

void CUIGateKeeper::EnteranceFeeUp()
{
    m_iViewEntranceFee += m_iAddEntranceFee;
    if (m_iViewEntranceFee > m_iMaxEnteranceFee)
    {
        m_iViewEntranceFee = m_iMaxEnteranceFee;
    }
}

void CUIGateKeeper::EnteranceFeeDown()
{
    m_iViewEntranceFee -= m_iAddEntranceFee;
    if (m_iViewEntranceFee < 0)
    {
        m_iViewEntranceFee = 0;
    }
}

void CUIGateKeeper::SendEnter()
{
    Network::GameServer::SendCastleSiegeHuntingZoneEnterRequest(m_iViewEntranceFee);
}