#pragma once

struct CHARACTER;
struct OBJECT;

namespace Engine::Characters
{
/// Converts a walking direction (forward/strafe: the keys' -1, 0 or 1, or how far the on-screen
/// stick points, in -1..1) and camera yaw (degrees) into an 8-way integer tile step
/// (outStepX, outStepY in {-1, 0, 1}).
void ComputeWasdTileStep(float forward, float strafe, float cameraYawDeg, int& outStepX, int& outStepY);

/// Processes one frame of keyboard walking for the local Hero: the walking actions of the key bindings
/// (Core::Input::KeyAction::WalkForward and the others), which have no key until the player gives them one.
/// Returns true if WASD is actively steering the hero this frame.
bool UpdateWasdWalk(CHARACTER* c, OBJECT* o);

/// Resets internal WASD walk state (e.g. when leaving the world).
void ResetWasdWalk();
} // namespace Engine::Characters
