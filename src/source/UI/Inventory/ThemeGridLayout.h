#pragma once

// What an item grid's laid-out cells ask of the game beyond their place and pitch: cells larger than
// the original's 20 units draw their items that much larger, a grid whose later rows the theme moves
// is split into two blocks there (SplitGrid.h), and a grid in a pane that scrolls or clips it is hit
// only where the pane shows it (ShownArea.h). Cell sizes are read in the document's px, like the original's
// 20 units: a window's own scale draws its items larger already. Read every frame by
// UI::Items::DrawnGridGeometry(), so a grid in one block costs one cell's measure for the split. The shipped
// themes lay out 20-unit cells in one block that nothing clips, which asks for none of it.
#include "UI/Inventory/ShownArea.h"
#include "UI/Inventory/SplitGrid.h"

namespace Rml
{
class Element;
}

namespace UI::Items
{
struct ThemeGridLayout
{
    // How much larger than the original's 20-unit cell the theme lays its cell out.
    float itemScale = 1.f;
    GridSplit split;
    // The part of the grid the panes round it show, in window pixels; all of it when nothing clips.
    ShownArea shown;
};

// The layout of `grid` (its .item-cell children, `columns` x `rows`), drawn at pitch `pitchX` x
// `pitchY` in window pixels; the defaults when it has not laid out.
[[nodiscard]] ThemeGridLayout ReadThemeGridLayout(Rml::Element* grid, int columns, int rows, float pitchX,
                                                  float pitchY);
} // namespace UI::Items
