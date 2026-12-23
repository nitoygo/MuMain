#pragma once

#include "Data/GameData/EffectData/Systems/SystemJson.h"
#include "Data/GameData/ItemData/ItemDataIssue.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Reads Data/Effects/Cues.json (docs/effect-system.md, "Cues: when a system plays"): which systems and hooks play when
// the game reaches a phase of a skill or a monster action. The runtime reads the file through the content layer and
// hands its text here, so reading needs no disk and no runtime.
namespace Data::Effects::Cues
{
constexpr int CueFormatVersion = 1;

// When in a skill or an action a cue's steps play.
enum class CuePhase : std::uint8_t
{
    // The caster's animation starts.
    Cast,
    // A projectile flies.
    Travel,
    // The hit lands.
    Hit,
    // While a state lasts, such as a buff.
    Loop,
    // The state ends.
    End,
};
constexpr std::size_t CuePhaseCount = 5;

// "cast", "travel", "hit", "loop", "end".
std::string_view NameOf(CuePhase phase);
std::optional<CuePhase> FindCuePhase(std::string_view name);

// Who in a skill or an action a step means: where a system starts, or the object a parameter gets.
enum class CueRole : std::uint8_t
{
    // Who casts the skill or acts.
    Caster,
    // Who the skill or the action is aimed at; none for a skill aimed at a place.
    Target,
};

// "caster", "target".
std::string_view NameOf(CueRole role);
std::optional<CueRole> FindCueRole(std::string_view name);

// What the server sends that a cue answers: a skill by its number (as in Data/Skills/Skills.json), or a monster by
// its number (as in Data/Monsters/Monsters.json) and one of its animations (MonsterAnimations.h: "attack1").
struct CueTrigger
{
    enum class Kind : std::uint8_t
    {
        Skill,
        Monster,
    };
    Kind kind = Kind::Skill;
    int number = 0;
    // The monster's animation (MONSTER01_*); unused for a skill.
    int animation = 0;

    bool operator==(const CueTrigger&) const = default;
};

// A system parameter and the role whose object it gets.
struct CueParameter
{
    std::string name;
    CueRole role = CueRole::Caster;
};

// One thing a phase does: start a system at a role, or call a C++ hook there (for what changes the game's state, which
// data never does on its own). Exactly one of `system` and `hook` is set.
struct CueStep
{
    std::string system;
    std::string hook;
    // Where it plays: the role's position, facing and object. A step at the target plays nothing when there is none.
    CueRole at = CueRole::Caster;
    std::vector<CueParameter> parameters;
};

struct Cue
{
    // Its readable, dotted name ("skill.deathStab").
    std::string id;
    CueTrigger trigger;
    std::array<std::vector<CueStep>, CuePhaseCount> phases;

    const std::vector<CueStep>& StepsOf(CuePhase phase) const
    {
        return phases[static_cast<std::size_t>(phase)];
    }
};

struct CueLibrary
{
    std::vector<Cue> cues;
    std::vector<Items::ItemDataIssue> issues;

    // The cue of the trigger; null when there is none.
    const Cue* Find(const CueTrigger& trigger) const;
};

// Reads a cue file's text. Each cue is checked on its own (its id, trigger, phases and steps) and across the file (no
// two cues of one id or one trigger); a cue with a fatal problem is left out. Unknown fields are warnings.
CueLibrary ReadCues(std::string_view text, const std::string& path);

// Checks the cues against the systems they start: each system exists, and each parameter a step gives is one the
// system declares as an object.
void CheckCueSystems(const CueLibrary& cues, const Systems::SystemLibrary& systems, const std::string& path,
                     std::vector<Items::ItemDataIssue>& issues);
} // namespace Data::Effects::Cues
