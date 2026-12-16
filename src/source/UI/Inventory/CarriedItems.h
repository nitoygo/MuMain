#pragma once

#include <functional>
#include <span>
#include <vector>

namespace mu::ui::window
{
class CInventoryCtrl;
}

// Where the player's carried items are looked for: the main inventory grid and the unlocked extension pages. Used by
// everything that takes an item from the inventory by itself: the item hotkeys, the automatic mana potion before a
// skill and the MU Helper's potion.
namespace UI::Inventory
{
// The first slot of each grid the player carries items in, in the order a search goes through them: the main grid,
// then the extension pages the character has unlocked, in page order. A locked page holds nothing and is left out.
std::vector<int> CarriedGridOffsets(int unlockedExtensions);

// The slot the first grid that holds the item answers, asking the grids in the order of `gridOffsets`; -1 when none
// does. `findInGrid` gets a grid's first slot and answers the slot of the item in that grid (the grid's first slot
// included, as the server numbers the slots), or -1.
int FindInCarriedGrids(std::span<const int> gridOffsets, const std::function<int(int gridOffset)>& findInGrid);

// The game's grids, in the order of CarriedGridOffsets for the hero's unlocked pages; null where one is missing.
std::vector<mu::ui::window::CInventoryCtrl*> GetCarriedGrids();

// The slot of an item of `type` (level -1: any level) in the main grid or an unlocked page, the main grid first, and
// in each grid as CInventoryCtrl::FindItemReverseIndex finds it; -1 when none holds one.
int FindCarriedItemReverseIndex(short type, int level = -1);
} // namespace UI::Inventory
