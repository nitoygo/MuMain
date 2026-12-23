#pragma once

#include "Data/GameData/EffectData/Cues/CueJson.h"
#include "Render/Effects/Systems/SystemWorld.h"

class OBJECT;

// Plays a cue's phase (docs/effect-system.md, "Cues: when a system plays"): starts its systems and calls its hooks.
namespace Render::Effects::Systems
{
// Someone a skill or an action involves, as the game sees them when the phase is reached.
struct CueActor
{
    // Null when there is no one in the role (a skill aimed at a place has no target).
    const OBJECT* object = nullptr;
    Vec3 position{};
    // Degrees around the up axis.
    float facing = 0.f;
};

struct CueCall
{
    CueActor caster;
    CueActor target;
};

// Starts each system of the phase at its role, with the parameters the step names given their roles' objects, and
// calls each hook at its role. A step is skipped when a role it needs has no one. How many systems started.
int PlayCuePhase(const Data::Effects::Cues::Cue& cue, Data::Effects::Cues::CuePhase phase, const CueCall& call,
                 SystemWorld& world, const Frame& frame);
} // namespace Render::Effects::Systems
