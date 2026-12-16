#include "stdafx.h"

#include "GameLogic/Items/ItemSounds.h"

#include "Audio/DSPlaySound.h"
#include "Network/Server/WSclient.h"

namespace GameLogic::Items
{
std::optional<int> UseSoundOf(int itemType)
{
    if (itemType == ITEM_APPLE)
        return SOUND_EAT_APPLE01;

    const bool potion = (itemType > ITEM_APPLE && itemType <= ITEM_ALE) ||
                        (itemType >= ITEM_SMALL_SHIELD_POTION && itemType <= ITEM_LARGE_COMPLEX_POTION);
    if (potion)
        return SOUND_DRINK01;

    return std::nullopt;
}

void PendingRepair::Requested(int slot)
{
    m_slot = slot;
    m_answeredByDurability = false;
}

bool PendingRepair::TakeDurabilityRaised(int slot, int equipmentSlots)
{
    if (!m_slot)
        return false;

    const bool answers = *m_slot == AllEquipment ? slot >= 0 && slot < equipmentSlots : *m_slot == slot;
    if (answers)
    {
        m_slot.reset();
        m_answeredByDurability = true;
    }
    return answers;
}

bool PendingRepair::TakeZenAnswer()
{
    const bool plays = !m_answeredByDurability;
    m_slot.reset();
    m_answeredByDurability = false;
    return plays;
}

PendingRepair& HeroPendingRepair()
{
    static PendingRepair pending;
    return pending;
}

void RequestRepair(int slot, bool selfRepair)
{
    HeroPendingRepair().Requested(slot);
    SocketClient->ToGameServer()->SendRepairItemRequest(static_cast<BYTE>(slot), selfRepair ? 1 : 0);
}
} // namespace GameLogic::Items
