#pragma once

// A tall item grid a theme draws as two blocks (the 8 x 15 shop and vault side by side, say): the rows
// from one row on are moved from where they would follow. The cells keep their numbers; only where
// they are drawn and hit changes (UI::Items::GridGeometry, ReadThemeGridLayout()).
#include "UI/Inventory/ItemGridGeometry.h"

namespace UI::Items
{
// Where a grid's second block starts: its first row (0: one block) and how far it is moved.
struct GridSplit
{
    int row = 0;
    float dx = 0.f;
    float dy = 0.f;

    bool operator==(const GridSplit&) const = default;
};

// A grid from its first cell's top-left, its pitch and size, and its split.
struct SplitGrid
{
    float left = 0.f;
    float top = 0.f;
    float pitchX = 0.f;
    float pitchY = 0.f;
    int columns = 0;
    int rows = 0;
    GridSplit split;

    // A split inside the grid's rows; any other draws one block.
    [[nodiscard]] bool IsSplit() const;
    // The box round every cell of both blocks.
    [[nodiscard]] GridRect Bounds() const;
    [[nodiscard]] bool Contains(float x, float y) const;
    // The cell holding (x, y); false outside both blocks.
    bool CellAt(float x, float y, int& column, int& row) const;
    // The cell (x, y) falls in, also outside the grid (GridGeometry::CellOf()), counted in the block
    // nearer to it (the first on a tie).
    void CellOf(float x, float y, int& column, int& row) const;
    // The box of `width` x `height` cells from (column, row), drawn in the block of its first row.
    [[nodiscard]] GridRect CellsRect(int column, int row, int width, int height) const;
    // The box an item of `width` x `height` cells from (column, row) is drawn in, and in `scale` how
    // much smaller than its cells. An item reaching from the first block into the second is drawn
    // whole in the block holding more of its rows (the first on a tie), shrunk to fit those rows and
    // centred across its columns: drawn in the block of its first row it would hang below the
    // window. Any other item: CellsRect(), scale 1.
    [[nodiscard]] GridRect ItemRect(int column, int row, int width, int height, float& scale) const;

private:
    [[nodiscard]] GridRect FirstBlock() const;
    [[nodiscard]] GridRect SecondBlock() const;
    [[nodiscard]] float BlockLeft(int row) const;
    [[nodiscard]] float BlockTop(int row) const;
};
} // namespace UI::Items
