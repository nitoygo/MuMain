#pragma once

#include "Data/GameData/EffectData/EffectKind.h"
#include "Data/GameData/EffectData/Systems/SystemAsset.h"

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

class OBJECT;
class BMD;

namespace Render::EffectDrawing
{
class EffectDrawer;
}

// The runtime of effect systems (docs/effect-system.md, "Running"): elements kept as arrays of fields, modules
// compiled once into steps that run over a range of elements, and explicit inputs instead of the game's globals.
namespace Render::Effects::Systems
{
using Data::Effects::Systems::Components;
using Vec3 = std::array<float, 3>;

// An element's life when no module gives it one: it lives as long as its system.
constexpr float EndlessLife = std::numeric_limits<float>::infinity();

// States an update module sets on an element for the modules after it in the same frame (Elements::flags).
enum ElementFlag : std::uint8_t
{
    // The element reached the ground this frame (groundCollision).
    Grounded = 1u << 0,
};

// The elements of one emitter, a column per field. Positions are in world units, relative to the system's origin
// for an emitter in owner space; angles in degrees; ages and lives in reference frames.
struct Elements
{
    std::vector<Vec3> position;
    std::vector<Vec3> velocity;
    std::vector<Vec3> rotation;
    std::vector<float> age;
    std::vector<float> lifetime;
    std::vector<float> scale;
    std::vector<float> frame;
    std::vector<Components> color;
    // Rolled at birth; values that vary per element after birth derive from it, so they need no more rolls.
    std::vector<std::uint32_t> seed;
    // ElementFlag bits.
    std::vector<std::uint8_t> flags;
    int count = 0;

