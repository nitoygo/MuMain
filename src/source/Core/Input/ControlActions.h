#pragma once

// Actions an on-screen control presses (a touch button): the action counts as a key's chord would,
// pressed in the frame the control goes down and held until it comes up, with no key involved.
// Core::Input::IsActionPressed() / IsActionDown() read them by the action's index (ActionId::value).
namespace Core::Input::ControlActions
{
void Press(int action);
void Release(int action);
void ReleaseAll();
[[nodiscard]] bool WasPressed(int action);
[[nodiscard]] bool IsHeld(int action);
// Once a frame, with the key edges (ClearPressEdges()).
void ClearPressed();
} // namespace Core::Input::ControlActions
