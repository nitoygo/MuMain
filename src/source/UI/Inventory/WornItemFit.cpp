#include "WornItemFit.h"

#include "ItemGridGeometry.h"

#include <algorithm>

namespace UI::Items
{
namespace
{
// The original's cell: the size an item is drawn at per cell with no draw scale.
constexpr float OriginalCell = GridGeometry::DefaultPitch;
// How far above its slot the original draws the armour, in reference units.
constexpr float OriginalArmorLift = 10.f;
} // namespace

float WornItemFit(float boxWidth, float boxHeight, int cellsWide, int cellsHigh)
{
    if (boxWidth <= 0.f || boxHeight <= 0.f || cellsWide <= 0 || cellsHigh <= 0)
        return 1.f;
    return std::min({1.f, boxWidth / (cellsWide * OriginalCell), boxHeight / (cellsHigh * OriginalCell)});
}

WornItemDraw WornItemDrawFor(bool fits, bool isArmor, float boxWidth, float boxHeight, float scale, int cellsWide,
                             int cellsHigh)
{
    if (!fits || scale <= 0.f)
        return {1.f, isArmor ? OriginalArmorLift : 0.f};
    return {WornItemFit(boxWidth / scale, boxHeight / scale, cellsWide, cellsHigh), 0.f};
}
} // namespace UI::Items
