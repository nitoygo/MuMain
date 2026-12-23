#include "stdafx.h"

#include "Render/Effects/Systems/SystemWorld.h"

#include "Render/Effects/EffectDraw.h"
#include "Render/Effects/Systems/SystemValueReader.h"

#include <algorithm>
#include <cmath>
#include <numbers>

// The modules and renderers that ship with the game (docs/effect-system.md, "Stages"). Each is a ModuleDefinition:
// its spec (name, stage, typed parameters, what it does) and how a use of it compiles into a Step. A new module is a
// spec, a Step and one line in AddBuiltInModules.
namespace Render::Effects::Systems
{
namespace
{
using namespace Data::Effects::Systems;

// ---- parameter specs ---------------------------------------------------------------------------------------------

ParamSpec ValueParam(std::string name, ValueSize size, std::string unit, std::string description, bool required = false,
                     std::optional<float> min = {}, std::optional<float> max = {})
{
    return {std::move(name), ArgKind::Value, size, std::move(unit), min, max, {}, required, std::move(description)};
}

ParamSpec KindParam(std::string name, ArgKind kind, std::string description, bool required = false,
                    std::vector<std::string> choices = {})
{
    return {std::move(name), kind, ValueSize::Scalar, "", {}, {}, std::move(choices), required, std::move(description)};
}

ParamSpec CountParam(std::string name, std::string description, float min, float max, bool required = false)
{
    return {std::move(name), ArgKind::Count, ValueSize::Scalar, "", min, max, {}, required, std::move(description)};
}

// ---- reading a use's arguments -----------------------------------------------------------------------------------

// The arguments of a use by its spec's parameter order.
class Args
{
public:
    explicit Args(const CompileInput& input) : m_use(input.use) {}

    ValueReader Value(size_t index) const
    {
        const auto* value = std::get_if<Data::Effects::Systems::Value>(&m_use.args[index]);
        return ValueReader(value, static_cast<std::uint32_t>(index + 1));
    }
    std::optional<double> Frames(size_t index) const
    {
        const auto* duration = std::get_if<Duration>(&m_use.args[index]);
        return duration ? std::optional<double>(duration->referenceFrames) : std::nullopt;
    }
    std::optional<double> PerFrame(size_t index) const
    {
        const auto* rate = std::get_if<Rate>(&m_use.args[index]);
        return rate ? std::optional<double>(rate->perReferenceFrame) : std::nullopt;
    }
    long long Count(size_t index, long long fallback) const
    {
        const auto* count = std::get_if<long long>(&m_use.args[index]);
        return count ? *count : fallback;
    }
    bool Flag(size_t index, bool fallback) const
    {
        const auto* flag = std::get_if<bool>(&m_use.args[index]);
        return flag ? *flag : fallback;
    }
    std::string Text(size_t index, std::string fallback = {}) const
    {
        const auto* text = std::get_if<std::string>(&m_use.args[index]);
        return text ? *text : fallback;
    }
    // A parameter reference's place in the instance's parameters; -1 when the argument is not a reference.
    int Parameter(size_t index) const
    {
        const auto* ref = std::get_if<ParameterRef>(&m_use.args[index]);
        return ref ? ref->index : -1;
    }

private:
    const ModuleUse& m_use;
};

// ---- geometry ----------------------------------------------------------------------------------------------------

constexpr float DegreesToRadians = std::numbers::pi_v<float> / 180.f;

// A vector given in the facing frame (x to the right, y ahead, z up) in world axes, for a facing of `degrees` around
// the up axis as OBJECT::Angle[2] counts it: ahead is (-sin, cos), as the skill code moves things ahead of a caster.
Vec3 FromFacing(const Components& v, float degrees)
{
    const float a = degrees * DegreesToRadians;
    const float s = std::sin(a);
    const float c = std::cos(a);
    return {v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2]};
}

bool InOwnerSpace(const ElementRange& range)
{
    return range.emitter.asset->space == Space::Owner;
}

// The element's position in the world.
Vec3 WorldPosition(const Elements& elements, int i, const Instance& instance, const CompiledEmitter& emitter)
{
    Vec3 position = elements.position[static_cast<size_t>(i)];
    if (emitter.asset->space == Space::Owner)
    {
        for (size_t axis = 0; axis < 3; ++axis)
            position[axis] += instance.origin[axis];
    }
    return position;
}

const OBJECT* ObjectParameter(const Instance& instance, int index)
{
    if (index < 0 || static_cast<size_t>(index) >= instance.parameters.size())
        return nullptr;
    const auto* object = std::get_if<const OBJECT*>(&instance.parameters[static_cast<size_t>(index)]);
    return object ? *object : nullptr;
}

// ---- spawn -------------------------------------------------------------------------------------------------------

// `count` elements at `from`, then every `every` until `to`; one burst at `from` without `every`.
class BurstStep final : public Step
{
public:
    explicit BurstStep(const Args& args)
        : m_count(static_cast<int>(args.Count(0, 1))), m_every(args.Frames(1)), m_from(args.Frames(2).value_or(0.0)),
          m_to(args.Frames(3))
    {
    }

