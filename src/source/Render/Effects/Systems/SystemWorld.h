#pragma once

#include "Data/GameData/EffectData/Systems/SystemJson.h"
#include "Render/Effects/Systems/SystemRuntime.h"

#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Render::Effects::Systems
{
// The modules and renderers systems can use, by name.
class ModuleRegistry
{
public:
    void Add(ModuleDefinition definition);
    const ModuleDefinition* Find(std::string_view name) const;
    // For reading system files (SystemJson.h).
    Data::Effects::Systems::ModuleLookup Lookup() const;
    std::span<const ModuleDefinition> All() const;

private:
    std::vector<ModuleDefinition> m_modules;
};

// Adds the modules and renderers that ship with the game (BuiltInModules.cpp lists them).
void AddBuiltInModules(ModuleRegistry& registry);

using StepList = std::vector<std::unique_ptr<Step>>;

struct CompiledEvent
{
    Data::Effects::Systems::EventKind on = Data::Effects::Systems::EventKind::SystemStart;
    StepList actions;
};

struct CompiledEmitter
{
    const Data::Effects::Systems::EmitterAsset* asset = nullptr;
    StepList spawn;
    StepList initialize;
    StepList update;
    StepList renderers;
    std::vector<CompiledEvent> events;
};

struct CompiledSystem
{
    const Data::Effects::Systems::SystemAsset* asset = nullptr;
    std::vector<CompiledEmitter> emitters;
    std::vector<CompiledEvent> events;
};

// How a system is started: where, facing which way, following what, with which parameters (by name; the rest take
// their defaults).
struct SpawnRequest
{
    Vec3 origin{};
    float facing = 0.f;
    const OBJECT* owner = nullptr;
    std::vector<std::pair<std::string, ParameterValue>> parameters;
};

// Every playing system. The game updates it in the effect move phase and has it describe its draws in the draw
// phase (ADR 0003).
class SystemWorld
{
public:
    SystemWorld(const ModuleRegistry& modules, AssetResolver& assets);
    ~SystemWorld();
    SystemWorld(const SystemWorld&) = delete;
    SystemWorld& operator=(const SystemWorld&) = delete;

    // Compiles the library's systems, replacing what was loaded before; playing systems stop.
    void Load(Data::Effects::Systems::SystemLibrary library);
    const CompiledSystem* Find(std::string_view name) const;

    // Starts a system: it spawns its first elements at once, so they are seen this frame. False when there is no
    // system of that name or its budget is full. During an update it starts when the update is done, as Queue does.
    bool Spawn(std::string_view name, const SpawnRequest& request, const Frame& frame);
    // Advances every system by the frame's step.
    void Update(const Frame& frame);
    void Describe(const Frame& frame, Render::EffectDrawing::EffectDrawer& drawer, ModelSink* models = nullptr) const;

    int InstanceCount() const;
    // Elements of every emitter of every system.
    int ElementCount() const;
    void Clear();

    // Starts a system once the update that asks for it is done (an event's spawnSystem); at once outside an update.
    void Queue(std::string_view name, SpawnRequest request, const Frame& frame);

    // Element events, fired by the world and by modules (a ground hit).
    void FireElementEvent(Instance& instance, const CompiledEmitter& emitter, Data::Effects::Systems::EventKind kind,
                          int element, const Frame& frame);

private:
    struct PendingSpawn
    {
        std::string name;
        SpawnRequest request;
    };

    bool Start(const CompiledSystem& system, const SpawnRequest& request, const Frame& frame);
    // Starts the systems events asked for, and those their start events ask for in turn.
    void StartPending(const Frame& frame);
    void SpawnTick(Instance& instance, const Frame& frame);
    void UpdateEmitter(Instance& instance, const CompiledEmitter& emitter, EmitterState& state, const Frame& frame);
    void FireSystemEvent(Instance& instance, Data::Effects::Systems::EventKind kind, const Frame& frame);
    void RunActions(const StepList& actions, Instance& instance, const Vec3& at, const Frame& frame);
    bool Exhausted(const Instance& instance) const;

    const ModuleRegistry& m_modules;
    AssetResolver& m_assets;
    Data::Effects::Systems::SystemLibrary m_library;
    std::vector<std::unique_ptr<CompiledSystem>> m_compiled;
    std::vector<Instance> m_instances;
    std::vector<PendingSpawn> m_pending;
    bool m_updating = false;
};
} // namespace Render::Effects::Systems
