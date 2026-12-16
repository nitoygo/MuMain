#include "stdafx.h"

#include "UI/Inventory/CarriedItems.h"

#include "Core/Globals/_define.h"
#include "Engine/Object/ZzzInfomation.h"
#include "UI/Core/WindowSystem.h"
#include "UI/Inventory/InventoryCtrl.h"

#include <algorithm>

namespace UI::Inventory
{
namespace
{
int HeroUnlockedExtensions()
{
    return CharacterAttribute != nullptr ? CharacterAttribute->InventoryExtensions : 0;
}

mu::ui::window::CInventoryCtrl* CarriedGridAt(int gridOffset)
{
    if (gridOffset == MAX_EQUIPMENT_INDEX)
    {
        return g_pMyInventory != nullptr ? g_pMyInventory->GetInventoryCtrl() : nullptr;
    }
    return g_pMyInventoryExt != nullptr ? g_pMyInventoryExt->TryGetExtensionByInventoryIndex(gridOffset) : nullptr;
}
} // namespace

std::vector<int> CarriedGridOffsets(int unlockedExtensions)
{
    const int pages = std::clamp(unlockedExtensions, 0, MAX_INVENTORY_EXT_COUNT);
    std::vector<int> offsets{MAX_EQUIPMENT_INDEX};
    for (int page = 0; page < pages; ++page)
    {
        offsets.push_back(MAX_MY_INVENTORY_INDEX + page * MAX_INVENTORY_EXT_ONE);
    }
    return offsets;
}

int FindInCarriedGrids(std::span<const int> gridOffsets, const std::function<int(int gridOffset)>& findInGrid)
{
    for (const int gridOffset : gridOffsets)
    {
        const int slot = findInGrid(gridOffset);
        if (slot != -1)
        {
            return slot;
        }
    }
    return -1;
}

std::vector<mu::ui::window::CInventoryCtrl*> GetCarriedGrids()
{
    std::vector<mu::ui::window::CInventoryCtrl*> grids;
    for (const int gridOffset : CarriedGridOffsets(HeroUnlockedExtensions()))
    {
        grids.push_back(CarriedGridAt(gridOffset));
    }
    return grids;
}

int FindCarriedItemReverseIndex(short type, int level)
{
    const auto findInGrid = [type, level](int gridOffset)
    {
        mu::ui::window::CInventoryCtrl* grid = CarriedGridAt(gridOffset);
        return grid != nullptr ? grid->FindItemReverseIndex(type, level) : -1;
    };
    const std::vector<int> gridOffsets = CarriedGridOffsets(HeroUnlockedExtensions());
    return FindInCarriedGrids(gridOffsets, findInGrid);
}
} // namespace UI::Inventory
