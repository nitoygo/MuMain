#pragma once

// A theme may put a tall item grid in a pane that scrolls or clips it. The game follows where the theme
// draws the grid every frame, so a scrolled grid is hit where its cells are now drawn, but only the part
// the pane shows takes the pointer: a click on the window's header over a row scrolled out of sight must
// not reach the item there (UI::Items::GridGeometry, ReadThemeGridLayout()).
namespace UI::Items
{
// The part of a grid a scrolling pane shows, in window pixels; a zero-sized one shows it all.
struct ShownArea
{
    float x = 0.f;
    float y = 0.f;
    float width = 0.f;
    float height = 0.f;

    bool operator==(const ShownArea&) const = default;

    // The part of this one `other` shows too (a pane inside another). Where they do not meet, a speck
    // at their nearest corner: zero would mean "shows all".
    [[nodiscard]] ShownArea Within(const ShownArea& other) const
    {
        const float left = x > other.x ? x : other.x;
        const float top = y > other.y ? y : other.y;
        const float right = x + width < other.x + other.width ? x + width : other.x + other.width;
        const float bottom = y + height < other.y + other.height ? y + height : other.y + other.height;
        if (right <= left || bottom <= top)
            return {left, top, 0.001f, 0.001f};
        return {left, top, right - left, bottom - top};
    }

    // Whether (x, y) is outside the shown part (never when it shows all).
    [[nodiscard]] bool Hides(float px, float py) const
    {
        return width > 0.f && height > 0.f && (px < x || px >= x + width || py < y || py >= y + height);
    }
};
} // namespace UI::Items
