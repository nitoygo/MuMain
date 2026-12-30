#pragma once

#include "Data/GameData/EffectData/Cues/CueJson.h"
#include "Data/GameData/EffectData/Systems/SystemJson.h"
#include "Render/Effects/Systems/SystemWorld.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class OBJECT;

// The game's effect systems (docs/effect-system.md): the modules that ship, the systems of Data/Effects/Systems, and
// how they see the game. They move with the other effects (MoveEffects) and draw with them (RenderEffects).
namespace Render::Effects::Systems
{
// A C++ hook a system's "hook" module calls by name: what data cannot say, such as a change to the game's state.
using HookFunction = std::function<void(const OBJECT* owner, const Vec3& at)>;

// Adds a hook, or replaces the one of the same name.
void AddHook(std::string name, HookFunction hook);

// Reads the system files and the cue file (Data/Effects/Cues.json) and makes them playable; false with the problems in
// `errorMessage` when a file is wrong.
bool LoadGameSystems(std::string& errorMessage);

// The same from files read already: the system files, the cue file's text (none: no cues) and the problems reading
// them found. The effect recorders load the shipped files this way.
bool LoadGameSystems(std::vector<Data::Effects::Systems::SystemSource> sources,
                     const std::optional<std::string>& cueText, std::vector<Data::Items::ItemDataIssue> issues,
                     std::string& errorMessage);

// Reads the system files and the cue file again (the effect type catalogue stays as it is): the playing systems stop,
// and what plays from then on plays the new files. A file that is wrong leaves the loaded systems as they were: false,
// with the problems in `errorMessage`. The `$effects reload` command and the editor's file watch call it.
bool ReloadGameSystems(std::string& errorMessage);

// Where on disk the systems and the cues are read from, every mount's place first (folders and the cue file, whether
// they exist or not): what a tool watches to reload them. Content paths are folders of the working directory on the
// desktop, where the editor runs.
std::vector<std::filesystem::path> GameSystemFileRoots();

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

// Whether the skill has a cue: its looks are data, and the code that drew them is gone.
bool HasSkillCue(int skill);

// Plays the phase of the skill's cue for the caster and its target (null for a skill aimed at a place); false when the
// skill has no cue.
bool PlaySkillCue(int skill, Data::Effects::Cues::CuePhase phase, const OBJECT* caster, const OBJECT* target);

// Plays the phase of the cue of a monster's animation (MONSTER01_*) for the monster and its target; false when it has
// none.
bool PlayMonsterCue(int monster, int animation, Data::Effects::Cues::CuePhase phase, const OBJECT* monsterObject,
                    const OBJECT* target);

// Moves every playing system one frame; MoveEffects calls it.
void UpdateGameSystems();

// Describes the draws of every playing system to the active effect drawer; RenderEffects calls it.
void DrawGameSystems();
} // namespace Render::Effects::Systems
