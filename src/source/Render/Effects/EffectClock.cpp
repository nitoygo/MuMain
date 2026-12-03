#include "stdafx.h"

#include "EffectClock.h"

namespace
{
std::uint32_t (*g_clock)() = nullptr;
}

namespace Render::Effects::Clock
{
std::uint32_t Now()
{
    return g_clock != nullptr ? g_clock() : static_cast<std::uint32_t>(timeGetTime());
}

void Set(std::uint32_t (*clock)())
{
    g_clock = clock;
}
} // namespace Render::Effects::Clock