    int Spawn(Instance& instance, EmitterState&, int, const Frame&) override
    {
        return m_count * TimesBetween(instance.previousAge, instance.age);
    }

    bool Exhausted(const Instance& instance) const override
    {
        const double last = m_every ? m_to.value_or(m_from) : m_from;
        return instance.age >= last;
    }

private:
    // How many burst times fall in (after, upTo].
    int TimesBetween(double after, double upTo) const
    {
        if (!m_every || *m_every <= 0.0)
        {
            return after < m_from && m_from <= upTo ? 1 : 0;
        }
        const double last = m_to.value_or(m_from + 1.0e9);
        int times = 0;
        // The first burst time after `after`.
        double k = std::max(0.0, std::floor((after - m_from) / *m_every) + 1.0);
        for (double t = m_from + k * *m_every; t <= upTo && t <= last; t = m_from + (++k) * *m_every)
        {
            ++times;
        }
        return times;
    }

    int m_count;
    std::optional<double> m_every;
    double m_from;
    std::optional<double> m_to;
};

ModuleDefinition Burst()
{
    return {{"burst",
             Stage::Spawn,
             {CountParam("count", "elements in each burst", 1, 4096, true),
              KindParam("every", ArgKind::Duration, "time between bursts; one burst without it"),
              KindParam("from", ArgKind::Duration, "the first burst's time after the system starts (0 by default)"),
              KindParam("to", ArgKind::Duration, "no burst after this time")},
             "Spawns elements all at once, once or at a steady interval."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<BurstStep>(Args(input)); }};
}

class RateStep final : public Step
{
public:
    explicit RateStep(const Args& args) : m_perFrame(args.PerFrame(0).value_or(0.0)) {}

    int Spawn(Instance&, EmitterState& state, int index, const Frame& frame) override
    {
        double& carry = state.spawnCarry[static_cast<size_t>(index)];
        carry += m_perFrame * frame.step;
        const double whole = std::floor(carry);
        carry -= whole;
        return static_cast<int>(whole);
    }

private:
    double m_perFrame;
};

ModuleDefinition RateModule()
{
    return {{"rate",
             Stage::Spawn,
             {KindParam("rate", ArgKind::Rate, "elements per frame or per second", true)},
             "Spawns elements continuously while the system plays."},
            [](const CompileInput& input) -> std::unique_ptr<Step> { return std::make_unique<RateStep>(Args(input)); }};
}

// ---- initialize --------------------------------------------------------------------------------------------------

class LifetimeStep final : public Step
{
public:
    explicit LifetimeStep(const Args& args)
        : m_frames(static_cast<float>(args.Frames(0).value_or(0.0))),
          m_extra(static_cast<float>(args.Frames(1).value_or(0.0)))
    {
    }

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            const float extra = m_extra > 0.f && range.frame.random ? m_extra * range.frame.random->Unit() : 0.f;
            range.elements.lifetime[static_cast<size_t>(i)] = m_frames + extra;
        }
    }

private:
    float m_frames;
    float m_extra;
};

ModuleDefinition Lifetime()
{
    return {{"lifetime",
             Stage::Initialize,
             {KindParam("value", ArgKind::Duration, "how long an element lives", true),
              KindParam("randomExtra", ArgKind::Duration, "up to this much longer, rolled per element")},
             "How long each element lives."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<LifetimeStep>(Args(input)); }};
}

class AtAttachPointStep final : public Step
{
public:
    AtAttachPointStep(const Args& args, std::string fixedPoint)
        : m_object(args.Parameter(0)), m_pointParameter(args.Parameter(1)), m_point(std::move(fixedPoint))
    {
    }

