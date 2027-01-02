#pragma once

#include "GameLogic/Inventory/InventoryAccess.h"

namespace UI::Inventory
{
// The game's item windows answering GameLogic::Inventory's questions; the window system registers it while the
// inventory window exists.
GameLogic::Inventory::InventoryAccess& WindowInventoryAccess();
} // namespace UI::Inventory
