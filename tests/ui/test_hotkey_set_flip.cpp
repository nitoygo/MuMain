#include "doctest.h"

#include "UI/HUD/Skills/HotkeySetFlip.h"

using UI::Skills::HotkeySetFlip;
using UI::Skills::HotkeySetFlipHoldMs;

TEST_CASE("Hotkey set flip: the flip button shows the other skill set while the current skill stays [ui][skills]")
{
    HotkeySetFlip flip;
    CHECK_FALSE(flip.ShownSet(12).has_value());

    // 1-5 shown, the button pressed: 6-0 until skill 12 stops being current.
    flip.Toggle(12, false);
    REQUIRE(flip.ShownSet(12).has_value());
    CHECK(*flip.ShownSet(12));
    CHECK(*flip.ShownSet(12));

    // Pressed again: back to 1-5, still held while 12 is current.
    flip.Toggle(12, true);
    REQUIRE(flip.ShownSet(12).has_value());
    CHECK_FALSE(*flip.ShownSet(12));
}

TEST_CASE("Hotkey set flip: a new current skill ends the flip, and it does not come back [ui][skills]")
{
    HotkeySetFlip flip;
    flip.Toggle(12, false);
    CHECK_FALSE(flip.ShownSet(30).has_value());
    CHECK_FALSE(flip.ShownSet(12).has_value());
}

TEST_CASE("Hotkey set flip: the button held down opens the skill list once, and its click does not flip [ui][skills]")
{
    HotkeySetFlip flip;
    CHECK_FALSE(flip.HeldToOpenList(1000));

    flip.Press(1000);
    CHECK_FALSE(flip.HeldToOpenList(1000 + HotkeySetFlipHoldMs - 1));
    CHECK(flip.HeldToOpenList(1000 + HotkeySetFlipHoldMs));
    // Once per press, however long it stays.
    CHECK_FALSE(flip.HeldToOpenList(1000 + 3 * HotkeySetFlipHoldMs));
    // The release's click is swallowed; the next click flips again.
    CHECK_FALSE(flip.TakeClick());
    CHECK(flip.TakeClick());
}

TEST_CASE("Hotkey set flip: a short click or the pointer moved off does not open the skill list [ui][skills]")
{
    HotkeySetFlip flip;
    flip.Press(0);
    CHECK(flip.TakeClick());
    CHECK_FALSE(flip.HeldToOpenList(HotkeySetFlipHoldMs));

    flip.Press(0);
    flip.Leave();
    CHECK_FALSE(flip.HeldToOpenList(HotkeySetFlipHoldMs));
}

TEST_CASE("Hotkey set flip: press and leave time the press, a click flips [ui][skills]")
{
    HotkeySetFlip flip;
    // A click with 1-5 shown flips to 6-0 for skill 12.
    flip.OnEvent("press", 0, 12, false);
    flip.OnEvent("click", 10, 12, false);
    REQUIRE(flip.ShownSet(12).has_value());
    CHECK(*flip.ShownSet(12));

    // Held until the list opened: its click does not flip back.
    flip.OnEvent("press", 1000, 12, true);
    CHECK(flip.HeldToOpenList(1000 + HotkeySetFlipHoldMs));
    flip.OnEvent("click", 1000 + HotkeySetFlipHoldMs + 10, 12, true);
    CHECK(*flip.ShownSet(12));

    // Left: the press no longer opens the list.
    flip.OnEvent("press", 5000, 12, true);
    flip.OnEvent("leave", 5010, 12, true);
    CHECK_FALSE(flip.HeldToOpenList(5000 + HotkeySetFlipHoldMs));

    // No hero: a click flips nothing.
    HotkeySetFlip none;
    none.OnEvent("click", 0, std::nullopt, false);
    CHECK_FALSE(none.ShownSet(12).has_value());
}

TEST_CASE("Hotkey set flip: only a click flips, not an unknown phase [ui][skills]")
{
    HotkeySetFlip flip;
    flip.OnEvent("press", 0, 12, false);
    flip.OnEvent("clik", 10, 12, false);
    CHECK_FALSE(flip.ShownSet(12).has_value());
    flip.OnEvent("click", 20, 12, false);
    CHECK(flip.ShownSet(12).has_value());
}