    void Apply(ElementRange& range) override
    {
        const OBJECT* object = ObjectParameter(range.instance, m_object);
        if (object == nullptr || range.frame.view == nullptr)
            return;
        std::string point = m_point;
        if (m_pointParameter >= 0)
            if (const auto* text =
                    std::get_if<std::string>(&range.instance.parameters[static_cast<size_t>(m_pointParameter)]))
                point = *text;
        Vec3 at{};
        if (!range.frame.view->AttachPointOf(object, point, at))
            return;
        for (int i = range.first; i < range.end; ++i)
        {
            Vec3& position = range.elements.position[static_cast<size_t>(i)];
            for (size_t axis = 0; axis < 3; ++axis)
                position[axis] = InOwnerSpace(range) ? at[axis] - range.instance.origin[axis] : at[axis];
        }
    }

private:
    int m_object;
    int m_pointParameter;
    std::string m_point;
};

ModuleDefinition AtAttachPoint()
{
    return {{"atAttachPoint",
             Stage::Initialize,
             {KindParam("object", ArgKind::Object, "the object whose model has the point", true),
              KindParam("point", ArgKind::AttachPoint, "an attach point (\"weapon.right\") or a bone name", true)},
             "Places new elements at an attach point or bone of an object's model."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            {
                const Args args(input);
                return std::make_unique<AtAttachPointStep>(args, args.Text(1));
            }};
}

// Adds a vector to a field of the new elements, in the world's axes or the system's facing frame.
class AddVectorStep final : public Step
{
public:
    enum class Field
    {
        Position,
        Velocity,
    };

    AddVectorStep(const Args& args, Field field)
        : m_value(args.Value(0)), m_facing(args.Text(1, "facing") == "facing"), m_field(field)
    {
    }

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            const Components v = m_value.At(range, i);
            const Vec3 add = m_facing ? FromFacing(v, range.instance.facing) : Vec3{v[0], v[1], v[2]};
            Vec3& target = m_field == Field::Position ? range.elements.position[static_cast<size_t>(i)]
                                                      : range.elements.velocity[static_cast<size_t>(i)];
            for (size_t axis = 0; axis < 3; ++axis)
                target[axis] += add[axis];
        }
    }

private:
    ValueReader m_value;
    bool m_facing;
    Field m_field;
};

const std::vector<std::string> FrameChoices = {"facing", "world"};

ModuleDefinition Offset()
{
    return {{"offset",
             Stage::Initialize,
             {ValueParam("value", ValueSize::Vector3, "world units", "the offset: right, ahead, up in the facing frame",
                         true),
              KindParam("frame", ArgKind::Choice, "\"facing\" (default) or \"world\" axes", false, FrameChoices)},
             "Moves new elements by an offset."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<AddVectorStep>(Args(input), AddVectorStep::Field::Position); }};
}

ModuleDefinition Velocity()
{
    return {{"velocity",
             Stage::Initialize,
             {ValueParam("value", ValueSize::Vector3, "world units per frame",
                         "the starting velocity: right, ahead, up in the facing frame", true),
              KindParam("frame", ArgKind::Choice, "\"facing\" (default) or \"world\" axes", false, FrameChoices)},
             "Gives new elements a starting velocity."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<AddVectorStep>(Args(input), AddVectorStep::Field::Velocity); }};
}

// Moves new elements ahead of the system along its facing; a curve over the system's age moves later elements
// further.
class AlongFacingStep final : public Step
{
public:
    explicit AlongFacingStep(const Args& args) : m_distance(args.Value(0)) {}

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            const Vec3 ahead = FromFacing({0.f, m_distance.ScalarAt(range, i), 0.f, 0.f}, range.instance.facing);
            Vec3& position = range.elements.position[static_cast<size_t>(i)];
            for (size_t axis = 0; axis < 3; ++axis)
                position[axis] += ahead[axis];
        }
    }

private:
    ValueReader m_distance;
};

ModuleDefinition AlongFacing()
{
    return {{"alongFacing",
             Stage::Initialize,
             {ValueParam("distance", ValueSize::Scalar, "world units", "how far ahead of where it starts", true)},
             "Moves new elements ahead along the system's facing."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<AlongFacingStep>(Args(input)); }};
}

// Sends each new element out from where it starts in a direction of its own: around the up axis, or any way.
class RadialVelocityStep final : public Step
{
public:
    explicit RadialVelocityStep(const Args& args)
        : m_speed(args.Value(0)), m_sphere(args.Text(1, "horizontal") == "sphere")
    {
    }

