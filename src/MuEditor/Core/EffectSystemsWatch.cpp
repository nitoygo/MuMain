#include "stdafx.h"

#ifdef _EDITOR

#include "EffectSystemsWatch.h"

#include "Core/Utilities/Log/MuLogger.h"
#include "Render/Effects/Systems/GameSystems.h"

#include <string>

void EffectSystemsWatch::Update()
{
    const auto now = std::chrono::steady_clock::now();
    if (m_looked && now - m_lastLook < Interval)
    {
        return;
    }
    m_lastLook = now;
    Core::Files::FileStamp stamp = Core::Files::StampFiles(Render::Effects::Systems::GameSystemFileRoots());
    if (!m_looked)
    {
        m_stamp = std::move(stamp);
        m_looked = true;
        return;
    }
    if (stamp == m_stamp)
    {
        return;
    }
    // A save that fails to load is noted too: the next change, not the next look, tries again.
    m_stamp = std::move(stamp);
    std::string error;
    if (Render::Effects::Systems::ReloadGameSystems(error))
    {
        MU_LOG_INFO(mu::log::Get("data"), "Effect system files changed: reloaded");
    }
}

#endif // _EDITOR
