// An item grid as the theme lays it out: larger cells draw larger items, later rows moved make two
// blocks (SplitGrid), and a pane that scrolls or clips the grid limits where it is hit (ShownArea).
#include "stdafx.h"

#include <doctest.h>

#include "UI/Inventory/InventoryCtrl.h"
#include "UI/Inventory/ItemGridGeometry.h"
#include "UI/Inventory/ShownArea.h"
#include "UI/Inventory/SplitGrid.h"
#include "UI/Inventory/ThemeGridLayout.h"

#include <RmlUi/Core.h>

#include <string>

using UI::Items::GridGeometry;
using UI::Items::ShownArea;
using UI::Items::SplitGrid;

namespace
{
// 8 x 15 at pitch 20 from (100, 200); rows 8 to 14 drawn 180 to the right and 160 up, level with rows 0 to 6.
SplitGrid ShopGrid()
{
    return {100.f, 200.f, 20.f, 20.f, 8, 15, {8, 180.f, -160.f}};
}

struct NullRenderer : Rml::RenderInterface
{
    Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>, Rml::Span<const int>) override { return 1; }
    void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {}
    void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}
    Rml::TextureHandle LoadTexture(Rml::Vector2i&, const Rml::String&) override { return 0; }
    Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override { return 1; }
    void ReleaseTexture(Rml::TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rml::Rectanglei) override {}
};

class Fixture
{
public:
    Fixture()
    {
        Rml::SetRenderInterface(&m_Renderer);
        REQUIRE(Rml::Initialise());
        context = Rml::CreateContext("theme-grid-layout", {1920, 1080});
        REQUIRE(context != nullptr);
    }

    ~Fixture()
    {
        Rml::Shutdown();
        Rml::SetRenderInterface(nullptr);
    }

    Rml::ElementDocument* Show(const std::string& markup)
    {
        Rml::ElementDocument* document = context->LoadDocumentFromMemory(markup);
        REQUIRE(document != nullptr);
        document->Show();
        context->Update();
        context->Render();
        return document;
    }

    Rml::Context* context = nullptr;

private:
    NullRenderer m_Renderer;
};

// An 8 x 4 grid at (10, 20) of `cell` px cells, inside `#pane` when `pane` is RCSS for it; `extra` is more RCSS.
std::string GridMarkup(int cell, const std::string& extra = "", const std::string& pane = "")
{
    std::string cells;
    for (int i = 0; i < 32; ++i)
        cells += "<div class=\"item-cell\"/>";
    const std::string px = std::to_string(cell) + "px";
    const std::string grid = "<div id=\"grid\"><div class=\"cells\">" + cells + "</div></div>";
    const std::string gridPlace = pane.empty() ? "position: absolute; left: 10px; top: 20px; " : "";
    return "<rml><head><style>\nbody { width: 100%; height: 100%; }\n" + pane + "#grid { " + gridPlace +
           "width: " + std::to_string(cell * 8) + "px; height: " + std::to_string(cell * 4) +
           "px; }\n.cells { display: flex; flex-wrap: wrap; width: 100%; height: 100%; }\n"
           ".item-cell { position: relative; flex: 0 0 " + px + "; width: " + px + "; height: " + px + "; }\n" + extra +
           "</style></head><body>" + (pane.empty() ? grid : "<div id=\"pane\">" + grid + "</div>") + "</body></rml>";
}
} // namespace

TEST_CASE("a split grid finds the cells of its second block beside the first [ui][theme-grid]")
{
    const SplitGrid grid = ShopGrid();
    REQUIRE(grid.IsSplit());
    int column = -1;
    int row = -1;
    REQUIRE(grid.CellAt(105.f, 345.f, column, row));
    CHECK(column == 0);
    CHECK(row == 7);
    REQUIRE(grid.CellAt(285.f, 205.f, column, row));
    CHECK(column == 0);
    CHECK(row == 8);
    REQUIRE(grid.CellAt(439.f, 339.f, column, row));
    CHECK(column == 7);
    CHECK(row == 14);
    // Under the first block's last row, in the gap between the blocks, under the second block.
    CHECK_FALSE(grid.CellAt(105.f, 365.f, column, row));
    CHECK_FALSE(grid.CellAt(270.f, 210.f, column, row));
    CHECK_FALSE(grid.CellAt(285.f, 345.f, column, row));
}