    void Apply(ElementRange& range) override
    {
        constexpr float FullTurn = 2.f * std::numbers::pi_v<float>;
        for (int i = range.first; i < range.end; ++i)
        {
            const float speed = m_speed.ScalarAt(range, i);
            RandomStream* random = range.frame.random;
            const float turn = random != nullptr ? random->Unit() * FullTurn : 0.f;
            // Uniform over the sphere: the height uniform from -1 to 1, the turn uniform around it.
            const float up = m_sphere && random != nullptr ? random->Unit() * 2.f - 1.f : 0.f;
            const float across = std::sqrt(std::max(0.f, 1.f - up * up));
            const Vec3 direction{-std::sin(turn) * across, std::cos(turn) * across, up};
            Vec3& velocity = range.elements.velocity[static_cast<size_t>(i)];
            for (size_t axis = 0; axis < 3; ++axis)
                velocity[axis] += direction[axis] * speed;
        }
    }

private:
    ValueReader m_speed;
    bool m_sphere;
};

const std::vector<std::string> RadialChoices = {"horizontal", "sphere"};

ModuleDefinition RadialVelocity()
{
    return {{"radialVelocity",
             Stage::Initialize,
             {ValueParam("speed", ValueSize::Scalar, "world units per frame", "how fast each element moves out", true),
              KindParam("directions", ArgKind::Choice,
                        "\"horizontal\" (default): any way around the up axis; \"sphere\": any way at all", false,
                        RadialChoices)},
             "Gives each new element a velocity in a random direction of its own."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<RadialVelocityStep>(Args(input)); }};
}

// Sets a scalar or vector field from a value: at birth (initialize) or each frame (update, typically a curve over
// life).
class SetFieldStep final : public Step
{
public:
    enum class Field
    {
        Scale,
        Color,
        Rotation,
        Frame,
    };

    SetFieldStep(const Args& args, Field field) : m_value(args.Value(0)), m_field(field) {}

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            const Components v = m_value.At(range, i);
            const auto k = static_cast<size_t>(i);
            switch (m_field)
            {
            case Field::Scale:
                range.elements.scale[k] = v[0];
                break;
            case Field::Color:
                range.elements.color[k] = v;
                break;
            case Field::Rotation:
                range.elements.rotation[k] = {v[0], v[1], v[2]};
                break;
            case Field::Frame:
                range.elements.frame[k] = v[0];
                break;
            }
        }
    }

private:
    ValueReader m_value;
    Field m_field;
};

template <SetFieldStep::Field TField>
ModuleDefinition SetField(const char* name, Stage stage, ValueSize size, const char* unit, const char* description,
                          std::optional<float> min = {})
{
    return {{name,
             stage,
             {ValueParam("value", size, unit, "the value; a curve over life to change it", true, min)},
             description},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<SetFieldStep>(Args(input), TField); }};
}

// ---- update ------------------------------------------------------------------------------------------------------

class GravityStep final : public Step
{
public:
    explicit GravityStep(const Args& args) : m_value(args.Value(0)) {}

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
            range.elements.velocity[static_cast<size_t>(i)][2] -= m_value.ScalarAt(range, i) * range.frame.step;
    }

private:
    ValueReader m_value;
};

ModuleDefinition Gravity()
{
    return {
        {"gravity",
         Stage::Update,
         {ValueParam("value", ValueSize::Scalar, "world units per frame, each frame", "how fast elements fall", true)},
         "Pulls elements down."},
        [](const CompileInput& input) -> std::unique_ptr<Step> { return std::make_unique<GravityStep>(Args(input)); }};
}

class DragStep final : public Step
{
public:
    explicit DragStep(const Args& args)
        : m_value(args.Value(0)), m_axes(args.Text(1, "all") == "horizontal" ? HorizontalAxes : AllAxes)
    {
    }

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            // Exponential per reference frame (ADR 0001).
            const float keep = std::pow(std::clamp(1.f - m_value.ScalarAt(range, i), 0.f, 1.f), range.frame.step);
            Vec3& velocity = range.elements.velocity[static_cast<size_t>(i)];
            for (size_t axis = 0; axis < m_axes; ++axis)
                velocity[axis] *= keep;
        }
    }

private:
    // x and y come first, then the up axis.
    static constexpr size_t HorizontalAxes = 2;
    static constexpr size_t AllAxes = 3;

    ValueReader m_value;
    size_t m_axes;
};

const std::vector<std::string> DragAxesChoices = {"all", "horizontal"};

ModuleDefinition Drag()
{
    return {{"drag",
             Stage::Update,
             {ValueParam("value", ValueSize::Scalar, "share of speed lost per frame",
                         "0 keeps the speed, 1 stops at once", true, 0.f, 1.f),
              KindParam("axes", ArgKind::Choice, "\"all\" (default), or \"horizontal\" to leave the fall alone", false,
                        DragAxesChoices)},
             "Slows elements down."},
            [](const CompileInput& input) -> std::unique_ptr<Step> { return std::make_unique<DragStep>(Args(input)); }};
}

