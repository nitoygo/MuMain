// GameLogic::Inventory: the game asks the item windows through one registered interface, so the code that prices,
// counts and repairs works with whichever UI registered it, and with none.
#include "stdafx.h"
#include "doctest.h"

#include "Engine/Object/ZzzInventory.h"
#include "GameLogic/Inventory/InventoryAccess.h"
#include "GameLogic/Items/CComGem.h"

#include <string>

using GameLogic::Inventory::InventoryAccess;
using GameLogic::Inventory::ItemWindow;

namespace
{
constexpr int TaxPercent = 10;
constexpr int FreeSlots = 17;

struct FakeInventory final : InventoryAccess
{
    int taxRate = 0;
    int emptySlots = 0;

    ITEM* FindItem(int) const override
    {
        return nullptr;
    }
    int FindItemReverseIndex(short) const override
    {
        return -1;
    }
    int CountItemsOfType(short) const override
    {
        return 0;
    }
    bool HasItem(short, bool) const override
    {
        return false;
    }
    int FindEmptySlotIncludingExtensions(ITEM*) const override
    {
        return -1;
    }
    bool IsEquipable(int, ITEM*) const override
    {
        return false;
    }
    int FindManaItemIndex() const override
    {
        return -1;
    }
    int FindHealingItemIndex() const override
    {
        return -1;
    }
    void DeleteItem(int) override {}
    void HoldOnCursor(ITEM*) override {}
    std::size_t MainGridItemCount() const override
    {
        return 0;
    }
    ITEM* MainGridItem(int) const override
    {
        return nullptr;
    }
    bool MainGridHasItemKey(std::uint32_t) const override
    {
        return false;
    }
    int MainGridEmptySlotCount() const override
    {
        return emptySlots;
    }
    bool IsRepairModeOn() const override
    {
        return false;
    }
    void SetSelfRepairAvailable(bool) override {}
    int PersonalShopIndexOf(const ITEM*) const override
    {
        return -1;
    }
    ITEM* PersonalShopItem(int) const override
    {
        return nullptr;
    }
    int OpenPersonalShopType() const override
    {
        return -1;
    }
    int NpcShopTaxRate() const override
    {
        return taxRate;
    }
    bool IsRepairShop() const override
    {
        return false;
    }
    void SetRepairShop(bool) override {}
    bool IsNpcShopRepairing() const override
    {
        return false;
    }
    int PointedItemIndex(ItemWindow) const override
    {
        return -1;
    }
};

// Registers `access` for the scope and puts the previous one back.
class AccessScope
{
public:
    explicit AccessScope(InventoryAccess* access) : m_previous(GameLogic::Inventory::Access())
    {
        GameLogic::Inventory::SetAccess(access);
    }
    ~AccessScope()
    {
        GameLogic::Inventory::SetAccess(m_previous);
    }
    AccessScope(const AccessScope&) = delete;
    AccessScope& operator=(const AccessScope&) = delete;

private:
    InventoryAccess* m_previous;
};
} // namespace

TEST_CASE("the registered inventory is the one the game asks, and none once it is cleared [gamelogic][inventory]")
{
    FakeInventory inventory;
    {
        AccessScope scope(&inventory);
        CHECK(GameLogic::Inventory::Access() == &inventory);
    }
    AccessScope none(nullptr);
    CHECK(GameLogic::Inventory::Access() == nullptr);
}

TEST_CASE("an NPC shop price adds the tax the shop window holds [gamelogic][inventory]")
{
    FakeInventory inventory;
    inventory.taxRate = TaxPercent;
    AccessScope scope(&inventory);

    wchar_t text[64]{};
    ConvertTaxGold(1000, text);
    CHECK(std::wstring(text) == L"1,100");
}

TEST_CASE("the jewel mix counts the free inventory squares, none without an inventory [gamelogic][inventory]")
{
    {
        AccessScope none(nullptr);
        CHECK(COMGEM::CalcEmptyInv() == 0);
    }
    FakeInventory inventory;
    inventory.emptySlots = FreeSlots;
    AccessScope scope(&inventory);
    CHECK(COMGEM::CalcEmptyInv() == FreeSlots);
}
