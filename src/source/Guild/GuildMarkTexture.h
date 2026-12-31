#pragma once

#include <cstdint>
#include <span>

#include "Guild/GuildMarkPalette.h"

namespace Guild
{
// The texture of the emblem with these cells (MARK_t::Mark); BITMAP_UNKNOWN when it cannot be made. Every emblem has
// its own: a frame uploads its textures before it draws, so emblems sharing one would all show the last one written.
std::uint32_t MarkTexture(std::span<const std::uint8_t, MarkPalette::CellCount> cells);
} // namespace Guild
