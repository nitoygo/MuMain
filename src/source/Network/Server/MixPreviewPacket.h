#pragma once

#include "GameLogic/Items/MixPreview.h"

#include <cstdint>
#include <optional>
#include <span>

namespace Network::Packets
{
// Reads ItemCraftingPreviewExtended (C1 0x88, 12 bytes: mix at 3, success rate at 4, run count at 5, little-endian
// 16-bit mix at 6 that replaces byte 3 when not zero, little-endian price at 8).
// nullopt for another packet, or one shorter than 12 bytes or than the length its header states.
[[nodiscard]] std::optional<GameLogic::Items::MixPreviewAnswer> ParseMixPreview(std::span<const std::uint8_t> packet);
} // namespace Network::Packets
