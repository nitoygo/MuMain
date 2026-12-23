#include "stdafx.h"

#include "Render/Effects/Systems/SystemWorld.h"

#include "Render/Effects/Systems/SystemValueReader.h"
#include "Data/GameData/Common/ShapeClock.h"

#include <algorithm>
#include <cmath>

namespace Render::Effects::Systems
{
using Data::Effects::Systems::CurveDomain;
using Data::Effects::Systems::EventKind;
using Data::Effects::Systems::Interpolation;
using Data::Effects::Systems::Space;

// ---- elements ----------------------------------------------------------------------------------------------------

void Elements::Reserve(int capacity)
{
    const auto size = static_cast<size_t>(capacity);
    position.resize(size);
    velocity.resize(size);
    rotation.resize(size);
    age.resize(size);
    lifetime.resize(size);
    scale.resize(size);
    frame.resize(size);
    color.resize(size);
    seed.resize(size);
    flags.resize(size);
    count = std::min(count, capacity);
}

int Elements::Capacity() const
{
    return static_cast<int>(position.size());
}

int Elements::Add()
{
    if (count >= Capacity())
    {
        return -1;
    }
    const auto i = static_cast<size_t>(count);
    position[i] = {};
    velocity[i] = {};
    rotation[i] = {};
    age[i] = 0.f;
    lifetime[i] = EndlessLife;
    scale[i] = 1.f;
    frame[i] = 0.f;
    color[i] = {1.f, 1.f, 1.f, 1.f};
    seed[i] = 0;
    flags[i] = 0;
    return count++;
}

void Elements::RemoveExpired()
{
    int kept = 0;
    for (int i = 0; i < count; ++i)
    {
        if (age[static_cast<size_t>(i)] >= lifetime[static_cast<size_t>(i)])
        {
            continue;
        }
        if (kept != i)
        {
            const auto to = static_cast<size_t>(kept);
            const auto from = static_cast<size_t>(i);
            position[to] = position[from];
            velocity[to] = velocity[from];
            rotation[to] = rotation[from];
            age[to] = age[from];
            lifetime[to] = lifetime[from];
            scale[to] = scale[from];
            frame[to] = frame[from];
            color[to] = color[from];
            seed[to] = seed[from];
            flags[to] = flags[from];
        }
        ++kept;
    }
    count = kept;
}

void Elements::Clear()
{
    count = 0;
}

// ---- randomness and steps ----------------------------------------------------------------------------------------

int Step::Spawn(Instance&, EmitterState&, int, const Frame&)
{
    return 0;
}

bool Step::Exhausted(const Instance&) const
{
    return false;
}

void Step::Apply(ElementRange&) {}

void Step::Act(EventInput&) {}

void Step::Describe(DrawInput&) const {}

// ---- values ------------------------------------------------------------------------------------------------------

float HashUnit(std::uint32_t seed, std::uint32_t salt, std::uint32_t component)
{
    // A 32-bit mix (lowbias32): every input bit reaches every output bit.
    std::uint32_t x = seed ^ (salt * 0x9E3779B9u) ^ (component * 0x85EBCA6Bu);
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return static_cast<float>(x >> 8) / static_cast<float>(1u << 24);
}

Components SampleCurve(const Data::Effects::Systems::Curve& curve, float at)
{
    const auto& keys = curve.keys;
    if (at <= keys.front().at)
    {
        return keys.front().value;
    }
    if (at >= keys.back().at)
    {
        return keys.back().value;
    }
    const auto next = std::ranges::upper_bound(keys, at, {}, &Data::Effects::Systems::CurveKey::at);
    const auto& b = *next;
    const auto& a = *(next - 1);
    if (curve.interpolation == Interpolation::Step)
    {
        return a.value;
    }
    float t = (at - a.at) / (b.at - a.at);
    if (curve.interpolation == Interpolation::Smooth)
    {
        t = t * t * (3.f - 2.f * t);
    }
    Components value{};
    for (size_t i = 0; i < value.size(); ++i)
    {
        value[i] = a.value[i] + (b.value[i] - a.value[i]) * t;
    }
    return value;
}

ValueReader::ValueReader(const Data::Effects::Systems::Value* value, std::uint32_t salt) : m_value(value), m_salt(salt)
{
}

Components ValueReader::At(const ElementRange& range, int element) const
{
    if (!range.birth)
    {
        return AtElement(range.elements, element, range.instance, range.frame);
    }
    return Evaluate(range.instance, range.frame, 0.f, 0.f, true, range.elements.seed[static_cast<size_t>(element)]);
}

Components ValueReader::AtElement(const Elements& elements, int element, const Instance& instance,
                                  const Frame& frame) const
{
    const auto i = static_cast<size_t>(element);
    const float lifetime = elements.lifetime[i];
    const float age = elements.age[i];
    const float life = std::isfinite(lifetime) && lifetime > 0.f ? std::clamp(age / lifetime, 0.f, 1.f) : 0.f;
    return Evaluate(instance, frame, life, age, false, elements.seed[i]);
}

Components ValueReader::AtSystem(const Instance& instance, const Frame& frame) const
{
    return Evaluate(instance, frame, 0.f, 0.f, true, 0);
}

Components ValueReader::Evaluate(const Instance& instance, const Frame& frame, float life, float age, bool roll,
                                 std::uint32_t seed) const
{
    using namespace Data::Effects::Systems;
    if (m_value == nullptr)
    {
        return {};
    }
    const int components = static_cast<int>(m_value->size);
    if (const auto* constant = std::get_if<Constant>(&m_value->form))
    {
        return constant->value;
    }
    if (const auto* range = std::get_if<Range>(&m_value->form))
    {
        Components value = range->min;
        for (int c = 0; c < components; ++c)
        {
            const float unit = roll && frame.random != nullptr ? frame.random->Unit()
                                                               : HashUnit(seed, m_salt, static_cast<std::uint32_t>(c));
            const auto i = static_cast<size_t>(c);
            value[i] = range->min[i] + (range->max[i] - range->min[i]) * unit;
        }
        return value;
    }
    if (const auto* curve = std::get_if<Curve>(&m_value->form))
    {
        const float at = curve->over == CurveDomain::Life  ? life
                         : curve->over == CurveDomain::Age ? age
                                                           : static_cast<float>(instance.age);
        return SampleCurve(*curve, at);
    }
    if (const auto* shape = std::get_if<Data::Shape>(&m_value->form))
    {
        return {Data::ShapeAtClock(*shape, frame.clockMs), 0.f, 0.f, 1.f};
    }
    if (const auto* ref = std::get_if<ParameterRef>(&m_value->form))
    {
        if (ref->index >= 0 && static_cast<size_t>(ref->index) < instance.parameters.size())
        {
            if (const auto* numbers = std::get_if<Components>(&instance.parameters[static_cast<size_t>(ref->index)]))
            {
                return *numbers;
            }
        }
    }
    return {};
}

// ---- modules -----------------------------------------------------------------------------------------------------

void ModuleRegistry::Add(ModuleDefinition definition)
{
    m_modules.push_back(std::move(definition));
}

const ModuleDefinition* ModuleRegistry::Find(std::string_view name) const
{
    const auto found = std::ranges::find(m_modules, name, [](const ModuleDefinition& d) { return d.spec.name; });
    return found == m_modules.end() ? nullptr : &*found;
}

Data::Effects::Systems::ModuleLookup ModuleRegistry::Lookup() const
{
    return [this](std::string_view name) -> const Data::Effects::Systems::ModuleSpec*
    {
        const ModuleDefinition* definition = Find(name);
        return definition != nullptr ? &definition->spec : nullptr;
    };
}

std::span<const ModuleDefinition> ModuleRegistry::All() const
{
    return m_modules;
}

// ---- the world ---------------------------------------------------------------------------------------------------

namespace
{
StepList CompileList(const ModuleRegistry& modules, AssetResolver& assets,
                     const Data::Effects::Systems::SystemAsset& system,
                     const std::vector<Data::Effects::Systems::ModuleUse>& uses)
{
    StepList steps;
    for (const auto& use : uses)
    {
        const ModuleDefinition* definition = modules.Find(use.module);
        // The library was read with this registry's specs, so every module is known.
        steps.push_back(definition->compile({use, system, assets}));
    }
    return steps;
}

std::vector<CompiledEvent> CompileEvents(const ModuleRegistry& modules, AssetResolver& assets,
                                         const Data::Effects::Systems::SystemAsset& system,
                                         const std::vector<Data::Effects::Systems::EventHandler>& handlers)
{
    std::vector<CompiledEvent> events;
    for (const auto& handler : handlers)
    {
        events.push_back({handler.on, CompileList(modules, assets, system, handler.actions)});
    }
    return events;
}

ParameterValue DefaultOf(const Data::Effects::Systems::ParameterDecl& decl)
{
    using namespace Data::Effects::Systems;
    if (const auto* value = std::get_if<Value>(&decl.defaultValue))
    {
        return std::get<Constant>(value->form).value;
    }
    if (const auto* text = std::get_if<std::string>(&decl.defaultValue))
    {
        return *text;
    }
    if (const auto* flag = std::get_if<bool>(&decl.defaultValue))
    {
        return *flag;
    }
    return std::monostate{};
}
} // namespace

SystemWorld::SystemWorld(const ModuleRegistry& modules, AssetResolver& assets) : m_modules(modules), m_assets(assets) {}

SystemWorld::~SystemWorld() = default;

void SystemWorld::Load(Data::Effects::Systems::SystemLibrary library)
{
    Clear();
    m_compiled.clear();
    m_library = std::move(library);
    for (const auto& system : m_library.systems)
    {
        auto compiled = std::make_unique<CompiledSystem>();
        compiled->asset = &system;
        for (const auto& emitter : system.emitters)
        {
            CompiledEmitter& target = compiled->emitters.emplace_back();
            target.asset = &emitter;
            target.spawn = CompileList(m_modules, m_assets, system, emitter.spawn);
            target.initialize = CompileList(m_modules, m_assets, system, emitter.initialize);
            target.update = CompileList(m_modules, m_assets, system, emitter.update);
            target.renderers = CompileList(m_modules, m_assets, system, emitter.renderers);
            target.events = CompileEvents(m_modules, m_assets, system, emitter.events);
        }
        compiled->events = CompileEvents(m_modules, m_assets, system, system.events);
        m_compiled.push_back(std::move(compiled));
    }
}

const CompiledSystem* SystemWorld::Find(std::string_view name) const
{
    const auto found = std::ranges::find_if(m_compiled, [name](const auto& c) { return c->asset->name == name; });
    return found == m_compiled.end() ? nullptr : found->get();
}

bool SystemWorld::Spawn(std::string_view name, const SpawnRequest& request, const Frame& frame)
{
    const CompiledSystem* system = Find(name);
    if (system == nullptr)
    {
        return false;
    }
    // The game's code can start a system while the systems update (a system creates an effect type that plays one):
    // it starts after them, so the instance list does not move under the update.
    if (m_updating)
    {
        m_pending.push_back({std::string(name), request});
        return true;
    }
    return Start(*system, request, frame);
}

void SystemWorld::Queue(std::string_view name, SpawnRequest request, const Frame& frame)
{
    if (!m_updating)
    {
        Spawn(name, request, frame);
        return;
    }
    m_pending.push_back({std::string(name), std::move(request)});
}

bool SystemWorld::Start(const CompiledSystem& system, const SpawnRequest& request, const Frame& frame)
{
    const auto& asset = *system.asset;
    if (asset.budget.maxInstances > 0)
    {
        const auto playing =
            std::ranges::count_if(m_instances, [&system](const Instance& i) { return i.system == &system; });
        if (playing >= asset.budget.maxInstances)
        {
            return false;
        }
    }

    Instance instance;
    instance.system = &system;
    instance.origin = request.origin;
    instance.facing = request.facing;
    instance.owner = request.owner;
    for (const auto& decl : asset.parameters)
    {
        instance.parameters.push_back(DefaultOf(decl));
    }
    for (const auto& [name, value] : request.parameters)
    {
        const auto found = std::ranges::find(asset.parameters, name, &Data::Effects::Systems::ParameterDecl::name);
        if (found != asset.parameters.end())
        {
            instance.parameters[static_cast<size_t>(found - asset.parameters.begin())] = value;
        }
    }
    instance.emitters.resize(system.emitters.size());
    for (size_t e = 0; e < system.emitters.size(); ++e)
    {
        instance.emitters[e].elements.Reserve(system.emitters[e].asset->capacity);
        instance.emitters[e].spawnCarry.assign(system.emitters[e].spawn.size(), 0.0);
    }

    // Systems the start event spawns wait, so the instance list does not move under `started`.
    const bool nested = m_updating;
    m_updating = true;
    m_instances.push_back(std::move(instance));
    Instance& started = m_instances.back();
    FireSystemEvent(started, EventKind::SystemStart, frame);
    SpawnTick(started, frame);
    m_updating = nested;
    if (!nested)
    {
        StartPending(frame);
    }
    return true;
}

void SystemWorld::StartPending(const Frame& frame)
{
    // Start events that start systems whose start events start systems...: a chain this deep is a loop in the data
    // (a system that starts itself), cut off rather than run forever.
    constexpr int MaxNesting = 16;
    m_updating = true;
    for (int depth = 0; depth < MaxNesting && !m_pending.empty(); ++depth)
    {
        std::vector<PendingSpawn> pending;
        pending.swap(m_pending);
        for (const PendingSpawn& spawn : pending)
        {
            if (const CompiledSystem* system = Find(spawn.name))
            {
                Start(*system, spawn.request, frame);
            }
        }
    }
    m_pending.clear();
    m_updating = false;
}

void SystemWorld::SpawnTick(Instance& instance, const Frame& frame)
{
    const CompiledSystem& system = *instance.system;
    for (size_t e = 0; e < system.emitters.size(); ++e)
    {
        const CompiledEmitter& emitter = system.emitters[e];
        EmitterState& state = instance.emitters[e];
        int wanted = 0;
        for (size_t s = 0; s < emitter.spawn.size(); ++s)
        {
            wanted += emitter.spawn[s]->Spawn(instance, state, static_cast<int>(s), frame);
        }
        const int first = state.elements.count;
        for (int n = 0; n < wanted; ++n)
        {
            const int i = state.elements.Add();
            if (i < 0)
            {
                break;
            }
            state.elements.seed[static_cast<size_t>(i)] =
                frame.random != nullptr
                    ? static_cast<std::uint32_t>(frame.random->Below(1 << 15)) * 65599u + static_cast<std::uint32_t>(i)
                    : static_cast<std::uint32_t>(i);
            if (emitter.asset->space == Space::World)
            {
                state.elements.position[static_cast<size_t>(i)] = instance.origin;
            }
        }
        ElementRange born{state.elements, first, state.elements.count, instance, emitter, frame, *this, true};
        for (const auto& step : emitter.initialize)
        {
            step->Apply(born);
        }
        for (int i = first; i < state.elements.count; ++i)
        {
            FireElementEvent(instance, emitter, EventKind::Born, i, frame);
        }
    }
}

void SystemWorld::UpdateEmitter(Instance& instance, const CompiledEmitter& emitter, EmitterState& state,
                                const Frame& frame)
{
    Elements& elements = state.elements;
    ElementRange all{elements, 0, elements.count, instance, emitter, frame, *this, false};
    for (const auto& step : emitter.update)
    {
        step->Apply(all);
    }
    // The fixed tail of every update: age, then move by the velocity.
    for (int i = 0; i < elements.count; ++i)
    {
        const auto k = static_cast<size_t>(i);
        elements.age[k] += frame.step;
        for (size_t axis = 0; axis < 3; ++axis)
        {
            elements.position[k][axis] += elements.velocity[k][axis] * frame.step;
        }
        if (elements.age[k] >= elements.lifetime[k])
        {
            FireElementEvent(instance, emitter, EventKind::Died, i, frame);
        }
    }
    elements.RemoveExpired();
}

void SystemWorld::Update(const Frame& frame)
{
    m_updating = true;
    for (Instance& instance : m_instances)
    {
        const CompiledSystem& system = *instance.system;
        if (instance.owner != nullptr && frame.view != nullptr)
        {
            if (frame.view->IsAlive(instance.owner))
            {
                instance.origin = frame.view->PositionOf(instance.owner);
                instance.facing = frame.view->FacingOf(instance.owner);
            }
            else if (!instance.ended)
            {
                for (size_t e = 0; e < system.emitters.size(); ++e)
                {
                    Elements& elements = instance.emitters[e].elements;
                    for (int i = 0; i < elements.count; ++i)
                    {
                        FireElementEvent(instance, system.emitters[e], EventKind::OwnerGone, i, frame);
                    }
                    elements.Clear();
                }
                instance.ended = true;
                instance.owner = nullptr;
            }
        }

        instance.previousAge = instance.age;
        instance.age += frame.step;
        for (size_t e = 0; e < system.emitters.size(); ++e)
        {
            UpdateEmitter(instance, system.emitters[e], instance.emitters[e], frame);
        }

        const auto& duration = system.asset->duration;
        if (duration && instance.age >= duration->referenceFrames)
        {
            instance.ended = true;
        }
        if (!instance.ended)
        {
            SpawnTick(instance, frame);
        }
    }

    // Systems that ended and have no elements left go, after their end event.
    for (Instance& instance : m_instances)
    {
        const bool empty =
            std::ranges::all_of(instance.emitters, [](const EmitterState& s) { return s.elements.count == 0; });
        if (!instance.ended && empty && !instance.system->asset->duration && Exhausted(instance))
        {
            instance.ended = true;
        }
        if (instance.ended && empty && instance.system != nullptr)
        {
            FireSystemEvent(instance, EventKind::SystemEnd, frame);
            instance.system = nullptr;
        }
    }
    std::erase_if(m_instances, [](const Instance& i) { return i.system == nullptr; });
    m_updating = false;
    StartPending(frame);
}

bool SystemWorld::Exhausted(const Instance& instance) const
{
    for (const CompiledEmitter& emitter : instance.system->emitters)
    {
        for (const auto& step : emitter.spawn)
        {
            if (!step->Exhausted(instance))
            {
                return false;
            }
        }
    }
    return true;
}

void SystemWorld::Describe(const Frame& frame, Render::EffectDrawing::EffectDrawer& drawer, ModelSink* models) const
{
    for (const Instance& instance : m_instances)
    {
        const CompiledSystem& system = *instance.system;
        for (size_t e = 0; e < system.emitters.size(); ++e)
        {
            const CompiledEmitter& emitter = system.emitters[e];
            DrawInput input{instance.emitters[e].elements, instance, emitter, frame, drawer, models};
            for (const auto& renderer : emitter.renderers)
            {
                renderer->Describe(input);
            }
        }
    }
}

int SystemWorld::InstanceCount() const
{
    return static_cast<int>(m_instances.size());
}

int SystemWorld::ElementCount() const
{
    int total = 0;
    for (const Instance& instance : m_instances)
    {
        for (const EmitterState& state : instance.emitters)
        {
            total += state.elements.count;
        }
    }
    return total;
}

void SystemWorld::Clear()
{
    m_instances.clear();
    m_pending.clear();
}

void SystemWorld::FireElementEvent(Instance& instance, const CompiledEmitter& emitter, EventKind kind, int element,
                                   const Frame& frame)
{
    for (const CompiledEvent& event : emitter.events)
    {
        if (event.on != kind)
        {
            continue;
        }
        const auto e = static_cast<size_t>(&emitter - instance.system->emitters.data());
        Vec3 at = instance.emitters[e].elements.position[static_cast<size_t>(element)];
        if (emitter.asset->space == Space::Owner)
        {
            for (size_t axis = 0; axis < 3; ++axis)
                at[axis] += instance.origin[axis];
        }
        RunActions(event.actions, instance, at, frame);
    }
}

void SystemWorld::FireSystemEvent(Instance& instance, EventKind kind, const Frame& frame)
{
    for (const CompiledEvent& event : instance.system->events)
    {
        if (event.on == kind)
        {
            RunActions(event.actions, instance, instance.origin, frame);
        }
    }
}

void SystemWorld::RunActions(const StepList& actions, Instance& instance, const Vec3& at, const Frame& frame)
{
    EventInput input{instance, frame, *this, at};
    for (const auto& action : actions)
    {
        action->Act(input);
    }
}
} // namespace Render::Effects::Systems
