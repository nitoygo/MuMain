#pragma once

// The on-screen stick's direction, for the walk (Engine::Characters::UpdateWasdWalk): how far it
// points right and up on the screen, each in -1..1, and nothing while it is let go.
namespace Core::Input::VirtualStick
{
void Set(float right, float up);
void Release();
[[nodiscard]] bool Active();
[[nodiscard]] float Right();
[[nodiscard]] float Up();
} // namespace Core::Input::VirtualStick
