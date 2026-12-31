#include <doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>

#include "Guild/GuildMarkPalette.h"

TEST_CASE("guild mark cells use CreateGuildMark's palette, index 0 transparent [ui][guild]")
{
    using Guild::MarkPalette::CellColor;
    CHECK(CellColor(0) == "#00000000");
    CHECK(CellColor(1) == "#000000ff");
    CHECK(CellColor(3) == "#ffffffff");
    CHECK(CellColor(4) == "#ff0000ff");
    CHECK(CellColor(11) == "#0080ffff");
    CHECK(CellColor(15) == "#ff0080ff");
    CHECK(CellColor(16) == "#00000000");
    CHECK(CellColor(-1) == "#00000000");
}

TEST_CASE("a guild mark's pixels are its cells' colours, row by row, index 0 transparent [ui][guild]")
{
    using namespace Guild::MarkPalette;
    std::array<std::uint8_t, CellCount> cells{};
    cells[1] = 4;
    cells[8] = 11;
    cells[63] = 16;
    const auto pixels = MarkPixels(cells);
    const auto pixel = [&pixels](std::size_t cell)
    {
        std::array<std::uint8_t, 4> rgba{};
        std::copy_n(pixels.begin() + static_cast<std::ptrdiff_t>(cell * 4), 4, rgba.begin());
        return rgba;
    };
    CHECK(pixel(0) == std::array<std::uint8_t, 4>{0, 0, 0, 0});
    CHECK(pixel(1) == std::array<std::uint8_t, 4>{255, 0, 0, 255});
    CHECK(pixel(8) == std::array<std::uint8_t, 4>{0, 128, 255, 255});
    CHECK(pixel(63) == std::array<std::uint8_t, 4>{0, 0, 0, 0});
}
