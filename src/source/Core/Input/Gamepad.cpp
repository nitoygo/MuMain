#include "Core/Input/Gamepad.h"

#include "Core/Input/PadKeys.h"
#include "Core/Input/VirtualStick.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>

#include <array>
#include <cmath>
#include <vector>

namespace Core::Input::Gamepad
{
namespace
{
constexpr int PadCount = PadLast - PadFirst + 1;
// A trigger or a stick direction counts as pressed past this share of its travel, and let go under the lower one,
// so a thumb resting near the line does not flicker it.
constexpr float PressAt = 0.5f;
constexpr float ReleaseAt = 0.35f;
// Under this share the left stick points nowhere (worn sticks rest off centre).
constexpr float StickDeadZone = 0.2f;

struct State
{
    std::array<bool, PadCount> held{};
    std::array<bool, PadCount> pressed{};
    std::vector<SDL_Gamepad*> pads;
    float leftX = 0.f;
    float leftY = 0.f;
    bool steering = false;
    bool inUse = false;
};

State& Pad()
{
    static State state;
    return state;
}

std::size_t Slot(int virtualKey)
{
    return static_cast<std::size_t>(virtualKey - PadFirst);
}

void SetButton(int virtualKey, bool down)
{
    State& state = Pad();
    if (down && !state.held[Slot(virtualKey)])
    {
        state.pressed[Slot(virtualKey)] = true;
        state.inUse = true;
    }
    state.held[Slot(virtualKey)] = down;
}

// A trigger or a stick direction as a button, with the hysteresis above.
void SetAnalogButton(int virtualKey, float amount)
{
    const bool held = Pad().held[Slot(virtualKey)];
    if (!held && amount >= PressAt)
        SetButton(virtualKey, true);
    else if (held && amount < ReleaseAt)
        SetButton(virtualKey, false);
}

int KeyOfButton(int button)
{
    switch (button)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return PadA;
    case SDL_GAMEPAD_BUTTON_EAST:
        return PadB;
    case SDL_GAMEPAD_BUTTON_WEST:
        return PadX;
    case SDL_GAMEPAD_BUTTON_NORTH:
        return PadY;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return PadLB;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return PadRB;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return PadUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return PadDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return PadLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return PadRight;
    case SDL_GAMEPAD_BUTTON_START:
        return PadMenu;
    case SDL_GAMEPAD_BUTTON_BACK:
        return PadView;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        return PadL3;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return PadR3;
    default:
        return 0;
    }
}

float Share(Sint16 value)
{
    return std::fmax(-1.f, static_cast<float>(value) / 32767.f);
}

// The left stick walks while it points somewhere; it lets go of the walk only when it took it, so the on-screen
// stick keeps steering while the pad rests.
WalkQuery g_walkQuery = nullptr;

void SteerWithLeftStick()
{
    State& state = Pad();
    const float length = std::sqrt(state.leftX * state.leftX + state.leftY * state.leftY);
    if (length >= StickDeadZone)
        state.inUse = true;
    const bool mayWalk = g_walkQuery == nullptr || g_walkQuery();
    if (length >= StickDeadZone && mayWalk)
    {
        // Screen up is the stick pushed away, SDL's negative Y.
        VirtualStick::Set(state.leftX, -state.leftY);
        state.steering = true;
        state.inUse = true;
    }
    else if (state.steering)
    {
        VirtualStick::Release();
        state.steering = false;
    }
}

void HandleAxis(int axis, float value)
{
    State& state = Pad();
    switch (axis)
    {
    case SDL_GAMEPAD_AXIS_LEFTX:
        state.leftX = value;
        SetAnalogButton(PadLSRight, value);
        SetAnalogButton(PadLSLeft, -value);
        SteerWithLeftStick();
        break;
    case SDL_GAMEPAD_AXIS_LEFTY:
        state.leftY = value;
        SetAnalogButton(PadLSDown, value);
        SetAnalogButton(PadLSUp, -value);
        SteerWithLeftStick();
        break;
    case SDL_GAMEPAD_AXIS_RIGHTX:
        SetAnalogButton(PadRSRight, value);
        SetAnalogButton(PadRSLeft, -value);
        break;
    case SDL_GAMEPAD_AXIS_RIGHTY:
        SetAnalogButton(PadRSDown, value);
        SetAnalogButton(PadRSUp, -value);
        break;
    case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
        SetAnalogButton(PadLT, value);
        break;
    case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
        SetAnalogButton(PadRT, value);
        break;
    default:
        break;
    }
}
} // namespace

bool HandleEvent(const SDL_Event& event)
{
    State& state = Pad();
    switch (event.type)
    {
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_Gamepad* pad = SDL_OpenGamepad(event.gdevice.which))
            state.pads.push_back(pad);
        return true;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (auto it = state.pads.begin(); it != state.pads.end(); ++it)
        {
            if (SDL_GetGamepadID(*it) == event.gdevice.which)
            {
                SDL_CloseGamepad(*it);
                state.pads.erase(it);
                break;
            }
        }
        // Whatever it held lets go.
        Reset();
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (const int key = KeyOfButton(event.gbutton.button))
            SetButton(key, event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
        return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        HandleAxis(event.gaxis.axis, Share(event.gaxis.value));
        return true;
    default:
        return false;
    }
}

bool IsDown(int virtualKey)
{
    if (!IsPadKey(virtualKey))
        return false;
    const State& state = Pad();
    return state.held[Slot(virtualKey)] || state.pressed[Slot(virtualKey)];
}

void ClearPressEdges()
{
    Pad().pressed.fill(false);
}

void Inject(int virtualKey, bool down)
{
    if (IsPadKey(virtualKey))
        SetButton(virtualKey, down);
}

bool InUse()
{
    return Pad().inUse;
}

void NoteOtherInput()
{
    Pad().inUse = false;
}

void SetWalkQuery(WalkQuery query)
{
    g_walkQuery = query;
}

void Reset()
{
    State& state = Pad();
    state.held.fill(false);
    state.pressed.fill(false);
    state.leftX = 0.f;
    state.leftY = 0.f;
    if (state.steering)
        VirtualStick::Release();
    state.steering = false;
}
} // namespace Core::Input::Gamepad
