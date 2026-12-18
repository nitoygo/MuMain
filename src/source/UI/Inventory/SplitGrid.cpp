#include "SplitGrid.h"

#include <algorithm>

namespace UI::Items
{
namespace
{
bool Inside(const GridRect& box, float x, float y)
{
    return box.width > 0.f && x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
}

// The squared distance from (x, y) to `box`; 0 inside it.
float DistanceSquared(const GridRect& box, float x, float y)
{
    const float dx = std::max({box.x - x, 0.f, x - (box.x + box.width)});
    const float dy = std::max({box.y - y, 0.f, y - (box.y + box.height)});
    return dx * dx + dy * dy;
}
} // namespace

bool SplitGrid::IsSplit() const
{
    return split.row > 0 && split.row < rows;
}

float SplitGrid::BlockLeft(int row) const
{
    return left + (IsSplit() && row >= split.row ? split.dx : 0.f);
}

float SplitGrid::BlockTop(int row) const
{
    return top + (IsSplit() && row >= split.row ? split.dy : 0.f);
}

GridRect SplitGrid::FirstBlock() const
{
    const int firstRows = IsSplit() ? split.row : rows;
    return {left, top, columns * pitchX, firstRows * pitchY};
}

GridRect SplitGrid::SecondBlock() const
{
    if (!IsSplit())
        return {};
    return {left + split.dx, top + split.dy + split.row * pitchY, columns * pitchX, (rows - split.row) * pitchY};
}

GridRect SplitGrid::Bounds() const
{
    const GridRect first = FirstBlock();
    if (!IsSplit())
        return first;
    const GridRect second = SecondBlock();
    const float boxLeft = std::min(first.x, second.x);
    const float boxTop = std::min(first.y, second.y);
    const float right = std::max(first.x + first.width, second.x + second.width);
    const float bottom = std::max(first.y + first.height, second.y + second.height);
    return {boxLeft, boxTop, right - boxLeft, bottom - boxTop};
}

bool SplitGrid::Contains(float x, float y) const
{
    return Inside(FirstBlock(), x, y) || Inside(SecondBlock(), x, y);
}

bool SplitGrid::CellAt(float x, float y, int& column, int& row) const
{
    const bool second = Inside(SecondBlock(), x, y);
    if (!second && !Inside(FirstBlock(), x, y))
        return false;
    const int firstRow = second ? split.row : 0;
    const int lastRow = second || !IsSplit() ? rows - 1 : split.row - 1;
    column = std::min(static_cast<int>((x - BlockLeft(firstRow)) / pitchX), columns - 1);
    row = std::min(firstRow + static_cast<int>((y - BlockTop(firstRow) - firstRow * pitchY) / pitchY), lastRow);
    return true;
}

void SplitGrid::CellOf(float x, float y, int& column, int& row) const
{
    if (CellAt(x, y, column, row))
        return;
    const int firstRow =
        IsSplit() && DistanceSquared(SecondBlock(), x, y) < DistanceSquared(FirstBlock(), x, y) ? split.row : 0;
    const float dx = x - BlockLeft(firstRow);
    const float dy = y - BlockTop(firstRow);
    column = static_cast<int>(dx / pitchX) - (dx < 0.f ? 1 : 0);
    row = static_cast<int>(dy / pitchY) - (dy < 0.f ? 1 : 0);
}

GridRect SplitGrid::CellsRect(int column, int row, int width, int height) const
{
    return {BlockLeft(row) + column * pitchX, BlockTop(row) + row * pitchY, width * pitchX, height * pitchY};
}

GridRect SplitGrid::ItemRect(int column, int row, int width, int height, float& scale) const
{
    scale = 1.f;
    if (!IsSplit() || height <= 0 || row >= split.row || row + height <= split.row)
        return CellsRect(column, row, width, height);
    const int firstRows = split.row - row;
    const int secondRows = height - firstRows;
    const int shownRow = firstRows >= secondRows ? row : split.row;
    const int shownRows = std::max(firstRows, secondRows);
    scale = static_cast<float>(shownRows) / static_cast<float>(height);
    const float fullWidth = width * pitchX;
    const float shownWidth = fullWidth * scale;
    return {BlockLeft(shownRow) + column * pitchX + (fullWidth - shownWidth) / 2.f,
            BlockTop(shownRow) + shownRow * pitchY, shownWidth, shownRows * pitchY};
}
} // namespace UI::Items
