#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Render::Textures
{
// A PNG decoded to RGBA8, rows top first.
struct PngImage
{
    int width = 0;
    int height = 0;
    bool hasAlpha = false;
    std::vector<std::uint8_t> rgba;
};

// Decodes a PNG of at most maxWidth x maxHeight; false with the reason in `error`.
bool DecodePng(std::span<const std::uint8_t> file, int maxWidth, int maxHeight, PngImage& image, std::string& error);
} // namespace Render::Textures
