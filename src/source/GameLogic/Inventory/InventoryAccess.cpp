#include "GameLogic/Inventory/InventoryAccess.h"

namespace GameLogic::Inventory
{
namespace
{
InventoryAccess* g_access = nullptr;
}

InventoryAccess* Access()
{
    return g_access;
}

void SetAccess(InventoryAccess* access)
{
    g_access = access;
}
} // namespace GameLogic::Inventory
