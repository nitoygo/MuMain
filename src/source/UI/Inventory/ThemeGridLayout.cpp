#include "ThemeGridLayout.h"

#include "UI/RmlBridge/RmlElementBox.h"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>

#include <algorithm>
#include <cmath>

namespace UI::Items
{
ThemeGridLayout ReadThemeGridLayout(Rml::Element* grid, int columns, int rows, float pitchX, float pitchY)
{
    ThemeGridLayout layout;
    if (grid == nullptr)
        return layout;
    if (Rml::Element* cell = grid->QuerySelector(".item-cell"))
    {
        const Rml::Vector2f cellSize = cell->GetBox().GetSize(Rml::BoxArea::Margin);
        if (cellSize.x > 0.f && cellSize.y > 0.f)
            layout.itemScale = std::min(cellSize.x, cellSize.y) / GridGeometry::DefaultPitch;
    }

    // The panes round the grid that clip it (a list that scrolls, a box that hides what overflows):
    // only the part all of them show takes the pointer.
    for (Rml::Element* pane = grid->GetParentNode(); pane != nullptr; pane = pane->GetParentNode())
    {
        const Rml::Style::ComputedValues& values = pane->GetComputedValues();
        if (values.overflow_y() == Rml::Style::Overflow::Visible &&
            values.overflow_x() == Rml::Style::Overflow::Visible)
            continue;
        // RmlUi clips at the pane's padding box.
        Rml::Vector2f at;
        Rml::Vector2f shown;
        if (UI::RmlBridge::DrawnBox(*pane, Rml::BoxArea::Padding, at, shown))
            layout.shown = layout.shown.width > 0.f ? layout.shown.Within({at.x, at.y, shown.x, shown.y})
                                                    : ShownArea{at.x, at.y, shown.x, shown.y};
    }

    // The first row whose first cell is drawn away from where it would follow starts the second block. The
    // cells are siblings in order (item_grid.rcss); a split moves every row after it, so the last row tells
    // whether to look for it.
    Rml::Element* firstCell = grid->QuerySelector(".item-cell");
    Rml::Element* cells = firstCell != nullptr ? firstCell->GetParentNode() : nullptr;
    Rml::Vector2f first;
    Rml::Vector2f size;
    if (rows < 2 || cells == nullptr || cells->GetNumChildren() < columns * rows || cells->GetChild(0) != firstCell ||
        !UI::RmlBridge::DrawnBox(*firstCell, Rml::BoxArea::Border, first, size))
        return layout;
    const auto offRow = [&](int row, float& dx, float& dy)
    {
        Rml::Vector2f at;
        if (!UI::RmlBridge::DrawnBox(*cells->GetChild(row * columns), Rml::BoxArea::Border, at, size))
            return false;
        dx = at.x - first.x;
        dy = at.y - (first.y + row * pitchY);
        return std::abs(dx) > pitchX / 4.f || std::abs(dy) > pitchY / 4.f;
    };
    float dx = 0.f;
    float dy = 0.f;
    if (!offRow(rows - 1, dx, dy))
        return layout;
    for (int row = 1; row < rows; ++row)
    {
        if (offRow(row, dx, dy))
        {
            layout.split = {row, dx, dy};
            break;
        }
    }
    return layout;
}
} // namespace UI::Items
