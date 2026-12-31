#include "stdafx.h"
#include "Guild/GuildMarkTexture.h"

#include <algorithm>
#include <array>
#include <map>
#include <string>

#include "Render/Sprites/GlobalBitmap.h"

namespace
{
constexpr int MarkSide = 8;

using MarkCells = std::array<std::uint8_t, Guild::MarkPalette::CellCount>;

std::wstring TextureName(const MarkCells& cells)
{
    static constexpr wchar_t Digits[] = L"0123456789abcdef";
    std::wstring name = L"Interface\\guild.tga#";
    for (const std::uint8_t cell : cells)
        name += Digits[cell & 0x0f];
    return name;
}
} // namespace

std::uint32_t Guild::MarkTexture(std::span<const std::uint8_t, MarkPalette::CellCount> cells)
{
    static std::map<MarkCells, std::uint32_t> textures;

    MarkCells key;
    std::copy(cells.begin(), cells.end(), key.begin());
    if (const auto known = textures.find(key); known != textures.end())
        return known->second;

    const auto pixels = MarkPalette::MarkPixels(cells);
    const std::uint32_t texture = Bitmaps.LoadImagePixels(TextureName(key), pixels, MarkSide, MarkSide, true);
    if (texture != BITMAP_UNKNOWN)
        textures.emplace(key, texture);
    return texture;
}