class SpinStep final : public Step
{
public:
    explicit SpinStep(const Args& args)
        : m_value(args.Value(0)), m_byScale(args.Flag(1, false)), m_grounded(args.Value(2))
    {
    }

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            const auto k = static_cast<size_t>(i);
            const bool grounded = m_grounded.IsSet() && (range.elements.flags[k] & ElementFlag::Grounded) != 0;
            const Components v = grounded ? m_grounded.At(range, i) : m_value.At(range, i);
            const float times = (m_byScale ? range.elements.scale[k] : 1.f) * range.frame.step;
            Vec3& rotation = range.elements.rotation[k];
            for (size_t axis = 0; axis < 3; ++axis)
                rotation[axis] += v[axis] * times;
        }
    }

private:
    ValueReader m_value;
    bool m_byScale;
    ValueReader m_grounded;
};

ModuleDefinition Spin()
{
    return {{"spin",
             Stage::Update,
             {ValueParam("value", ValueSize::Vector3, "degrees per frame", "turn around x, y and z", true),
              KindParam("byScale", ArgKind::Bool, "the turn is times the element's scale: bigger pieces turn faster"),
              ValueParam("grounded", ValueSize::Vector3, "degrees per frame",
                         "the turn in a frame the element reached the ground (groundCollision before this module)")},
             "Turns elements."},
            [](const CompileInput& input) -> std::unique_ptr<Step> { return std::make_unique<SpinStep>(Args(input)); }};
}

// Frames of a texture sheet over the element's life: frame = floor(life * frames), `cycles` times over.
class FrameOverLifeStep final : public Step
{
public:
    explicit FrameOverLifeStep(const Args& args)
        : m_frames(static_cast<float>(args.Count(0, 1))), m_cycles(static_cast<float>(args.Count(1, 1)))
    {
    }

    void Apply(ElementRange& range) override
    {
        for (int i = range.first; i < range.end; ++i)
        {
            const auto k = static_cast<size_t>(i);
            const float lifetime = range.elements.lifetime[k];
            const float life = std::isfinite(lifetime) && lifetime > 0.f ? range.elements.age[k] / lifetime : 0.f;
            range.elements.frame[k] = std::fmod(std::floor(life * m_frames * m_cycles), m_frames);
        }
    }

private:
    float m_frames;
    float m_cycles;
};

ModuleDefinition FrameOverLife()
{
    return {{"frameOverLife",
             Stage::Update,
             {CountParam("frames", "frames in the texture sheet", 1, 256, true),
              CountParam("cycles", "times the frames play over a life (1 by default)", 1, 256)},
             "Steps through a texture sheet's frames over each element's life."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<FrameOverLifeStep>(Args(input)); }};
}

// Keeps elements above the terrain; one that reaches it fires hitGround, and bounces or stops. The check is on where
// the element is about to move this frame, so it lands on the ground instead of sinking in for a frame. A landed
// element is marked Grounded for the modules after this one.
class GroundCollisionStep final : public Step
{
public:
    explicit GroundCollisionStep(const Args& args)
        : m_bounce(args.Value(0)), m_dies(args.Flag(1, false)),
          m_lifeLoss(static_cast<float>(args.Frames(2).value_or(0.0)))
    {
    }

    void Apply(ElementRange& range) override
    {
        if (range.frame.view == nullptr)
            return;
        const float step = range.frame.step;
        for (int i = range.first; i < range.end; ++i)
        {
            const auto k = static_cast<size_t>(i);
            range.elements.flags[k] &= static_cast<std::uint8_t>(~ElementFlag::Grounded);
            Vec3& velocity = range.elements.velocity[k];
            const Vec3 world = WorldPosition(range.elements, i, range.instance, range.emitter);
            const Vec3 next{world[0] + velocity[0] * step, world[1] + velocity[1] * step,
                            world[2] + velocity[2] * step};
            const float ground = range.frame.view->TerrainHeightAt(next[0], next[1]);
            if (next[2] > ground || velocity[2] > 0.f)
                continue;
            velocity[2] = -velocity[2] * (m_bounce.IsSet() ? m_bounce.ScalarAt(range, i) : 0.f);
            // Where the move at the end of the update leaves it on the ground.
            range.elements.position[k][2] += ground - velocity[2] * step - world[2];
            range.elements.flags[k] |= ElementFlag::Grounded;
            range.elements.lifetime[k] -= m_lifeLoss * step;
            range.world.FireElementEvent(range.instance, range.emitter, EventKind::HitGround, i, range.frame);
            if (m_dies)
                range.elements.lifetime[k] = range.elements.age[k];
        }
    }

private:
    ValueReader m_bounce;
    bool m_dies;
    float m_lifeLoss;
};

