#include "stdafx.h"
#include <doctest.h>

#include "Audio/DSPlaySound.h"
#include "GameLogic/Items/ItemSounds.h"

using GameLogic::Items::PendingRepair;
using GameLogic::Items::UseSoundOf;

namespace
{
constexpr int EquipmentSlots = 12;
constexpr int HelmSlot = 2;
constexpr int InventorySlot = 20;
} // namespace

TEST_CASE("Apples and potions make their sound when used [item_sounds]")
{
    CHECK(UseSoundOf(ITEM_APPLE) == SOUND_EAT_APPLE01);
    CHECK(UseSoundOf(ITEM_APPLE + 1) == SOUND_DRINK01);
    CHECK(UseSoundOf(ITEM_ALE) == SOUND_DRINK01);
    CHECK(UseSoundOf(ITEM_SMALL_SHIELD_POTION) == SOUND_DRINK01);
    CHECK(UseSoundOf(ITEM_LARGE_COMPLEX_POTION) == SOUND_DRINK01);
    CHECK_FALSE(UseSoundOf(ITEM_TOWN_PORTAL_SCROLL).has_value());
}

TEST_CASE("OpenMU's durability answer to a repair plays the sound once [item_sounds]")
{
    PendingRepair repair;
    repair.Requested(InventorySlot);
    CHECK_FALSE(repair.TakeDurabilityRaised(HelmSlot, EquipmentSlots));
    CHECK(repair.TakeDurabilityRaised(InventorySlot, EquipmentSlots));
    CHECK_FALSE(repair.TakeDurabilityRaised(InventorySlot, EquipmentSlots));
}

TEST_CASE("Repair all is answered by any equipped item, once [item_sounds]")
{
    PendingRepair repair;
    repair.Requested(PendingRepair::AllEquipment);
    CHECK_FALSE(repair.TakeDurabilityRaised(InventorySlot, EquipmentSlots));
    CHECK(repair.TakeDurabilityRaised(HelmSlot, EquipmentSlots));
    CHECK_FALSE(repair.TakeDurabilityRaised(HelmSlot + 1, EquipmentSlots));
}

TEST_CASE("No durability answer without a repair request [item_sounds]")
{
    PendingRepair repair;
    CHECK_FALSE(repair.TakeDurabilityRaised(HelmSlot, EquipmentSlots));
}

TEST_CASE("The zen answer plays the sound unless the durability answer already did [item_sounds]")
{
    PendingRepair repair;
    CHECK(repair.TakeZenAnswer());

    repair.Requested(HelmSlot);
    CHECK(repair.TakeZenAnswer());
    CHECK_FALSE(repair.TakeDurabilityRaised(HelmSlot, EquipmentSlots));

    repair.Requested(HelmSlot);
    CHECK(repair.TakeDurabilityRaised(HelmSlot, EquipmentSlots));
    CHECK_FALSE(repair.TakeZenAnswer());
    CHECK(repair.TakeZenAnswer());
}