    void Reserve(int capacity);
    int Capacity() const;
    // A new element with the defaults (scale 1, white, endless life) at the end; -1 when full.
    int Add();
    // Drops the elements whose age reached their life, keeping the order of the others (the draw order).
    void RemoveExpired();
    void Clear();
};

// Where modules roll their numbers (docs/effect-system.md, "Randomness").
class RandomStream
{
public:
    virtual ~RandomStream() = default;
    // A whole number from 0 to `count` - 1.
    virtual int Below(int count) = 0;
    // A number from 0 to 1.
    virtual float Unit() = 0;
};

// The game's shared sequence (Random::Rand), so effects moved from code roll as the code rolled.
class GameRandomStream final : public RandomStream
{
public:
    int Below(int count) override;
    float Unit() override;
};

// What the game around a system looks like to it: objects, their attach points, the terrain. The game provides one;
// tests provide their own.
class GameView
{
public:
    virtual ~GameView() = default;
    virtual bool IsAlive(const OBJECT* object) const = 0;
    virtual Vec3 PositionOf(const OBJECT* object) const = 0;
    // Degrees around the up axis, as OBJECT::Angle[2].
    virtual float FacingOf(const OBJECT* object) const = 0;
    // The world position of an attach point or bone of the object's model; false when the model has neither.
    virtual bool AttachPointOf(const OBJECT* object, std::string_view point, Vec3& position) const = 0;
    virtual float TerrainHeightAt(float x, float y) const = 0;
};

// The value of one system parameter for one instance.
using ParameterValue = std::variant<std::monostate, Components, const OBJECT*, std::string, bool>;

class SystemWorld;

// A type of the effect catalogues, as CreateEffect, CreateParticle, CreateJoint or CreateSprite take it.
struct EffectTypeRef
{
    Data::Effects::EffectKind kind = Data::Effects::EffectKind::Effect;
    int type = -1;
};

// What happens outside the system when its events fire: sounds, other systems, hooks.
class EventSink
{
public:
    virtual ~EventSink() = default;
    virtual void PlaySound(int sound, const Vec3& at) = 0;
    virtual void CallHook(std::string_view hook, const OBJECT* owner, const Vec3& at) = 0;
    // Creates an effect of a type not moved to systems yet, as the code creates it: at `at`, turned by `angle`
    // (degrees around x, y and z), lit by `light`.
    virtual void CreateType(const EffectTypeRef& type, const Vec3& at, const Vec3& angle, const Vec3& light) = 0;
};

// One frame's inputs.
struct Frame
{
    // Reference frames that pass this frame (FPS_ANIMATION_FACTOR, ADR 0001).
    float step = 1.f;
    // The clock in milliseconds (WorldTime), for time shapes.
    double clockMs = 0.0;
    RandomStream* random = nullptr;
    const GameView* view = nullptr;
    EventSink* events = nullptr;
};

struct CompiledEmitter;
struct CompiledSystem;

struct EmitterState
{
    Elements elements;
    // What each rate module has not spawned yet, in parts of an element.
    std::vector<double> spawnCarry;
};

// One playing system.
struct Instance
{
    const CompiledSystem* system = nullptr;
    std::vector<ParameterValue> parameters;
    // Where the system is and which way it faces (degrees); an owner-space emitter's elements are relative to it.
    Vec3 origin{};
    float facing = 0.f;
    // The object the system follows; null for a system placed in the world.
    const OBJECT* owner = nullptr;
    // Reference frames since the start; the age the previous frame ended at, for spawns that fall between them.
    double age = 0.0;
    double previousAge = -1.0e-6;
    bool ended = false;
    std::vector<EmitterState> emitters;
};

// The elements a step works on, with what it may read.
struct ElementRange
{
    Elements& elements;
    int first = 0;
    int end = 0;
    Instance& instance;
    const CompiledEmitter& emitter;
    const Frame& frame;
    SystemWorld& world;
    // True in the Initialize stage: ranges roll from the stream there, and from the element's seed after.
    bool birth = false;
};

struct EventInput
{
    Instance& instance;
    const Frame& frame;
    SystemWorld& world;
    // Where the event happened: the element's position for element events, the origin for system events.
    Vec3 at{};
};

// Converts asset paths and sound ids into what the drawers and the sound code take.
class AssetResolver
{
public:
    virtual ~AssetResolver() = default;
    // The texture's index (Bitmaps); -1 when it cannot be loaded.
    virtual int Texture(std::string_view path) = 0;
    // The model's slot (Models); -1 when no slot holds the file.
    virtual int Model(std::string_view path) = 0;
    // The sound's number (ESound); -1 when the sound catalogue has no such id.
    virtual int Sound(std::string_view id) = 0;
    // The type of "<kind>.<name>" ("particle.smoke2") in the effect catalogues; its type is -1 when none has it.
    virtual EffectTypeRef EffectType(std::string_view kindAndName) = 0;
};

// A model drawn at an element (the mesh renderer): what the game's model drawing needs, in the systems' terms.
struct ModelInstance
{
    int model = -1;
    Vec3 position{};
    // Degrees around x, y and z, as OBJECT::Angle.
    Vec3 angle{};
    float scale = 1.f;
    Vec3 light{1.f, 1.f, 1.f};
    float alpha = 1.f;
    // The mesh drawn bright (OBJECT::BlendMesh): -1 none, -2 every mesh.
    int blendMesh = -1;
    float blendMeshLight = 1.f;
    int action = 0;
    float animationFrame = 0.f;
};

// Draws models: the game's model drawing, or a test's record of it.
class ModelSink
{
public:
    virtual ~ModelSink() = default;
    virtual void DrawModel(const ModelInstance& model) = 0;
};

struct DrawInput
{
    const Elements& elements;
    const Instance& instance;
    const CompiledEmitter& emitter;
    const Frame& frame;
    Render::EffectDrawing::EffectDrawer& drawer;
    // Nullptr: models are not drawn (a pass that draws effects only).
    ModelSink* models = nullptr;
};

// A module compiled for one use: the stage's function does the work, the others are never called for it.
class Step
{
public:
    virtual ~Step() = default;
    // Spawn: how many elements to add this frame.
    virtual int Spawn(Instance& instance, EmitterState& state, int stepIndex, const Frame& frame);
    // Spawn: whether the step will never spawn again (a burst past its last time). A system without a duration ends
    // when every spawn step is exhausted and its elements are gone.
    virtual bool Exhausted(const Instance& instance) const;
    // Initialize and Update: changes the elements of the range.
    virtual void Apply(ElementRange& range);
    // Event: what the event does.
    virtual void Act(EventInput& input);
    // Render: describes the elements' draws.
    virtual void Describe(DrawInput& input) const;
};

// What compiling a module use can read.
struct CompileInput
{
    const Data::Effects::Systems::ModuleUse& use;
    const Data::Effects::Systems::SystemAsset& system;
    AssetResolver& assets;
};

using CompileFunction = std::unique_ptr<Step> (*)(const CompileInput& input);

struct ModuleDefinition
{
    Data::Effects::Systems::ModuleSpec spec;
    CompileFunction compile = nullptr;
};
} // namespace Render::Effects::Systems
