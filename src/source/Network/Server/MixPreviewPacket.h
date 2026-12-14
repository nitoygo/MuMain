#pragma once

#include "GameLogic/Items/MixPreview.h"

#include <cstdint>
#include <optional>
#include <span>

namespace Network::Packets
{
// Reads ItemCraftingPreviewExtended (C1 0x88): mix at 3, success rate at 4, little-endian price at 8; when the header's
// length covers them, the little-endian 16-bit mix at 12 (replaces byte 3) and the run count at 14 (otherwise 1).
// nullopt for another packet, or one shorter than 12 bytes or than the length its header states.
[[nodiscard]] std::optional<GameLogic::Items::MixPreviewAnswer> ParseMixPreview(std::span<const std::uint8_t> packet);
} // namespace Network::Packets
