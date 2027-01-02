// The gamepad's buttons as keys, its triggers and sticks as buttons past half travel, its left stick steering the
// walk, and the latch the on-screen controls press actions through (Core/Input/Gamepad.h, ControlActions.h).
#include "doctest.h"

#include "Core/Input/ControlActions.h"
#include "Core/Input/Gamepad.h"
#include "Core/Input/PadKeys.h"
#include "Core/Input/VirtualStick.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>

namespace
{
SDL_Event Button(SDL_GamepadButton button, bool down)
{
    SDL_Event event{};
    event.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.button = static_cast<Uint8>(button);
    event.gbutton.down = down;
    return event;
}

SDL_Event Axis(SDL_GamepadAxis axis, float share)
{
    SDL_Event event{};
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.axis = static_cast<Uint8>(axis);
    event.gaxis.value = static_cast<Sint16>(share * 32767.f);
    return event;
}

// Each case starts from a pad at rest.
struct Rest
{
    Rest()
    {
        Core::Input::Gamepad::SetWalkQuery(nullptr);
        Core::Input::Gamepad::Reset();
        Core::Input::Gamepad::ClearPressEdges();
        Core::Input::Gamepad::NoteOtherInput();
        Core::Input::ControlActions::ReleaseAll();
        Core::Input::ControlActions::ClearPressed();
    }
    ~Rest()
    {
        Core::Input::Gamepad::SetWalkQuery(nullptr);
        Core::Input::Gamepad::Reset();
    }
};
} // namespace

TEST_CASE("a pad's button is a key: held while down, and a tap between two frames still counts once")
{
    using namespace Core::Input;
    Rest rest;
    CHECK(Gamepad::HandleEvent(Button(SDL_GAMEPAD_BUTTON_SOUTH, true)));
    CHECK(Gamepad::IsDown(PadA));
    CHECK(Gamepad::InUse());
    CHECK(Gamepad::HandleEvent(Button(SDL_GAMEPAD_BUTTON_SOUTH, false)));
    // Let go before the frame read it: the press edge keeps it down until the frame ends.
    CHECK(Gamepad::IsDown(PadA));
    Gamepad::ClearPressEdges();
    CHECK_FALSE(Gamepad::IsDown(PadA));
    CHECK_FALSE(Gamepad::IsDown('A'));

    // A key, a click or a finger ends playing with the pad.
    Gamepad::NoteOtherInput();
    CHECK_FALSE(Gamepad::InUse());
}

TEST_CASE("a trigger is a button past half travel, with some give before it lets go")
{
    using namespace Core::Input;
    Rest rest;
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.3f));
    CHECK_FALSE(Gamepad::IsDown(PadRT));
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.8f));
    CHECK(Gamepad::IsDown(PadRT));
    Gamepad::ClearPressEdges();
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.f));
    CHECK_FALSE(Gamepad::IsDown(PadRT));
}

TEST_CASE("the left stick steers the walk while it points somewhere, unless something else has the pad")
{
    using namespace Core::Input;
    Rest rest;
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_LEFTY, -1.f));
    REQUIRE(VirtualStick::Active());
    // Pushed away from the player is up on the screen.
    CHECK(VirtualStick::Up() > 0.9f);
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_LEFTY, 0.f));
    CHECK_FALSE(VirtualStick::Active());

    // A stick resting in its dead zone does not walk.
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_LEFTX, 0.1f));
    CHECK_FALSE(VirtualStick::Active());

    Gamepad::SetWalkQuery([] { return false; });
    Gamepad::HandleEvent(Axis(SDL_GAMEPAD_AXIS_LEFTX, 1.f));
    CHECK_FALSE(VirtualStick::Active());
}

TEST_CASE("a script presses a pad's button as the pad would")
{
    using namespace Core::Input;
    Rest rest;
    Gamepad::Inject(PadR3, true);
    CHECK(Gamepad::IsDown(PadR3));
    Gamepad::Inject(PadR3, false);
    Gamepad::ClearPressEdges();
    CHECK_FALSE(Gamepad::IsDown(PadR3));
    // Only pad buttons go to the pad.
    Gamepad::Inject('R', true);
    CHECK_FALSE(Gamepad::IsDown('R'));
}

TEST_CASE("an on-screen control presses an action for one frame and holds it until it comes up")
{
    using namespace Core::Input;
    Rest rest;
    ControlActions::Press(7);
    CHECK(ControlActions::WasPressed(7));
    CHECK(ControlActions::IsHeld(7));
    ControlActions::ClearPressed();
    CHECK_FALSE(ControlActions::WasPressed(7));
    CHECK(ControlActions::IsHeld(7));
    ControlActions::Release(7);
    CHECK_FALSE(ControlActions::IsHeld(7));

    // A tap (press and release in one frame) still reads as pressed that frame.
    ControlActions::Press(3);
    ControlActions::Release(3);
    CHECK(ControlActions::WasPressed(3));
    CHECK_FALSE(ControlActions::IsHeld(3));
}
