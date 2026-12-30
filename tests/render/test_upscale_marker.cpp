#include <cstdint>
#include <string_view>
#include <vector>

#include <doctest.h>

#include "Render/Textures/UpscaleMarker.h"

namespace
{
namespace Upscale = Render::Textures::Upscale;

constexpr int TextureSize = 256;

std::vector<std::uint8_t> MarkedFile(std::uint8_t scale)
{
    return {'M', 'U', 'X', scale, 0, 0, 0, 0};
}

int ReadScale(const std::vector<std::uint8_t>& file, int textureSize = TextureSize)
{
    return Upscale::ReadScale(file, textureSize, textureSize);
}
} // namespace

TEST_CASE("a marked file has the scale of its marker [render][upscale_marker]")
{
    CHECK(ReadScale(MarkedFile(2)) == 2);
    CHECK(ReadScale(MarkedFile(4)) == 4);
}

TEST_CASE("an original file has no scale [render][upscale_marker]")
{
    // An original OZJ file starts with the start of its JPEG data.
    CHECK(ReadScale({0xFF, 0xD8, 0xFF, 0xE0, 0, 0, 0, 0}) == Upscale::NoScale);
    // An original OZT file starts with the start of its TGA header.
    CHECK(ReadScale({0, 0, 2, 0, 0, 0, 0, 0}) == Upscale::NoScale);
}

TEST_CASE("a marker with another scale is ignored [render][upscale_marker]")
{
    CHECK(ReadScale(MarkedFile(0)) == Upscale::NoScale);
    CHECK(ReadScale(MarkedFile(1)) == Upscale::NoScale);
    CHECK(ReadScale(MarkedFile(3)) == Upscale::NoScale);
    CHECK(ReadScale(MarkedFile(8)) == Upscale::NoScale);
}

TEST_CASE("a file shorter than the marker has no scale [render][upscale_marker]")
{
    CHECK(ReadScale({}) == Upscale::NoScale);
    CHECK(ReadScale({'M', 'U', 'X'}) == Upscale::NoScale);
}

TEST_CASE("a texture smaller than the scale has no scale [render][upscale_marker]")
{
    CHECK(ReadScale(MarkedFile(4), 2) == Upscale::NoScale);
    CHECK(ReadScale(MarkedFile(4), 4) == 4);
}

TEST_CASE("an upscaled image shrinks to the average of each block [render][upscale_marker]")
{
    // 4x2 RGB at scale 2: two blocks of 2x2 pixels.
    const std::vector<std::uint8_t> pixels{
        0, 10, 20, 4,  10, 20, /**/ 100, 0, 255, 100, 0, 255, //
        8, 10, 20, 12, 10, 20, /**/ 100, 0, 255, 104, 0, 255, //
    };

    const std::vector<std::uint8_t> original = Upscale::ShrinkToOriginal(pixels, 4, 2, 3, 2);

    CHECK(original == std::vector<std::uint8_t>{6, 10, 20, 101, 0, 255});
}

TEST_CASE("the marked scale needs no image size [render][upscale_marker]")
{
    CHECK(Upscale::ReadMarkedScale(MarkedFile(4)) == 4);
    CHECK(Upscale::ReadMarkedScale(MarkedFile(3)) == Upscale::NoScale);
    CHECK(Upscale::ReadMarkedScale(std::vector<std::uint8_t>{0xFF, 0xD8, 0xFF, 0xE0}) == Upscale::NoScale);
}