TEST_CASE("a split grid draws each row in its own block [ui][theme-grid]")
{
    const SplitGrid grid = ShopGrid();
    const auto first = grid.CellsRect(2, 7, 1, 1);
    CHECK(first.x == doctest::Approx(140.f));
    CHECK(first.y == doctest::Approx(340.f));
    const auto second = grid.CellsRect(2, 8, 2, 3);
    CHECK(second.x == doctest::Approx(320.f));
    CHECK(second.y == doctest::Approx(200.f));
    CHECK(second.width == doctest::Approx(40.f));
    const auto bounds = grid.Bounds();
    CHECK(bounds.x == doctest::Approx(100.f));
    CHECK(bounds.y == doctest::Approx(200.f));
    CHECK(bounds.width == doctest::Approx(340.f));
    CHECK(bounds.height == doctest::Approx(160.f));
}

TEST_CASE("an item across a split grid's blocks is drawn smaller inside one of them [ui][theme-grid]")
{
    const SplitGrid grid = ShopGrid();
    float scale = 0.f;
    // 2 x 3 from row 6: two rows in the first block, one in the second -> the first block's two rows.
    const auto armor = grid.ItemRect(4, 6, 2, 3, scale);
    CHECK(scale == doctest::Approx(2.f / 3.f));
    CHECK(armor.y == doctest::Approx(320.f));
    CHECK(armor.height == doctest::Approx(40.f));
    CHECK(armor.width == doctest::Approx(40.f * 2.f / 3.f));
    CHECK(armor.x + armor.width / 2.f == doctest::Approx(100.f + 5 * 20.f));
    // 1 x 4 from row 7: one row in the first block, three in the second -> the second block's rows 8-10.
    const auto bow = grid.ItemRect(2, 7, 1, 4, scale);
    CHECK(scale == doctest::Approx(3.f / 4.f));
    CHECK(bow.y == doctest::Approx(200.f));
    CHECK(bow.height == doctest::Approx(60.f));
    CHECK(bow.x + bow.width / 2.f == doctest::Approx(280.f + 2 * 20.f + 10.f));
    // An item inside one block is drawn on its cells at full size.
    const auto helm = grid.ItemRect(2, 8, 2, 2, scale);
    CHECK(scale == doctest::Approx(1.f));
    CHECK(helm.x == doctest::Approx(320.f));
    CHECK(helm.height == doctest::Approx(40.f));
}

TEST_CASE("a point off a split grid counts in the block on its side [ui][theme-grid]")
{
    const SplitGrid grid = ShopGrid();
    int column = -1;
    int row = -1;
    // Above the second block, over its column 3: row 7 of that block's numbering.
    grid.CellOf(280.f + 3 * 20.f + 10.f, 190.f, column, row);
    CHECK(column == 3);
    CHECK(row == 7);
    // Left of the first block: column -1.
    grid.CellOf(95.f, 210.f, column, row);
    CHECK(column == -1);
    CHECK(row == 0);
}

TEST_CASE("a grid split outside its rows stays one block [ui][theme-grid]")
{
    SplitGrid grid{100.f, 200.f, 20.f, 20.f, 8, 4, {4, 180.f, -80.f}};
    CHECK_FALSE(grid.IsSplit());
    int column = -1;
    int row = -1;
    REQUIRE(grid.CellAt(259.f, 279.f, column, row));
    CHECK(row == 3);
    grid.split = {0, 180.f, -80.f};
    CHECK_FALSE(grid.IsSplit());

    GridGeometry geometry(100.f, 200.f, 20.f, 20.f, 8, 4);
    const GridGeometry unsplit = geometry;
    geometry.SetSplit(4, 180.f, -80.f);
    CHECK(geometry == unsplit);
    geometry.SetSplit(-1, 180.f, -80.f);
    CHECK(geometry == unsplit);
}

