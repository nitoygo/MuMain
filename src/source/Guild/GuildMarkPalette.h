#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>

// The 16 colours of a guild mark's 8 x 8 cells (MARK_t::Mark), as ::CreateGuildMark() builds the
// emblem texture with blend = true: index 0 transparent, 1..15 opaque.
namespace Guild::MarkPalette
{
constexpr int CellCount = 64; // 8 x 8, row by row
constexpr int ColorCount = 16;

// The cell colour as an RCSS colour ("#rrggbbaa"); an index outside 0..15 is transparent.
std::string CellColor(int paletteIndex);

// The emblem's RGBA8 pixels, row by row from the top; a cell outside 0..15 is transparent.
std::array<std::uint8_t, CellCount * 4> MarkPixels(std::span<const std::uint8_t, CellCount> cells);

} // namespace Guild::MarkPalette
