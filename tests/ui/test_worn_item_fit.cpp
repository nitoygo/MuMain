#include "doctest.h"
#include "Render/Items/ScopedItemDrawScale.h"
#include "UI/Inventory/WornItemFit.h"

using UI::Items::WornItemDrawFor;
using UI::Items::WornItemFit;

TEST_CASE("a worn item too large for its slot is drawn smaller, keeping its shape, never larger [ui][worn-item-fit]")
{
    // Wings, 3 x 2 cells (60 x 40 at their own size), in a 38-unit box: the width decides.
    CHECK(WornItemFit(38.f, 38.f, 3, 2) == doctest::Approx(38.f / 60.f));
    // A ring, 1 x 1 (20 x 20), and arrows in a weapon's box keep their own size: worn items stay one size.
    CHECK(WornItemFit(38.f, 38.f, 1, 1) == 1.f);
    CHECK(WornItemFit(42.f, 62.f, 1, 1) == 1.f);
    // An armour, 2 x 3 (40 x 60), in a box just larger: its own size.
    CHECK(WornItemFit(42.f, 62.f, 2, 3) == 1.f);
    // A bow, 2 x 4 (40 x 80), in a tall box: the height decides.
    CHECK(WornItemFit(50.f, 66.f, 2, 4) == doctest::Approx(66.f / 80.f));
    // No box or no size: drawn at its own size.
    CHECK(WornItemFit(0.f, 38.f, 1, 1) == 1.f);
    CHECK(WornItemFit(38.f, 38.f, 0, 2) == 1.f);
}

TEST_CASE("without FitsWornItems a worn item is drawn exactly as the original draws it [ui][worn-item-fit]")
{
    // Every slot, any box and scale: the item's own size; only the armour lifted, 10 units.
    for (const bool isArmor : {false, true})
    {
        const auto draw = WornItemDrawFor(false, isArmor, 76.f, 120.f, 2.f, 2, 3);
        CHECK(draw.drawScale == 1.f);
        CHECK(draw.lift == (isArmor ? 10.f : 0.f));
    }
}

TEST_CASE("with FitsWornItems a worn item is fitted into its box, the armour not lifted out of it [ui][worn-item-fit]")
{
    // A 3 x 2 wing in a 76 x 76 px box at 2 px a unit (38 x 38 units): 38/60, inside the box.
    const auto wings = WornItemDrawFor(true, false, 76.f, 76.f, 2.f, 3, 2);
    CHECK(wings.drawScale == doctest::Approx(38.f / 60.f));
    CHECK(wings.lift == 0.f);
    const auto armor = WornItemDrawFor(true, true, 76.f, 120.f, 2.f, 2, 3);
    CHECK(armor.drawScale == doctest::Approx(38.f / 40.f));
    CHECK(armor.lift == 0.f);
    // No scale yet (the window not laid out): as the original.
    const auto unplaced = WornItemDrawFor(true, true, 76.f, 76.f, 0.f, 3, 2);
    CHECK(unplaced.drawScale == 1.f);
    CHECK(unplaced.lift == 10.f);
}

TEST_CASE("an item draw scale lasts while its scope does and nests [ui][worn-item-fit]")
{
    CHECK(Render::Items::ItemDrawScale() == 1.f);
    {
        const Render::Items::ScopedItemDrawScale outer(0.5f);
        CHECK(Render::Items::ItemDrawScale() == 0.5f);
        {
            const Render::Items::ScopedItemDrawScale inner(2.f);
            CHECK(Render::Items::ItemDrawScale() == 2.f);
        }
        CHECK(Render::Items::ItemDrawScale() == 0.5f);
    }
    CHECK(Render::Items::ItemDrawScale() == 1.f);
}