TEST_CASE("an item grid split by the theme is hit and drawn in both blocks [ui][theme-grid]")
{
    GridGeometry geometry(100.f, 200.f, 20.f, 20.f, 8, 15);
    geometry.SetSplit(8, 180.f, -160.f);
    CHECK(geometry.SplitRow() == 8);
    int column = -1;
    int row = -1;
    REQUIRE(geometry.CellAt(285.f, 205.f, column, row));
    CHECK(column == 0);
    CHECK(row == 8);
    // Where row 8 would follow in one block, nothing is now.
    CHECK_FALSE(geometry.Contains(105.f, 365.f));
    const auto bounds = geometry.Bounds();
    CHECK(bounds.width == doctest::Approx(340.f));
    CHECK(bounds.height == doctest::Approx(160.f));
    const auto cell = geometry.CellsRect(2, 8, 1, 1);
    CHECK(cell.x == doctest::Approx(320.f));
    CHECK(cell.y == doctest::Approx(200.f));
    // An item dropped by its first cell's centre lands in the second block too.
    REQUIRE(geometry.ItemCellAt(280.f, 220.f, column, row));
    CHECK(column == 0);
    CHECK(row == 9);
}

TEST_CASE("an item grid in a scrolled pane is hit only where the pane shows it [ui][theme-grid]")
{
    GridGeometry geometry(10.f, 20.f, 20.f, 20.f, 8, 4);
    geometry.SetShown({10.f, 20.f, 160.f, 50.f});
    int column = -1;
    int row = -1;
    CHECK(geometry.CellAt(15.f, 25.f, column, row));
    CHECK_FALSE(geometry.CellAt(15.f, 85.f, column, row));
    CHECK_FALSE(geometry.Contains(15.f, 85.f));
    // Drawn where it is all the same.
    CHECK(geometry.CellsRect(0, 3, 1, 1).y == doctest::Approx(80.f));
}

TEST_CASE("a theme's larger cells draw the items larger [ui][theme-grid]")
{
    Fixture fixture;
    Rml::ElementDocument* document = fixture.Show(GridMarkup(46));
    const auto layout = UI::Items::ReadThemeGridLayout(document->GetElementById("grid"), 8, 4, 46.f, 46.f);
    CHECK(layout.itemScale == doctest::Approx(2.3f));
    CHECK(layout.split.row == 0);

    UI::Items::GridGeometry geometry;
    REQUIRE(UI::Items::DrawnGridGeometry(document->GetElementById("grid"), 8, 4, 20.f, 20.f, geometry));
    CHECK(geometry.ItemScale() == doctest::Approx(2.3f));
}

TEST_CASE("a theme that moves a grid's later rows splits it there [ui][theme-grid]")
{
    Fixture fixture;
    // 20 px cells; the theme moves rows 2 and 3 200 right and 40 up.
    Rml::ElementDocument* document =
        fixture.Show(GridMarkup(20, ".item-cell:nth-child(n+17) { left: 200px; top: -40px; }\n"));
    const auto layout = UI::Items::ReadThemeGridLayout(document->GetElementById("grid"), 8, 4, 20.f, 20.f);
    CHECK(layout.itemScale == doctest::Approx(1.f));
    CHECK(layout.split.row == 2);
    CHECK(layout.split.dx == doctest::Approx(200.f));
    CHECK(layout.split.dy == doctest::Approx(-40.f));

    UI::Items::GridGeometry geometry;
    REQUIRE(UI::Items::DrawnGridGeometry(document->GetElementById("grid"), 8, 4, 20.f, 20.f, geometry));
    CHECK(geometry.SplitRow() == 2);
}

