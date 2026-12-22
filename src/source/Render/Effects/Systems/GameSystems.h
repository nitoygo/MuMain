#pragma once

#include "Render/Effects/Systems/SystemWorld.h"

#include <functional>
#include <string>

class OBJECT;

// The game's effect systems (docs/effect-system.md): the modules that ship, the systems of Data/Effects/Systems, and
// how they see the game. They move with the other effects (MoveEffects) and draw with them (RenderEffects).
namespace Render::Effects::Systems
{
// A C++ hook a system's "hook" module calls by name: what data cannot say, such as a change to the game's state.
using HookFunction = std::function<void(const OBJECT* owner, const Vec3& at)>;

// Adds a hook, or replaces the one of the same name.
void AddHook(std::string name, HookFunction hook);

// Reads the system files and makes them playable; false with the problems in `errorMessage` when a file is wrong.
bool LoadGameSystems(std::string& errorMessage);

// The playing systems of the game.
SystemWorld& GameSystemWorld();

// This frame of the game, as the systems step through it: the frame step (FPS_ANIMATION_FACTOR), the clock, the game's
// random stream, its objects and terrain, its sounds and hooks.
Frame GameFrame();

// Starts a system in the game; false when no system has the name or its budget is full.
bool SpawnGameSystem(std::string_view name, const SpawnRequest& request);

// The arguments of a CreateEffect call whose type plays a system (EffectTypes.json "system"). The system starts at the
// position, facing Angle[2], owned by the owner; its parameters of these names, when it declares them, get them:
// "owner" (object), "light" (color), "angle" (vector, degrees), "scale" (number, the call's own: 0 when the call left
// it out), "subType" (number).
struct EffectCall
{
    Vec3 position{};
    Vec3 angle{};
    Vec3 light{1.f, 1.f, 1.f};
    int subType = 0;
    const OBJECT* owner = nullptr;
    float scale = 0.f;
};

// Starts the system in the place of the effect the call would have created.
bool PlayForEffectCall(std::string_view system, const EffectCall& call);

// Moves every playing system one frame; MoveEffects calls it.
void UpdateGameSystems();

// Describes the draws of every playing system to the active effect drawer; RenderEffects calls it.
void DrawGameSystems();
} // namespace Render::Effects::Systems
