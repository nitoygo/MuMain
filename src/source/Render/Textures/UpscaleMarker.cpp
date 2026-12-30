#include "UpscaleMarker.h"

#include <algorithm>
#include <array>

namespace Render::Textures::Upscale
{
namespace
{
constexpr std::size_t ScaleOffset = 3;

// A power of two keeps the padding to a power of two in proportion: the padded
// size of the upscaled image is the scale times that of the original.
bool IsSupportedScale(int scale)
{
    return scale == 2 || scale == 4;
}

bool HasMarker(std::span<const std::uint8_t> file)
{
    return file.size() >= MarkerSize && file[0] == 'M' && file[1] == 'U' && file[2] == 'X';
}

// JPEG's markers (ITU T.81 B.1.1): 0xFF and a code; all but the standalone ones are followed by a two-byte length.
constexpr std::size_t JpegMarkerSize = 2;
constexpr std::size_t JpegLengthSize = 2;
constexpr std::size_t JpegSegmentHeaderSize = JpegMarkerSize + JpegLengthSize;
constexpr std::uint8_t JpegMarkerLead = 0xFF;
constexpr std::uint8_t JpegStartOfImage = 0xD8;
constexpr std::uint8_t JpegEndOfImage = 0xD9;
constexpr std::uint8_t JpegStartOfScan = 0xDA;
constexpr std::uint8_t JpegComment = 0xFE;

// TEM and the restart markers RST0 to RST7 have no length.
bool IsStandaloneJpegMarker(std::uint8_t marker)
{
    constexpr std::uint8_t Tem = 0x01;
    constexpr std::uint8_t FirstRestart = 0xD0;
    constexpr std::uint8_t LastRestart = 0xD7;
    return marker == Tem || (marker >= FirstRestart && marker <= LastRestart);
}

// PNG's chunks (PNG spec 5.3): a four-byte length, a four-byte type, the data, a four-byte CRC.
constexpr std::array<std::uint8_t, 8> PngSignature = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
constexpr std::size_t PngChunkHeaderSize = 8;
constexpr std::size_t PngCrcSize = 4;

std::string_view AsText(std::span<const std::uint8_t> bytes)
{
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

// The scale of "<ScaleKey><separator><scale>": 2 or 4, else 1.
int ScaleOfText(std::string_view text, char separator)
{
    if (text.size() != ScaleKey.size() + 2 || !text.starts_with(ScaleKey) || text[ScaleKey.size()] != separator)
    {
        return NoScale;
    }
    const int scale = text.back() - '0';
    return IsSupportedScale(scale) ? scale : NoScale;
}
} // namespace

int ReadMarkedScale(std::span<const std::uint8_t> file)
{
    if (!HasMarker(file))
    {
        return NoScale;
    }

    const int scale = file[ScaleOffset];
    return IsSupportedScale(scale) ? scale : NoScale;
}

int ReadScale(std::span<const std::uint8_t> file, int textureWidth, int textureHeight)
{
    return ScaleFor(ReadMarkedScale(file), textureWidth, textureHeight);
}

int ScaleFor(int scale, int textureWidth, int textureHeight)
{
    if (textureWidth < scale || textureHeight < scale)
    {
        return NoScale;
    }
    return scale;
}

int ReadJpegScale(std::span<const std::uint8_t> jpeg)
{
    if (jpeg.size() < JpegMarkerSize || jpeg[0] != JpegMarkerLead || jpeg[1] != JpegStartOfImage)
    {
        return NoScale;
    }
    std::size_t at = JpegMarkerSize;
    while (at + JpegMarkerSize <= jpeg.size())
    {
        if (jpeg[at] != JpegMarkerLead)
        {
            return NoScale;
        }
        const std::uint8_t marker = jpeg[at + 1];
        if (marker == JpegMarkerLead) // a fill byte before the marker
        {
            ++at;
            continue;
        }
        if (marker == JpegStartOfScan || marker == JpegEndOfImage)
        {
            return NoScale;
        }
        if (IsStandaloneJpegMarker(marker))
        {
            at += JpegMarkerSize;
            continue;
        }
        if (at + JpegSegmentHeaderSize > jpeg.size())
        {
            return NoScale;
        }
        // The length counts its own two bytes and the segment's data.
        const std::size_t length = static_cast<std::size_t>(jpeg[at + 2]) << 8 | jpeg[at + 3];
        if (length < JpegLengthSize || at + JpegMarkerSize + length > jpeg.size())
        {
            return NoScale;
        }
        if (marker == JpegComment)
        {
            const auto text = AsText(jpeg.subspan(at + JpegSegmentHeaderSize, length - JpegLengthSize));
            const int scale = ScaleOfText(text, '=');
            if (scale != NoScale)
            {
                return scale;
            }
        }
        at += JpegMarkerSize + length;
    }
    return NoScale;
}

int ReadPngScale(std::span<const std::uint8_t> png)
{
    if (png.size() < PngSignature.size() || !std::ranges::equal(png.first(PngSignature.size()), PngSignature))
    {
        return NoScale;
    }
    std::size_t at = PngSignature.size();
    while (at + PngChunkHeaderSize <= png.size())
    {
        const std::size_t length = static_cast<std::size_t>(png[at]) << 24 |
                                   static_cast<std::size_t>(png[at + 1]) << 16 |
                                   static_cast<std::size_t>(png[at + 2]) << 8 | png[at + 3];
        const std::string_view type = AsText(png.subspan(at + 4, 4));
        if (at + PngChunkHeaderSize + length + PngCrcSize > png.size() || type == "IDAT" || type == "IEND")
        {
            return NoScale;
        }
        if (type == "tEXt")
        {
            const int scale = ScaleOfText(AsText(png.subspan(at + PngChunkHeaderSize, length)), '\0');
            if (scale != NoScale)
            {
                return scale;
            }
        }
        at += PngChunkHeaderSize + length + PngCrcSize;
    }
    return NoScale;
}

std::vector<std::uint8_t> ShrinkToOriginal(std::span<const std::uint8_t> pixels, int width, int height,
                                           int bytesPerPixel, int scale)
{
    const int originalWidth = width / scale;
    const int originalHeight = height / scale;
    const int blockPixels = scale * scale;
    std::vector<std::uint8_t> original(static_cast<std::size_t>(originalWidth) * originalHeight * bytesPerPixel);

    for (int y = 0; y < originalHeight; ++y)
    {
        for (int x = 0; x < originalWidth; ++x)
        {
            for (int channel = 0; channel < bytesPerPixel; ++channel)
            {
                int sum = 0;
                for (int blockY = 0; blockY < scale; ++blockY)
                {
                    const std::size_t row = static_cast<std::size_t>(y * scale + blockY) * width;
                    for (int blockX = 0; blockX < scale; ++blockX)
                    {
                        sum += pixels[(row + x * scale + blockX) * bytesPerPixel + channel];
                    }
                }
                original[(static_cast<std::size_t>(y) * originalWidth + x) * bytesPerPixel + channel] =
                    static_cast<std::uint8_t>(sum / blockPixels);
            }
        }
    }
    return original;
}
} // namespace Render::Textures::Upscale
