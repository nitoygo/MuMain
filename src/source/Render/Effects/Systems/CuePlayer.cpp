#include "stdafx.h"

#include "CuePlayer.h"

namespace Render::Effects::Systems
{
namespace
{
using Data::Effects::Cues::CueRole;

const CueActor& ActorOf(const CueCall& call, CueRole role)
{
    return role == CueRole::Caster ? call.caster : call.target;
}
} // namespace

int PlayCuePhase(const Data::Effects::Cues::Cue& cue, Data::Effects::Cues::CuePhase phase, const CueCall& call,
                 SystemWorld& world, const Frame& frame)
{
    int started = 0;
    for (const Data::Effects::Cues::CueStep& step : cue.StepsOf(phase))
    {
        const CueActor& at = ActorOf(call, step.at);
        if (at.object == nullptr)
            continue;
        if (!step.hook.empty())
        {
            if (frame.events != nullptr)
                frame.events->CallHook(step.hook, at.object, at.position);
            continue;
        }
        SpawnRequest request{.origin = at.position, .facing = at.facing, .owner = at.object};
        bool everyone = true;
        for (const Data::Effects::Cues::CueParameter& parameter : step.parameters)
        {
            const OBJECT* object = ActorOf(call, parameter.role).object;
            if (object == nullptr)
            {
                everyone = false;
                break;
            }
            request.parameters.emplace_back(parameter.name, object);
        }
        if (everyone && world.Spawn(step.system, request, frame))
            ++started;
    }
    return started;
}
} // namespace Render::Effects::Systems
