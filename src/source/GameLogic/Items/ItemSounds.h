#pragma once

#include <optional>

// The sounds of using and repairing items (#1304).
namespace GameLogic::Items
{
// The sound the hero makes using an item of `itemType`: eating an apple or drinking a potion. Other items make none.
[[nodiscard]] std::optional<int> UseSoundOf(int itemType);

// Whether a durability update answers a repair the hero asked for, so that the repair sound plays once.
// Servers answer a repair differently: the original server sends the zen left (0x34), OpenMU sends only the repaired
// items' new durability (0x2A). Either answer plays the sound once; a second answer to the same request doesn't.
class PendingRepair
{
public:
    // The slot the server is asked to repair; `AllEquipment` repairs every equipped item.
    static constexpr int AllEquipment = 0xFF;

    void Requested(int slot);
    // A durability update that isn't a use: whether it answers the pending repair. True once per request.
    [[nodiscard]] bool TakeDurabilityRaised(int slot, int equipmentSlots);
    // The zen answer (0x34): whether it plays the sound. False only when a durability update already answered the
    // same request; a zen answer without a request (a pet revival) plays it, as it always did.
    [[nodiscard]] bool TakeZenAnswer();

private:
    // The slot of the request no answer has come for yet.
    std::optional<int> m_slot;
    // A durability update answered the last request, and its zen answer may still come.
    bool m_answeredByDurability = false;
};

// The hero's pending repair.
PendingRepair& HeroPendingRepair();

// Asks the server to repair the item in `slot`, at an NPC or by the hero's own hand, and remembers the request for its
// sound.
void RequestRepair(int slot, bool selfRepair);
} // namespace GameLogic::Items
