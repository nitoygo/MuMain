#include "stdafx.h"
#include "doctest.h"

#include "Core/Globals/_define.h"
#include "UI/Inventory/CarriedItems.h"

#include <map>
#include <vector>

namespace
{
constexpr int MainGrid = MAX_EQUIPMENT_INDEX;
constexpr int FirstPage = MAX_MY_INVENTORY_INDEX;
constexpr int SecondPage = MAX_MY_INVENTORY_INDEX + MAX_INVENTORY_EXT_ONE;
constexpr int ThirdPage = MAX_MY_INVENTORY_INDEX + 2 * MAX_INVENTORY_EXT_ONE;

// Grids which hold the item at the given slots (by the grid's first slot), and which grids were asked.
struct FakeGrids
{
    std::map<int, int> slots;
    std::vector<int> asked;

    int Find(int gridOffset)
    {
        asked.push_back(gridOffset);
        const auto found = slots.find(gridOffset);
        return found != slots.end() ? found->second : -1;
    }
};

int FindIn(FakeGrids& grids, int unlockedExtensions)
{
    const std::vector<int> offsets = UI::Inventory::CarriedGridOffsets(unlockedExtensions);
    return UI::Inventory::FindInCarriedGrids(offsets, [&grids](int gridOffset) { return grids.Find(gridOffset); });
}
} // namespace

TEST_CASE("The carried grids are the main grid, then the unlocked extension pages [ui][inventory][carried items]")
{
    // The slots as the server numbers them: the main grid from 12, then pages of 32 slots from 76.
    CHECK(UI::Inventory::CarriedGridOffsets(0) == std::vector<int>{12});
    CHECK(UI::Inventory::CarriedGridOffsets(2) == std::vector<int>{12, 76, 108});
    CHECK(UI::Inventory::CarriedGridOffsets(4) == std::vector<int>{12, 76, 108, 140, 172});
    // A count the client has no pages for, or a negative one, leaves out what doesn't exist.
    CHECK(UI::Inventory::CarriedGridOffsets(MAX_INVENTORY_EXT_COUNT + 3) == std::vector<int>{12, 76, 108, 140, 172});
    CHECK(UI::Inventory::CarriedGridOffsets(-1) == std::vector<int>{12});
}

TEST_CASE("A carried item comes from the main grid first, then from the pages in order [ui][inventory][carried items]")
{
    FakeGrids grids;
    // Nowhere: every unlocked grid is asked, in order.
    CHECK(FindIn(grids, 2) == -1);
    CHECK(grids.asked == std::vector<int>{MainGrid, FirstPage, SecondPage});

    // Only in the second page: its slot, which includes the page's first slot.
    grids.slots[SecondPage] = SecondPage + 5;
    CHECK(FindIn(grids, 2) == SecondPage + 5);

    // In both pages: the first page.
    grids.slots[FirstPage] = FirstPage + 31;
    CHECK(FindIn(grids, 2) == FirstPage + 31);

    // In the main grid too: the main grid, and no page is asked.
    grids.slots[MainGrid] = MainGrid + 63;
    grids.asked.clear();
    CHECK(FindIn(grids, 2) == MainGrid + 63);
    CHECK(grids.asked == std::vector<int>{MainGrid});
}

TEST_CASE("A carried item in a locked extension page is not taken [ui][inventory][carried items]")
{
    FakeGrids grids;
    grids.slots[ThirdPage] = ThirdPage;
    CHECK(FindIn(grids, 2) == -1);
    CHECK(grids.asked == std::vector<int>{MainGrid, FirstPage, SecondPage});
    // Once the page is unlocked, it is.
    CHECK(FindIn(grids, 3) == ThirdPage);
}
