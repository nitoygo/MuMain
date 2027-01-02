#pragma once

union SDL_Event;

// The gamepads SDL reports (Xbox, PlayStation, Switch and others, mapped by SDL to one layout): their buttons as the
// virtual keys of Core/Input/PadKeys.h, held and pressed as keys are, and the left stick walking the hero through
// Core::Input::VirtualStick as the on-screen stick does. The triggers and the sticks' directions are buttons once
// pushed past half way.
namespace Core::Input::Gamepad
{
// Takes SDL's gamepad events (a pad added or removed, a button, an axis); false for any other.
bool HandleEvent(const SDL_Event& event);
// Whether the button is held, or was pressed since the last ClearPressEdges() (a tap between two frames).
[[nodiscard]] bool IsDown(int virtualKey);
void ClearPressEdges();
// A button pressed or let go by a script (the control socket), as a pad's would be.
void Inject(int virtualKey, bool down);

// Whether the player plays with the pad now: its last input came after any key, click or touch. The HUD shows the
// controller's layout while it does.
[[nodiscard]] bool InUse();
// A key, a mouse button or a finger went down: the pad is no longer what the player uses.
void NoteOtherInput();

// Every pad let go (focus lost, shutdown).
void Reset();

// Whether the left stick may walk the hero now: false while a menu has the pad (UI::Focus), so the stick does not
// walk behind a window. Without one (the default) it always may.
using WalkQuery = bool (*)();
void SetWalkQuery(WalkQuery query);
} // namespace Core::Input::Gamepad
