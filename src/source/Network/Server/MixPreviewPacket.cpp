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
constexpr std::size_t PriceOffset = 8;
// Fields behind the 12 bytes deployed servers send. Those servers write only bytes 3, 4 and 8-11, so 5-7 are leftovers.
constexpr std::size_t MixNumberOffset = 12;
constexpr std::size_t RunCountOffset = 14;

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

    const std::size_t length = packet[SizeOffset];
    const bool hasMixNumber = length >= MixNumberOffset + 2;
    return GameLogic::Items::MixPreviewAnswer{
        .mixType = static_cast<std::uint16_t>(
            hasMixNumber ? packet[MixNumberOffset] | (packet[MixNumberOffset + 1] << 8) : packet[MixTypeOffset]),
        .successRate = packet[SuccessRateOffset],
        .runCount = static_cast<std::uint8_t>(length > RunCountOffset ? packet[RunCountOffset] : 1),
        .price = ReadLittleEndianU32(packet, PriceOffset),
    };
}
} // namespace Network::Packets
