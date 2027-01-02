#pragma once

#include <cstddef>
#include <cstdint>

typedef struct tagITEM ITEM;

namespace GameLogic::Inventory
{
// The item windows whose item under the pointer the game asks about.
enum class ItemWindow
{
    Inventory,
    MyShop,
    Storage,
    StorageExtension,
    TradeOwn,
    TradeOther,
    Mix,
    PurchaseShop,
    NpcShop,
};

// The hero's items and the shops as the game asks about them. The item windows hold the items and the shop modes,
// so the UI answers: it registers an implementation while the game's windows exist (SetAccess). Slots are the
// protocol's combined equipment and inventory numbers, as the server uses them.
class InventoryAccess
{
public:
    virtual ~InventoryAccess() = default;

    // The hero's inventory: its main grid, the unlocked extension pages and the worn equipment.
    [[nodiscard]] virtual ITEM* FindItem(int slot) const = 0;
    // The slot of the last item of `type` in the main grid, as a search from its end finds it; -1 when none.
    [[nodiscard]] virtual int FindItemReverseIndex(short type) const = 0;
    [[nodiscard]] virtual int CountItemsOfType(short type) const = 0;
    // Whether the main grid holds an item of `type`, or the cursor does when `includingHeld`.
    [[nodiscard]] virtual bool HasItem(short type, bool includingHeld) const = 0;
    // The first free slot that fits `item` in the main grid or an unlocked page; -1 when none.
    [[nodiscard]] virtual int FindEmptySlotIncludingExtensions(ITEM* item) const = 0;
    // Whether `item` may be worn in the equipment slot `slot`.
    [[nodiscard]] virtual bool IsEquipable(int slot, ITEM* item) const = 0;
    // The slot of the potion the helper and the skills use for mana, or for life; -1 when none.
    [[nodiscard]] virtual int FindManaItemIndex() const = 0;
    [[nodiscard]] virtual int FindHealingItemIndex() const = 0;
    virtual void DeleteItem(int slot) = 0;
    // Lifts `item` of the main grid onto the cursor, as a drag of it starts.
    virtual void HoldOnCursor(ITEM* item) = 0;

    // The main grid's items by their place in its list, not by slot.
    [[nodiscard]] virtual std::size_t MainGridItemCount() const = 0;
    [[nodiscard]] virtual ITEM* MainGridItem(int index) const = 0;
    [[nodiscard]] virtual bool MainGridHasItemKey(std::uint32_t key) const = 0;
    [[nodiscard]] virtual int MainGridEmptySlotCount() const = 0;

    // Whether a click on an item repairs it (the inventory's repair mode).
    [[nodiscard]] virtual bool IsRepairModeOn() const = 0;
    // Whether the inventory offers its repair button, which the hero's level earns.
    virtual void SetSelfRepairAvailable(bool available) = 0;

    // The personal shop grid: an item's slot in it, and its items by their place in its list.
    [[nodiscard]] virtual int PersonalShopIndexOf(const ITEM* item) const = 0;
    [[nodiscard]] virtual ITEM* PersonalShopItem(int index) const = 0;
    // PSHOPWNDTYPE_SALE while the hero's own shop is open, PSHOPWNDTYPE_PURCHASE while another player's is, else -1.
    [[nodiscard]] virtual int OpenPersonalShopType() const = 0;

    // The NPC shop: its tax in percent, whether it repairs, and whether its repair mode is on.
    [[nodiscard]] virtual int NpcShopTaxRate() const = 0;
    [[nodiscard]] virtual bool IsRepairShop() const = 0;
    virtual void SetRepairShop(bool repair) = 0;
    [[nodiscard]] virtual bool IsNpcShopRepairing() const = 0;

    // The slot of the item under the pointer in `window`; -1 when the pointer is on none.
    [[nodiscard]] virtual int PointedItemIndex(ItemWindow window) const = 0;
};

// The registered one; null while the game's windows don't exist (before the game world is entered, after it is left,
// and in tests that create none).
InventoryAccess* Access();
void SetAccess(InventoryAccess* access);
} // namespace GameLogic::Inventory
