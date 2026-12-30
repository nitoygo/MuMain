#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

// Upscaled art: an OZJ or OZT file whose image is 2 or 4 times the size the
// game was written against. Such a file starts with 'M' 'U' 'X' and the scale,
// in the first 4 bytes, which no loader reads (an original file repeats the
// start of its JPEG or TGA data there). The game uploads the whole image but
// keeps working with the original size, so terrain UVs, sprite sizes and UI
// coordinates stay valid. The loader accepts a marked image up to the scale
// times the largest original (CGlobalBitmap's MAX_WIDTH x MAX_HEIGHT, 1024 px).
//
// A standard image (.jpg, .png) says its scale in the format's own text metadata, which every reader skips: a JPEG
// comment segment (COM) "MU-Scale=2", a PNG text chunk (tEXt) with keyword "MU-Scale" and text "2". Either comes
// before the image data (JPEG's SOS, PNG's IDAT), as the encoders write metadata.
namespace Render::Textures::Upscale
{
inline constexpr std::size_t MarkerSize = 4;
inline constexpr int NoScale = 1;
// The key of the scale in a standard image's metadata.
inline constexpr std::string_view ScaleKey = "MU-Scale";

// The scale in the marker of a file: 2 or 4 for a marked file, 1 for any other.
// Needs no image size, so the loader can widen its size limit before it reads
// the image.
int ReadMarkedScale(std::span<const std::uint8_t> file);

// The scale of the image in a file: 2 or 4 for a marked file, 1 for any other.
// Also 1 when the texture is smaller than the scale, as it then has no
// original size.
int ReadScale(std::span<const std::uint8_t> file, int textureWidth, int textureHeight);

// The scale a plain JPEG's comment segment says (before its image data): 2 or 4, else 1.
int ReadJpegScale(std::span<const std::uint8_t> jpeg);

// The scale a PNG's text chunk says (before its image data): 2 or 4, else 1.
int ReadPngScale(std::span<const std::uint8_t> png);

// `scale` for a texture of this size, or 1 when the texture is smaller than the scale (it has no original size).
int ScaleFor(int scale, int textureWidth, int textureHeight);

// An upscaled image brought back to the original size, each pixel the average
// of a scale x scale block. For a texture the game draws on through its pixels,
// which are laid out for the original size. Width and height are multiples of
// the scale.
std::vector<std::uint8_t> ShrinkToOriginal(std::span<const std::uint8_t> pixels, int width, int height,
                                           int bytesPerPixel, int scale);
} // namespace Render::Textures::Upscale