ModuleDefinition GroundCollision()
{
    return {{"groundCollision",
             Stage::Update,
             {ValueParam("bounce", ValueSize::Scalar, "share of speed kept",
                         "0 stops on the ground (default), 1 bounces back fully", false, 0.f, 1.f),
              KindParam("dies", ArgKind::Bool, "the element dies where it lands"),
              KindParam("lifeLoss", ArgKind::Duration, "life the element loses each frame it is on the ground")},
             "Keeps elements above the terrain and fires hitGround when one lands."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<GroundCollisionStep>(Args(input)); }};
}

// Each element creates effects of a catalogue type as it moves: as many per frame as the rate says, on average.
class SpawnTypeStep final : public Step
{
public:
    SpawnTypeStep(const Args& args, EffectTypeRef type)
        : m_type(type), m_perFrame(static_cast<float>(args.PerFrame(1).value_or(0.0))), m_light(args.Value(2))
    {
    }

    void Apply(ElementRange& range) override
    {
        if (m_type.type < 0 || range.frame.events == nullptr || range.frame.random == nullptr)
            return;
        const float expected = m_perFrame * range.frame.step;
        const float whole = std::floor(expected);
        for (int i = range.first; i < range.end; ++i)
        {
            int count = static_cast<int>(whole);
            if (range.frame.random->Unit() < expected - whole)
                ++count;
            if (count == 0)
                continue;
            const auto k = static_cast<size_t>(i);
            const Components light = m_light.IsSet() ? m_light.At(range, i) : Components{1.f, 1.f, 1.f, 1.f};
            const Vec3 at = WorldPosition(range.elements, i, range.instance, range.emitter);
            for (int n = 0; n < count; ++n)
                range.frame.events->CreateType(m_type, at, range.elements.rotation[k], {light[0], light[1], light[2]});
        }
    }

private:
    EffectTypeRef m_type;
    float m_perFrame;
    ValueReader m_light;
};

