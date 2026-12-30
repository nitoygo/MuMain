#pragma once

#include "Data/GameData/EffectData/Systems/SystemValues.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// An effect system as its file describes it (docs/effect-system.md): parameters, emitters made of stage modules and
// renderers, and events. Plain data: the runtime compiles it into programs once, when it is loaded.
namespace Data::Effects::Systems
{
constexpr int SystemFormatVersion = 1;

// Where a module runs. Renderers are modules of the Render stage.
enum class Stage : std::uint8_t
{
    Spawn,
    Initialize,
    Update,
    Event,
    Render,
};

// What a module parameter takes, which decides how its JSON is read.
enum class ArgKind : std::uint8_t
{
    // A Value of the parameter's size (constant, range, curve, shape or parameter).
    Value,
    Duration,
    Rate,
    // A whole number (a count, a capacity).
    Count,
    Bool,
    // One of the parameter's `choices`.
    Choice,
    // A texture's file below Data/, with its extension, as the look files write them: "Effect/flare01.jpg".
    Texture,
    // A model's file below Data/, without its extension, since the loader opens a .glb or a .bmd: "Skill/spear01".
    Model,
    // An id of Data/Audio/SoundFiles.json.
    Sound,
    // An attach point or bone name of a model (docs/glb-models.md), or {"parameter": ...}.
    AttachPoint,
    // An object: {"parameter": ...} naming an object parameter of the system.
    Object,
    // The name of another effect system.
    System,
    // The name of a C++ hook.
    Hook,
    // A type of the effect catalogues (Data/Effects/*Types.json) as "<kind>.<name>", "particle.smoke2": what a system
    // creates of the effects not moved to systems yet.
    EffectType,
};

// One parameter of a module, as the module registers it: the schema files are checked against, the editor shows and
// the module reference lists.
struct ParamSpec
{
    std::string name;
    ArgKind kind = ArgKind::Value;
    ValueSize size = ValueSize::Scalar;
    // The unit a number of it is in ("world units", "degrees", "linear colour"), for the docs and the editor.
    std::string unit;
    std::optional<float> min;
    std::optional<float> max;
    std::vector<std::string> choices;
    bool required = false;
    std::string description;
};

struct ModuleSpec
{
    std::string name;
    Stage stage = Stage::Update;
    std::vector<ParamSpec> params;
    std::string description;
};

// Finds a module by name; null when there is none. The runtime's module registry provides it, so the data layer
// knows the modules without depending on them.
using ModuleLookup = std::function<const ModuleSpec*(std::string_view name)>;

// The value of one module argument, as its ParamSpec's kind reads it.
using Arg = std::variant<std::monostate, Value, Duration, Rate, long long, bool, std::string, ParameterRef>;

// One use of a module in a stage list, or of a renderer: its arguments in the order of its spec's params, unset ones
// empty (std::monostate).
struct ModuleUse
{
    std::string module;
    std::vector<Arg> args;

    bool operator==(const ModuleUse&) const = default;
};

enum class EventKind : std::uint8_t
{
    SystemStart,
    SystemEnd,
    // Of an emitter's element.
    Born,
    Died,
    HitGround,
    OwnerGone,
};

struct EventHandler
{
    EventKind on = EventKind::SystemStart;
    std::vector<ModuleUse> actions;

    bool operator==(const EventHandler&) const = default;
};

// What a parameter of the system holds.
enum class ParameterType : std::uint8_t
{
    Number,
    Vector,
    Color,
    Object,
    AttachPoint,
    Texture,
    Model,
    Sound,
    Bool,
};

struct ParameterDecl
{
    std::string name;
    ParameterType type = ParameterType::Number;
    // The default as its type reads it; empty for an object, which a cue or the spawning code always gives.
    Arg defaultValue;

    bool operator==(const ParameterDecl&) const = default;
};

// Whether elements live in the world or move with the system's owner.
enum class Space : std::uint8_t
{
    World,
    Owner,
};

struct EmitterAsset
{
    std::string name;
    int capacity = 0;
    Space space = Space::World;
    std::vector<ModuleUse> spawn;
    std::vector<ModuleUse> initialize;
    std::vector<ModuleUse> update;
    std::vector<ModuleUse> renderers;
    std::vector<EventHandler> events;

    bool operator==(const EmitterAsset&) const = default;
};

// Limits and quality scaling (docs/effect-system.md, "Budgets and quality"); 0 or unset means no limit.
struct Budget
{
    int maxInstances = 0;
    float cullDistance = 0.f;
    // Spawn counts multiplied per quality tier.
    float classicScale = 1.f;
    float enhancedScale = 1.f;
    float webScale = 1.f;

    bool operator==(const Budget&) const = default;
};

struct SystemAsset
{
    std::string name;
    // The system this one starts from, already applied when the asset is read through LoadSystems.
    std::string extends;
    std::vector<ParameterDecl> parameters;
    // How long the system runs; unset: until its emitters have no elements left and spawn no more.
    std::optional<Duration> duration;
    std::vector<EmitterAsset> emitters;
    std::vector<EventHandler> events;
    Budget budget;

    bool operator==(const SystemAsset&) const = default;
};
} // namespace Data::Effects::Systems
