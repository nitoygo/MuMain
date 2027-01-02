#include "stdafx.h"

#include "UI/Inventory/WindowInventoryAccess.h"

#include "UI/Core/WindowCommon.h"
#include "UI/Core/WindowSystem.h"
#include "UI/Inventory/InventoryCtrl.h"

namespace UI::Inventory
{
namespace
{
using GameLogic::Inventory::ItemWindow;

class ItemWindowsAccess final : public GameLogic::Inventory::InventoryAccess
{
public:
    ITEM* FindItem(int slot) const override
    {
        return g_pMyInventory->FindItem(slot);
    }
    int FindItemReverseIndex(short type) const override
    {
        return g_pMyInventory->FindItemReverseIndex(type);
    }
    int CountItemsOfType(short type) const override
    {
        return g_pMyInventory->GetNumItemByType(type);
    }
    bool HasItem(short type, bool includingHeld) const override
    {
        return g_pMyInventory->IsItem(type, includingHeld);
    }
    int FindEmptySlotIncludingExtensions(ITEM* item) const override
    {
        return g_pMyInventory->FindEmptySlotIncludingExtensions(item);
    }
    bool IsEquipable(int slot, ITEM* item) const override
    {
        return g_pMyInventory->IsEquipable(slot, item);
    }
    int FindManaItemIndex() const override
    {
        return g_pMyInventory->FindManaItemIndex();
    }
    int FindHealingItemIndex() const override
    {
        return g_pMyInventory->FindHealingItemIndex();
    }
    void DeleteItem(int slot) override
    {
        g_pMyInventory->DeleteItem(slot);
    }
    void HoldOnCursor(ITEM* item) override
    {
        mu::ui::window::CInventoryCtrl::CreatePickedItem(g_pMyInventory->GetInventoryCtrl(), item);
    }

    std::size_t MainGridItemCount() const override
    {
        return g_pMyInventory->GetInventoryCtrl()->GetNumberOfItems();
    }
    ITEM* MainGridItem(int index) const override
    {
        return g_pMyInventory->GetInventoryCtrl()->GetItem(index);
    }
    bool MainGridHasItemKey(std::uint32_t key) const override
    {
        return g_pMyInventory->GetInventoryCtrl()->FindItemByKey(key) != nullptr;
    }
    int MainGridEmptySlotCount() const override
    {
        return g_pMyInventory->GetInventoryCtrl()->GetEmptySlotCount();
    }

    bool IsRepairModeOn() const override
    {
        return g_pMyInventory->GetRepairMode() == SEASON3B::REPAIR_MODE_ON;
    }
    void SetSelfRepairAvailable(bool available) override
    {
        g_pMyInventory->SetRepairEnableLevel(available);
    }

    int PersonalShopIndexOf(const ITEM* item) const override
    {
        return g_pMyShopInventory->GetInventoryCtrl()->GetIndexByItem(item);
    }
    ITEM* PersonalShopItem(int index) const override
    {
        return g_pMyShopInventory->GetInventoryCtrl()->GetItem(index);
    }
    int OpenPersonalShopType() const override
    {
        return mu::ui::window::IsPurchaseShop();
    }

    int NpcShopTaxRate() const override
    {
        return g_pNPCShop->GetTaxRate();
    }
    bool IsRepairShop() const override
    {
        return g_pNPCShop->IsRepairShop();
    }
    void SetRepairShop(bool repair) override
    {
        g_pNPCShop->SetRepairShop(repair);
    }
    bool IsNpcShopRepairing() const override
    {
        return g_pNPCShop->GetShopState() == mu::ui::window::CNPCShop::SHOP_STATE_REPAIR;
    }

    int PointedItemIndex(ItemWindow window) const override
    {
        switch (window)
        {
        case ItemWindow::Inventory:
            return g_pMyInventory->GetPointedItemIndex();
        case ItemWindow::MyShop:
            return g_pMyShopInventory->GetPointedItemIndex();
        case ItemWindow::Storage:
            return g_pStorageInventory->GetPointedItemIndex();
        case ItemWindow::StorageExtension:
            return g_pStorageInventoryExt->GetPointedItemIndex();
        case ItemWindow::TradeOwn:
            return g_pTrade->GetPointedItemIndexMyInven();
        case ItemWindow::TradeOther:
            return g_pTrade->GetPointedItemIndexYourInven();
        case ItemWindow::Mix:
            return g_pMixInventory->GetPointedItemIndex();
        case ItemWindow::PurchaseShop:
            return g_pPurchaseShopInventory->GetPointedItemIndex();
        case ItemWindow::NpcShop:
            return g_pNPCShop->GetPointedItemIndex();
        }
        return -1;
    }
};
} // namespace

GameLogic::Inventory::InventoryAccess& WindowInventoryAccess()
{
    static ItemWindowsAccess access;
    return access;
}
} // namespace UI::Inventory