ModuleDefinition SpawnType()
{
    return {{"spawnType",
             Stage::Update,
             {KindParam("type", ArgKind::EffectType, "the type to create, as \"particle.smoke2\"", true),
              KindParam("rate", ArgKind::Rate, "how many each element creates, per frame or per second", true),
              ValueParam("light", ValueSize::Vector3, "linear colour", "the light the type is created with (white)")},
             "Creates effects of a type of the effect catalogues where each element is, turned as it is."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            {
                const Args args(input);
                return std::make_unique<SpawnTypeStep>(args, input.assets.EffectType(args.Text(0)));
            }};
}

// ---- events ------------------------------------------------------------------------------------------------------

class PlaySoundStep final : public Step
{
public:
    explicit PlaySoundStep(int sound) : m_sound(sound) {}

    void Act(EventInput& input) override
    {
        if (m_sound >= 0 && input.frame.events != nullptr)
            input.frame.events->PlaySound(m_sound, input.at);
    }

private:
    int m_sound;
};

ModuleDefinition PlaySound()
{
    return {{"playSound",
             Stage::Event,
             {KindParam("sound", ArgKind::Sound, "a sound id of Data/Audio/SoundFiles.json", true)},
             "Plays a sound where the event happens."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<PlaySoundStep>(input.assets.Sound(Args(input).Text(0))); }};
}

class SpawnSystemStep final : public Step
{
public:
    explicit SpawnSystemStep(std::string system) : m_system(std::move(system)) {}

    void Act(EventInput& input) override
    {
        SpawnRequest request;
        request.origin = input.at;
        request.facing = input.instance.facing;
        input.world.Queue(m_system, std::move(request), input.frame);
    }

private:
    std::string m_system;
};

ModuleDefinition SpawnSystem()
{
    return {{"spawnSystem",
             Stage::Event,
             {KindParam("system", ArgKind::System, "the system to start", true)},
             "Starts another system where the event happens, facing the same way."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<SpawnSystemStep>(Args(input).Text(0)); }};
}

class HookStep final : public Step
{
public:
    explicit HookStep(std::string hook) : m_hook(std::move(hook)) {}

    void Act(EventInput& input) override
    {
        if (input.frame.events != nullptr)
            input.frame.events->CallHook(m_hook, input.instance.owner, input.at);
    }

private:
    std::string m_hook;
};

ModuleDefinition Hook()
{
    return {{"hook",
             Stage::Event,
             {KindParam("hook", ArgKind::Hook, "the name of the C++ hook", true)},
             "Calls a named C++ hook: what data cannot say, such as a change to the game's state."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            { return std::make_unique<HookStep>(Args(input).Text(0)); }};
}

// ---- renderers ---------------------------------------------------------------------------------------------------

Render::EffectDrawing::Blend BlendNamed(const std::string& name)
{
    using Render::EffectDrawing::Blend;
    if (name == "opaque")
        return Blend::Off;
    if (name == "alphaTest")
        return Blend::AlphaTest;
    if (name == "subtract")
        return Blend::Subtract;
    if (name == "luminance")
        return Blend::Blend2;
    if (name == "alpha")
        return Blend::Blend3;
    return Blend::Glow;
}

const std::vector<std::string> BlendChoices = {"additive", "alpha", "luminance", "subtract", "alphaTest", "opaque"};

// Camera-facing quads: what particles and sprites draw.
class BillboardStep final : public Step
{
public:
    BillboardStep(const Args& args, int texture)
        : m_texture(texture), m_size(args.Value(1)), m_blend(BlendNamed(args.Text(2, "additive"))),
          m_columns(static_cast<int>(args.Count(3, 1))), m_rows(static_cast<int>(args.Count(4, 1)))
    {
    }

    void Describe(DrawInput& input) const override
    {
        using namespace Render::EffectDrawing;
        if (m_texture < 0 || input.elements.count == 0)
            return;
        input.drawer.SetState({.blend = m_blend});
        const float uWidth = 1.f / static_cast<float>(m_columns);
        const float vHeight = 1.f / static_cast<float>(m_rows);
        for (int i = 0; i < input.elements.count; ++i)
        {
            const auto k = static_cast<size_t>(i);
            const Vec3 at = WorldPosition(input.elements, i, input.instance, input.emitter);
            const float size =
                m_size.IsSet() ? m_size.AtElement(input.elements, i, input.instance, input.frame)[0] : 1.f;
            const float extent = size * input.elements.scale[k];
            const Components& color = input.elements.color[k];
            const int cell = static_cast<int>(input.elements.frame[k]);
            SpriteDraw draw;
            draw.texture = m_texture;
            draw.position[0] = at[0];
            draw.position[1] = at[1];
            draw.position[2] = at[2];
            draw.width = extent;
            draw.height = extent;
            // The legacy quads fade by darkening: the colour times its alpha.
            draw.light[0] = color[0] * color[3];
            draw.light[1] = color[1] * color[3];
            draw.light[2] = color[2] * color[3];
            draw.rotation = input.elements.rotation[k][2];
            draw.u = static_cast<float>(cell % m_columns) * uWidth;
            draw.v = static_cast<float>((cell / m_columns) % m_rows) * vHeight;
            draw.uWidth = uWidth;
            draw.vHeight = vHeight;
            input.drawer.DrawSprite(draw);
        }
    }

private:
    int m_texture;
    ValueReader m_size;
    Render::EffectDrawing::Blend m_blend;
    int m_columns;
    int m_rows;
};

ModuleDefinition Billboard()
{
    return {
        {"billboard",
         Stage::Render,
         {KindParam("texture", ArgKind::Texture, "the texture, as \"Effect/flare01.jpg\"", true),
          ValueParam("size", ValueSize::Scalar, "world units", "the quad's width and height at scale 1", false, 0.f),
          KindParam("blend", ArgKind::Choice,
                    "how it blends: additive (default), alpha, luminance, subtract, "
                    "alphaTest, opaque",
                    false, BlendChoices),
          CountParam("columns", "columns of a texture sheet (1 by default)", 1, 64),
          CountParam("rows", "rows of a texture sheet (1 by default)", 1, 64)},
         "Draws each element as a camera-facing textured quad."},
        [](const CompileInput& input) -> std::unique_ptr<Step>
        {
            const Args args(input);
            return std::make_unique<BillboardStep>(args, input.assets.Texture(args.Text(0)));
        }};
}
// A model at each element: its rotation is the model's angle, its scale and colour the model's scale and light.
class MeshStep final : public Step
{
public:
    MeshStep(const Args& args, std::string path, AssetResolver& assets)
        : m_path(std::move(path)), m_assets(assets), m_light(args.Value(1)), m_alpha(args.Value(2)),
          m_blendMesh(static_cast<int>(args.Count(3, -1))), m_action(static_cast<int>(args.Count(4, 0)))
    {
    }

    void Describe(DrawInput& input) const override
    {
        if (input.models == nullptr || input.elements.count == 0)
            return;
        // Maps load their models as they open: the model is found at its first draw.
        if (!m_resolved)
        {
            m_model = m_assets.Model(m_path);
            m_resolved = m_model >= 0;
        }
        if (m_model < 0)
            return;
        for (int i = 0; i < input.elements.count; ++i)
        {
            const auto k = static_cast<size_t>(i);
            ModelInstance model;
            model.model = m_model;
            model.position = WorldPosition(input.elements, i, input.instance, input.emitter);
            model.angle = input.elements.rotation[k];
            model.scale = input.elements.scale[k];
            const Components& color = input.elements.color[k];
            const Components light = m_light.IsSet() ? m_light.AtElement(input.elements, i, input.instance, input.frame)
                                                     : Components{1.f, 1.f, 1.f, 1.f};
            model.light = {light[0] * color[0], light[1] * color[1], light[2] * color[2]};
            model.alpha =
                color[3] *
                (m_alpha.IsSet() ? m_alpha.AtElement(input.elements, i, input.instance, input.frame)[0] : 1.f);
            model.blendMesh = m_blendMesh;
            model.action = m_action;
            model.animationFrame = input.elements.frame[k];
            input.models->DrawModel(model);
        }
    }

private:
    std::string m_path;
    AssetResolver& m_assets;
    ValueReader m_light;
    ValueReader m_alpha;
    int m_blendMesh;
    int m_action;
    mutable int m_model = -1;
    mutable bool m_resolved = false;
};

ModuleDefinition Mesh()
{
    return {{"mesh",
             Stage::Render,
             {KindParam("model", ArgKind::Model, "the model, as \"Skill/spear01\" (its .glb or .bmd)", true),
              ValueParam("light", ValueSize::Vector3, "linear colour", "the model's light, times the element's colour"),
              ValueParam("alpha", ValueSize::Scalar, "opacity", "times the element's alpha", false, 0.f, 1.f),
              CountParam("blendMesh", "the mesh drawn bright: -1 none (default), -2 every mesh", -2, 255),
              CountParam("action", "the model's animation (0 by default); the element's frame is its frame", 0, 255)},
             "Draws a model at each element."},
            [](const CompileInput& input) -> std::unique_ptr<Step>
            {
                const Args args(input);
                return std::make_unique<MeshStep>(args, args.Text(0), input.assets);
            }};
}
} // namespace

void AddBuiltInModules(ModuleRegistry& registry)
{
    // Spawn
    registry.Add(Burst());
    registry.Add(RateModule());
    // Initialize
    registry.Add(Lifetime());
    registry.Add(AtAttachPoint());
    registry.Add(Offset());
    registry.Add(AlongFacing());
    registry.Add(Velocity());
    registry.Add(RadialVelocity());
    registry.Add(SetField<SetFieldStep::Field::Scale>("scale", Stage::Initialize, ValueSize::Scalar, "times",
                                                      "Sets each new element's scale.", 0.f));
    registry.Add(SetField<SetFieldStep::Field::Color>("color", Stage::Initialize, ValueSize::Vector4,
                                                      "linear colour and alpha", "Sets each new element's colour."));
    registry.Add(SetField<SetFieldStep::Field::Rotation>("rotation", Stage::Initialize, ValueSize::Vector3, "degrees",
                                                         "Sets each new element's rotation around x, y and z."));
    registry.Add(SetField<SetFieldStep::Field::Frame>("frame", Stage::Initialize, ValueSize::Scalar, "frame number",
                                                      "Sets each new element's texture-sheet frame.", 0.f));
    // Update
    registry.Add(Gravity());
    registry.Add(Drag());
    registry.Add(Spin());
    registry.Add(SetField<SetFieldStep::Field::Scale>("scaleOverLife", Stage::Update, ValueSize::Scalar, "times",
                                                      "Sets each element's scale every frame.", 0.f));
    registry.Add(SetField<SetFieldStep::Field::Color>("colorOverLife", Stage::Update, ValueSize::Vector4,
                                                      "linear colour and alpha",
                                                      "Sets each element's colour every frame."));
    registry.Add(FrameOverLife());
    registry.Add(GroundCollision());
    registry.Add(SpawnType());
    // Event
    registry.Add(PlaySound());
    registry.Add(SpawnSystem());
    registry.Add(Hook());
    // Render
    registry.Add(Billboard());
    registry.Add(Mesh());
}
} // namespace Render::Effects::Systems
