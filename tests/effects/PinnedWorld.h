#pragma once

#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInfomation.h"
#include "Engine/Object/ZzzObject.h"
#include "Core/Utilities/Random.h"
#include "Render/Models/ZzzBMD.h"
#include "Scenes/SceneCore.h"
#include "World/MapInfra/w_MapProcess.h"

#include <cstdint>
#include <memory>

namespace mu
{
class IPlatformAudio;
}

// The world the effect tests pin, so a recording gives the same values in every run and on every platform: a hero and
// a monster owner with bones of fixed values, an object and bones a slot can point at, the seed, the scene, the map
// and the clock.
namespace PinnedWorld
{
constexpr unsigned RecordSeed = 20261003;
constexpr double PinnedWorldTime = 1234567.25;
constexpr std::uint32_t PinnedEffectClock = 1234567;
constexpr int PinnedMap = 0; // Lorencia
constexpr unsigned char HeroTileX = 102;
constexpr unsigned char HeroTileY = 98;
constexpr float OwnerAngle = 45.f;
constexpr int MonsterModel = MODEL_PLAYER + 3; // any model number other than the player

using Bones = std::unique_ptr<vec34_t[]>;
constexpr int MaxActions = 256;

struct World
{
    std::unique_ptr<CHARACTER[]> characters{new CHARACTER[MAX_CHARACTERS_CLIENT + 1]{}};
    // Every character as it was set up, the hero's and the monster's whole state with them.
    std::unique_ptr<CHARACTER[]> charactersBefore{new CHARACTER[MAX_CHARACTERS_CLIENT + 1]{}};
    // Empty model slots, for code that looks up an owner's model.
    std::unique_ptr<BMD[]> models{new BMD[MAX_MODELS]};
    OBJECT patternObject; // what a slot's Owner/Target points at in pattern B
    JOINT ownerJoint{};   // what an effect's Owner points at when a joint creates it
    Bones patternBones{new vec34_t[MAX_BONES]{}};
    Bones heroBones{new vec34_t[MAX_BONES]{}};
    Bones monsterBones{new vec34_t[MAX_BONES]{}};
    OBJECT heroBefore;
    OBJECT monsterBefore;
    // The actions every model slot points at (none counted, so nothing animates by them), for code that reads or sets
    // an action's play speed.
    std::unique_ptr<Action_t[]> actions{new Action_t[MaxActions]{}};
    // The bones every model slot points at, none of them a dummy, as many as an object's bone array: a loaded model
    // has bones, and code that picks one by number leaves its result unset when the model has none.
    std::unique_ptr<Bone_t[]> bones{new Bone_t[MAX_BONES]{}};
    // The hero's stats and equipment, all zero, for code that reads CharacterMachine or CharacterAttribute.
    std::unique_ptr<CHARACTER_MACHINE> machine{new CHARACTER_MACHINE};
    // The game's map process, with no map of its own registered: a map's draw and move hooks have nothing to add.
    MapProcessPtr mapProcess = MapProcess::Make();

    CHARACTER* Hero()
    {
        return &characters[0];
    }
    CHARACTER* Monster()
    {
        return &characters[1];
    }
    // Every character as it was set up, and the owner joint live and otherwise empty: what a recording changes in one
    // (the hero's skill, target, weapon state, the joint's target) does not reach the next.
    void ResetCharacters();
    // Every model slot empty again, the owners' with their bone counts: code that transforms by a model keeps
    // its origin and scale in it.
    void ResetModels();

    World() = default;
    World(World&&) = default;
    // The model slots let go of the shared actions before they free what is theirs.
    ~World();
};

// Set up once, with the game's own CreateCharacterPointer.
World& GetWorld();

// How many draws keyed their random values by an object outside the places the pinned world names (the effect, skill
// effect, sprite, joint, particle, leaf, point, boid and fish slots, the characters, the pattern object and the owner
// joint): their values follow the object's address, which moves from process to process.
[[nodiscard]] std::uint64_t UnnamedDrawKeys();

// Pins the globals the effect code reads (the frame factor, the clock, the scene, the map, the hero, the characters,
// the audio backend, the model slots, the hero's stats, the map process, what draws key their random values by) and
// restores them afterwards.
class PinnedGlobals
{
public:
    PinnedGlobals(float frameFactor, mu::IPlatformAudio* audio);
    ~PinnedGlobals();
    PinnedGlobals(const PinnedGlobals&) = delete;
    PinnedGlobals& operator=(const PinnedGlobals&) = delete;

private:
    float m_frameFactor;
    double m_worldTime;
    EGameScene m_scene;
    int m_world;
    CHARACTER* m_hero;
    CHARACTER* m_characters;
    mu::IPlatformAudio* m_audio;
    BMD* m_models;
    CHARACTER_MACHINE* m_machine;
    CHARACTER_ATTRIBUTE* m_attribute;
    MapProcessPtr m_mapProcess;
    Random::DrawIdentity m_drawIdentity;
};
} // namespace PinnedWorld
