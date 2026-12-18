#pragma once

#include "UI/Inventory/ShownArea.h"

// Where an item grid's cells are, in window pixels: the theme's .item-grid box and
// .item-cell pitch (CInventoryCtrl::FollowGridPx()), or the original's 20-unit cells until the
// document has laid out.
namespace UI::Items
{
struct SplitGrid;

struct GridRect
{
    float x = 0.f;
    float y = 0.f;
    float width = 0.f;
    float height = 0.f;
};

class GridGeometry
{
public:
    static constexpr float DefaultPitch = 20.f;

    GridGeometry() = default;
    GridGeometry(float left, float top, float pitchX, float pitchY, int columns, int rows);

    float Left() const { return m_Left; }
    float Top() const { return m_Top; }
    float PitchX() const { return m_PitchX; }
    float PitchY() const { return m_PitchY; }
    int Columns() const { return m_Columns; }
    int Rows() const { return m_Rows; }
    // The box round every cell, both blocks of a split grid.
    GridRect Bounds() const;

    // How much larger than the original's 20-unit cell the theme lays the cell out: the grid's items
    // are drawn that much larger (Render::Items::ScopedItemDrawScale).
    float ItemScale() const
    {
        return m_ItemScale;
    }
    void SetItemScale(float scale)
    {
        m_ItemScale = scale > 0.f ? scale : 1.f;
    }
    // A theme may draw a tall grid as two blocks: the rows from `row` on moved by (dx, dy) (SplitGrid.h).
    // A row outside the grid: one block.
    void SetSplit(int row, float dx, float dy);
    int SplitRow() const
    {
        return m_SplitRow;
    }
    // The part of the grid a pane that scrolls or clips it shows (ShownArea.h): only there is it hit.
    void SetShown(const ShownArea& shown)
    {
        m_Shown = shown;
    }

    bool Contains(float x, float y) const;
    // The cell holding (x, y); false outside the grid.
    bool CellAt(float x, float y, int& column, int& row) const;
    // The cell (x, y) falls in, also outside the grid, one further out on the negative side as
    // the original counted it: where an item hanging off the grid starts.
    void CellOf(float x, float y, int& column, int& row) const;
    // Whether (column, row) is one of the grid's cells.
    bool HasCell(int column, int row) const;
    // The cell an item whose box starts at (left, top) lands on, also outside the grid (see CellOf):
    // the one holding the centre of its first cell, as the original counted it. A box a few pixels
    // off a cell line, from rounding a fractional pitch or from the pointer's hold, still lands on
    // the nearest cell.
    void ItemCellOf(float left, float top, int& column, int& row) const;
    // ItemCellOf, and whether that cell is in the grid and where a pane shows it (SetShown()).
    bool ItemCellAt(float left, float top, int& column, int& row) const;
    // The box of `width` x `height` cells from (column, row).
    GridRect CellsRect(int column, int row, int width, int height) const;
    // The box an item of `width` x `height` cells from (column, row) is drawn in, and in `scale` how much
    // smaller than its cells: CellsRect(), except an item reaching across a split, shrunk into one block
    // (SplitGrid::ItemRect()).
    GridRect ItemRect(int column, int row, int width, int height, float& scale) const;

    bool operator==(const GridGeometry&) const = default;

private:
    float m_Left = 0.f;
    float m_Top = 0.f;
    float m_PitchX = DefaultPitch;
    float m_PitchY = DefaultPitch;
    int m_Columns = 0;
    int m_Rows = 0;
    float m_ItemScale = 1.f;
    int m_SplitRow = 0;
    float m_SplitDx = 0.f;
    float m_SplitDy = 0.f;
    ShownArea m_Shown;

    // This grid as a SplitGrid, for a split one.
    SplitGrid Split() const;
};

// Where the pointer holds a dragged item, in cells from its top-left, so a drag keeps its hold
// across grids of different pitches.
struct PickupAnchor
{
    float column = 0.f;
    float row = 0.f;
};

// The item's top-left under the pointer, in a grid of the given pitch.
void AnchoredTopLeft(float pointerX, float pointerY, const PickupAnchor& anchor, float pitchX, float pitchY,
                     int& left, int& top);

// Where a held item is in a grid: its whole-pixel top-left (AnchoredTopLeft) and the cell it lands on, the one
// under its first cell's centre (GridGeometry::ItemCellOf), also outside the grid.
struct HeldItemPlace
{
    int left = 0;
    int top = 0;
    int column = 0;
    int row = 0;
};

// The held item's place in `grid`, with the pointer at (pointerX, pointerY) there. The drop and the drop preview
// both use it.
HeldItemPlace PlaceHeldItem(const GridGeometry& grid, float pointerX, float pointerY, const PickupAnchor& anchor);
} // namespace UI::Items
