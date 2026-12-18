#pragma once

// How large, and where, a worn item is drawn in its equipment slot. The original draws an item at its own size,
// 20 units a cell (wings 60 x 40, a bow 40 x 80), so in a theme's smaller slot wings and bows run past it. A theme
// that declares FitsWornItems=1 (theme.ini [Capabilities], UI::RmlBridge::ThemeFitsWornItems()) has a worn item that
// would run past its slot's item box drawn smaller, keeping its shape, and every other one at its own size, so worn
// items keep one size among themselves; the other themes keep the original's size and place.
namespace UI::Items
{
// The draw scale (Render::Items::ScopedItemDrawScale) that fits an item `cellsWide` x `cellsHigh` cells into a box
// `boxWidth` x `boxHeight` reference units: the smaller of the two ratios to the item's own size, never above 1 (an
// item is never drawn larger than its own size). 1 for a box or an item with no size.
[[nodiscard]] float WornItemFit(float boxWidth, float boxHeight, int cellsWide, int cellsHigh);

// How the inventory draws one worn item.
struct WornItemDraw
{
    // Times the item's own size.
    float drawScale = 1.f;
    // Reference units the item is drawn above its item box (the original draws the armour higher than the rest).
    float lift = 0.f;
};

// The draw of a worn item `cellsWide` x `cellsHigh` cells in an item box `boxWidth` x `boxHeight` window pixels, at
// `scale` window pixels a reference unit: fitted into the box when the theme fits worn items (`fits`), else at its own
// size and, for the armour (`isArmor`), lifted as the original lifts it.
[[nodiscard]] WornItemDraw WornItemDrawFor(bool fits, bool isArmor, float boxWidth, float boxHeight, float scale,
                                           int cellsWide, int cellsHigh);
} // namespace UI::Items
