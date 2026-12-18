#pragma once

// How many times its own size an item preview is drawn (RenderObjectScreen). An item's model has one size,
// 20 units a cell, which fits the original's slots; a window whose slot is another size draws the item
// larger or smaller while a ScopedItemDrawScale lives (a worn item a theme fits to its equipment slot,
// UI/Inventory/WornItemFit.h). 1 everywhere else.
namespace Render::Items
{
[[nodiscard]] float ItemDrawScale();

// Items drawn while this lives are drawn `scale` times their own size; the previous scale comes back after.
class ScopedItemDrawScale
{
public:
    explicit ScopedItemDrawScale(float scale);
    ~ScopedItemDrawScale();
    ScopedItemDrawScale(const ScopedItemDrawScale&) = delete;
    ScopedItemDrawScale& operator=(const ScopedItemDrawScale&) = delete;

private:
    float m_previous;
};
} // namespace Render::Items
