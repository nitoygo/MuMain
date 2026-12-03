#pragma once

#include <cstdint>

// The wall clock a few effect moves read, in milliseconds: timeGetTime.
namespace Render::Effects::Clock
{
std::uint32_t Now();

// Tests set their own clock; nullptr goes back to timeGetTime.
void Set(std::uint32_t (*clock)());
} // namespace Render::Effects::Clock