namespace
{
// SOI, an APP0 segment, a COM segment with `comment`, then SOS.
std::vector<std::uint8_t> JpegWithComment(std::string_view comment)
{
    std::vector<std::uint8_t> jpeg{0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x04, 'J', 'F'};
    const auto length = static_cast<std::uint16_t>(comment.size() + 2);
    jpeg.insert(jpeg.end(), {0xFF, 0xFE, static_cast<std::uint8_t>(length >> 8), static_cast<std::uint8_t>(length)});
    jpeg.insert(jpeg.end(), comment.begin(), comment.end());
    jpeg.insert(jpeg.end(), {0xFF, 0xDA, 0x00, 0x02});
    return jpeg;
}

void AddPngChunk(std::vector<std::uint8_t>& png, std::string_view type, std::string_view data)
{
    const auto length = static_cast<std::uint32_t>(data.size());
    png.insert(png.end(), {static_cast<std::uint8_t>(length >> 24), static_cast<std::uint8_t>(length >> 16),
                           static_cast<std::uint8_t>(length >> 8), static_cast<std::uint8_t>(length)});
    png.insert(png.end(), type.begin(), type.end());
    png.insert(png.end(), data.begin(), data.end());
    png.insert(png.end(), {0, 0, 0, 0}); // the CRC, which the scale reader does not check
}

// The signature, IHDR, a tEXt chunk with `text`, then IDAT and IEND.
std::vector<std::uint8_t> PngWithText(std::string_view text)
{
    std::vector<std::uint8_t> png{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    AddPngChunk(png, "IHDR", std::string_view("\0\0\0\2\0\0\0\2\x08\x06\0\0\0", 13));
    AddPngChunk(png, "tEXt", text);
    AddPngChunk(png, "IDAT", "x");
    AddPngChunk(png, "IEND", "");
    return png;
}

using namespace std::string_view_literals;
} // namespace

TEST_CASE("a plain JPEG has the scale its comment says [render][upscale_marker]")
{
    CHECK(Upscale::ReadJpegScale(JpegWithComment("MU-Scale=2")) == 2);
    CHECK(Upscale::ReadJpegScale(JpegWithComment("MU-Scale=4")) == 4);
}

TEST_CASE("a plain JPEG without the scale comment has no scale [render][upscale_marker]")
{
    CHECK(Upscale::ReadJpegScale(JpegWithComment("made with a camera")) == Upscale::NoScale);
    CHECK(Upscale::ReadJpegScale(JpegWithComment("MU-Scale=3")) == Upscale::NoScale);
    CHECK(Upscale::ReadJpegScale(JpegWithComment("MU-Scale=22")) == Upscale::NoScale);
    CHECK(Upscale::ReadJpegScale(JpegWithComment("MU-Scale:2")) == Upscale::NoScale);
    CHECK(Upscale::ReadJpegScale(std::vector<std::uint8_t>{0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02}) == Upscale::NoScale);
}

TEST_CASE("a cut-off or foreign file has no JPEG scale [render][upscale_marker]")
{
    std::vector<std::uint8_t> cut = JpegWithComment("MU-Scale=2");
    cut.resize(12);
    CHECK(Upscale::ReadJpegScale(cut) == Upscale::NoScale);
    CHECK(Upscale::ReadJpegScale(MarkedFile(2)) == Upscale::NoScale);
    CHECK(Upscale::ReadJpegScale({}) == Upscale::NoScale);
}

TEST_CASE("a comment after the image data is not read [render][upscale_marker]")
{
    std::vector<std::uint8_t> jpeg{0xFF, 0xD8, 0xFF, 0xDA, 0x00, 0x02, 0xFF, 0xFE, 0x00, 0x0C};
    const std::string_view comment = "MU-Scale=2";
    jpeg.insert(jpeg.end(), comment.begin(), comment.end());
    CHECK(Upscale::ReadJpegScale(jpeg) == Upscale::NoScale);
}

TEST_CASE("a PNG has the scale its text chunk says [render][upscale_marker]")
{
    CHECK(Upscale::ReadPngScale(PngWithText("MU-Scale\0"
                                            "2"sv)) == 2);
    CHECK(Upscale::ReadPngScale(PngWithText("MU-Scale\0"
                                            "4"sv)) == 4);
}

TEST_CASE("a PNG without the scale text has no scale [render][upscale_marker]")
{
    CHECK(Upscale::ReadPngScale(PngWithText("Software\0"
                                            "GIMP"sv)) == Upscale::NoScale);
    CHECK(Upscale::ReadPngScale(PngWithText("MU-Scale\0"
                                            "3"sv)) == Upscale::NoScale);
    CHECK(Upscale::ReadPngScale(PngWithText("MU-Scale=2"sv)) == Upscale::NoScale);
    std::vector<std::uint8_t> cut = PngWithText("MU-Scale\0"
                                                "2"sv);
    cut.resize(40);
    CHECK(Upscale::ReadPngScale(cut) == Upscale::NoScale);
    CHECK(Upscale::ReadPngScale(MarkedFile(2)) == Upscale::NoScale);
}