TEST_CASE("a grid of the original's cells in one block nothing clips asks for nothing [ui][theme-grid]")
{
    Fixture fixture;
    Rml::ElementDocument* document = fixture.Show(GridMarkup(20));
    const auto layout = UI::Items::ReadThemeGridLayout(document->GetElementById("grid"), 8, 4, 20.f, 20.f);
    CHECK(layout.itemScale == doctest::Approx(1.f));
    CHECK(layout.split.row == 0);
    CHECK(layout.shown == ShownArea{});
    CHECK_FALSE(layout.shown.Hides(15.f, 85.f));
    CHECK_FALSE(ShownArea{}.Hides(-100.f, 5000.f));

    const auto missing = UI::Items::ReadThemeGridLayout(nullptr, 8, 4, 20.f, 20.f);
    CHECK(missing.itemScale == doctest::Approx(1.f));
    CHECK(missing.split.row == 0);
    CHECK(missing.shown == ShownArea{});
}

TEST_CASE("a grid in a scrolling pane is hit only where the pane shows it [ui][theme-grid]")
{
    Fixture fixture;
    // 8 x 4 cells of 20 px inside a pane at (10, 20) 50 px tall that scrolls.
    Rml::ElementDocument* document = fixture.Show(GridMarkup(
        20, "", "#pane { position: absolute; left: 10px; top: 20px; width: 160px; height: 50px; overflow: auto; }\n"));
    const auto layout = UI::Items::ReadThemeGridLayout(document->GetElementById("grid"), 8, 4, 20.f, 20.f);
    CHECK(layout.shown.x == doctest::Approx(10.f));
    CHECK(layout.shown.y == doctest::Approx(20.f));
    CHECK(layout.shown.height == doctest::Approx(50.f));
    // Inside the pane: hit; below it (row 3, scrolled out of sight): not.
    CHECK_FALSE(layout.shown.Hides(15.f, 25.f));
    CHECK(layout.shown.Hides(15.f, 85.f));
}

TEST_CASE("a grid inside two clipping boxes is hit where both show it [ui][theme-grid]")
{
    const ShownArea pane{10.f, 20.f, 160.f, 50.f};
    const ShownArea grid{10.f, 20.f, 160.f, 300.f};
    CHECK(grid.Within(pane) == pane);
    CHECK(pane.Within(grid) == pane);
    // Apart: nothing is shown but a speck.
    const ShownArea apart = pane.Within({500.f, 500.f, 10.f, 10.f});
    CHECK(apart.Hides(15.f, 25.f));
    CHECK(apart.Hides(505.f, 505.f));
}

TEST_CASE("a point off a split grid counts in the block nearer to it, whichever way the blocks lie [ui][theme-grid]")
{
    int column = -1;
    int row = -1;
    // 8 x 4 at (100, 200); rows 2 and 3 drawn 40 lower, under a gap.
    const SplitGrid stacked{100.f, 200.f, 20.f, 20.f, 8, 4, {2, 0.f, 40.f}};
    stacked.CellOf(110.f, 190.f, column, row);
    CHECK(column == 0);
    CHECK(row == -1);
    stacked.CellOf(110.f, 330.f, column, row);
    CHECK(row == 4);
    // Rows 2 and 3 drawn 200 to the left, level with rows 0 and 1.
    const SplitGrid leftward{300.f, 200.f, 20.f, 20.f, 8, 4, {2, -200.f, -40.f}};
    leftward.CellOf(465.f, 205.f, column, row);
    CHECK(column == 8);
    CHECK(row == 0);
    leftward.CellOf(95.f, 205.f, column, row);
    CHECK(column == -1);
    CHECK(row == 2);
}

TEST_CASE("an item dropped where a pane has scrolled its cell out of sight lands nowhere [ui][theme-grid]")
{
    GridGeometry geometry(10.f, 20.f, 20.f, 20.f, 8, 4);
    geometry.SetShown({10.f, 20.f, 160.f, 50.f});
    int column = -1;
    int row = -1;
    CHECK(geometry.ItemCellAt(10.f, 20.f, column, row));
    // Row 3's centre is below the pane.
    CHECK_FALSE(geometry.ItemCellAt(10.f, 80.f, column, row));
    CHECK(row == 3);
}
