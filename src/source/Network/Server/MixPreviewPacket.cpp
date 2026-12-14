#include "Network/Server/MixPreviewPacket.h"

#include "Network/Server/FixedC1Packet.h"

namespace Network::Packets
{
namespace
{
constexpr std::uint8_t PreviewHeadCode = 0x88;
constexpr std::size_t PreviewSize = 12;
constexpr std::size_t SizeOffset = 1;
constexpr std::size_t MixTypeOffset = 3;
constexpr std::size_t SuccessRateOffset = 4;
constexpr std::size_t RunCountOffset = 5;
constexpr std::size_t MixNumberOffset = 6;
constexpr std::size_t PriceOffset = 8;

std::uint32_t ReadLittleEndianU32(std::span<const std::uint8_t> packet, std::size_t offset)
{
    constexpr int ByteBits = 8;
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < sizeof(value); ++i)
        value |= static_cast<std::uint32_t>(packet[offset + i]) << (i * ByteBits);
    return value;
}
} // namespace

std::optional<GameLogic::Items::MixPreviewAnswer> ParseMixPreview(std::span<const std::uint8_t> packet)
{
    if (!IsFixedC1Packet(packet, PreviewHeadCode, PreviewSize) || packet[SizeOffset] > packet.size())
        return std::nullopt;

    // A server without 16-bit numbers leaves the word at 6 zero; byte 3 then holds the number.
    const int mixNumber = packet[MixNumberOffset] | (packet[MixNumberOffset + 1] << 8);
    return GameLogic::Items::MixPreviewAnswer{
        .mixType = static_cast<std::uint16_t>(mixNumber != 0 ? mixNumber : packet[MixTypeOffset]),
        .successRate = packet[SuccessRateOffset],
        .runCount = packet[RunCountOffset],
        .price = ReadLittleEndianU32(packet, PriceOffset),
    };
}
} // namespace Network::Packets
