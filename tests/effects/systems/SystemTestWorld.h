#pragma once

#include "doctest.h"

#include "Render/Effects/EffectDraw.h"
#include "Render/Effects/Systems/SystemWorld.h"

#include <map>
#include <functional>
#include <string>
#include <vector>

// The stand-ins the effect system tests play systems with: a view of two objects, assets, events, a drawer, rolls and
// a model sink they record, and a world over them.
namespace SystemTest
{
using namespace Render::Effects::Systems;
using Data::Effects::Systems::SystemSource;

// Two objects stand in for the game's: the caster, and a target that can die.
class FakeView final : public GameView
{
public:
    std::map<const OBJECT*, Vec3> positions;
    std::map<const OBJECT*, float> facings;
    std::map<const OBJECT*, bool> alive;

    bool IsAlive(const OBJECT* object) const override
    {
        const auto found = alive.find(object);
        return found == alive.end() || found->second;
    }
    Vec3 PositionOf(const OBJECT* object) const override
    {
        return positions.at(object);
    }
    float FacingOf(const OBJECT* object) const override
    {
        const auto found = facings.find(object);
        return found == facings.end() ? 0.f : found->second;
    }
    bool AttachPointOf(const OBJECT* object, std::string_view point, Vec3& position) const override
    {
        if (point != "weapon.right")
            return false;
        position = positions.at(object);
        position[2] += 120.f;
        return true;
    }
    float TerrainHeightAt(float, float) const override
    {
        return 0.f;
    }
};

class FakeAssets final : public AssetResolver
{
public:
    int Texture(std::string_view path) override
    {
        return path == "Effect/flare01.jpg" ? 77 : -1;
    }
    int Model(std::string_view path) override
    {
        return path == "Skill/spear01" ? 321 : -1;
    }
    int Sound(std::string_view id) override
    {
        return id == "SOUND_SKILL_SWORD2" ? 113 : -1;
    }
    EffectTypeRef EffectType(std::string_view kindAndName) override
    {
        if (kindAndName == "particle.smoke2")
            return {Data::Effects::EffectKind::Particle, 33};
        return {};
    }
};

class Sink final : public EventSink
{
public:
    std::vector<std::string> log;

    void PlaySound(int sound, const Vec3& at) override
    {
        log.push_back("sound " + std::to_string(sound) + " at z " + std::to_string(static_cast<int>(at[2])));
    }
    // What a hook does besides being logged.
    std::function<void()> onHook;

    void CallHook(std::string_view hook, const OBJECT*, const Vec3&) override
    {
        log.push_back("hook " + std::string(hook));
        if (onHook)
            onHook();
    }
    void CreateType(const EffectTypeRef& type, const Vec3& at, const Vec3&, const Vec3&) override
    {
        log.push_back("type " + std::string(Data::Effects::GetEffectKindName(type.kind)) + " " +
                      std::to_string(type.type) + " at z " + std::to_string(static_cast<int>(at[2])));
    }
};

class Drawer final : public Render::EffectDrawing::EffectDrawer
{
public:
    std::vector<Render::EffectDrawing::SpriteDraw> sprites;
    std::vector<Render::EffectDrawing::Blend> blends;

    void SetState(const Render::EffectDrawing::EffectState& state) override
    {
        blends.push_back(state.blend);
    }
    void DrawSprite(const Render::EffectDrawing::SpriteDraw& draw) override
    {
        sprites.push_back(draw);
    }
    void DrawQuads(const Render::EffectDrawing::QuadsDraw&) override {}
    void DrawDecal(const Render::EffectDrawing::DecalDraw&) override {}
    void DrawCircle(const Render::EffectDrawing::CircleDraw&) override {}
    void DrawPlane(const Render::EffectDrawing::PlaneDraw&) override {}
};

// Rolls 0, 0.5, 0.25, ... in turn, so tests know every roll.
class ScriptedRandom final : public RandomStream
{
public:
    int Below(int) override
    {
        return 0;
    }
    float Unit() override
    {
        return 0.5f;
    }
};

class Models final : public ModelSink
{
public:
    std::vector<ModelInstance> drawn;

    void DrawModel(const ModelInstance& model) override
    {
        drawn.push_back(model);
    }
};

struct Fixture
{
    ModuleRegistry modules;
    FakeAssets assets;
    FakeView view;
    Sink sink;
    ScriptedRandom random;
    SystemWorld world{modules, assets};
    OBJECT* caster = reinterpret_cast<OBJECT*>(0x1000);
    OBJECT* target = reinterpret_cast<OBJECT*>(0x2000);

    Fixture()
    {
        AddBuiltInModules(modules);
        view.positions[caster] = {1000.f, 2000.f, 0.f};
        view.positions[target] = {1500.f, 2000.f, 0.f};
    }

    void Load(std::vector<SystemSource> sources)
    {
        auto library = Data::Effects::Systems::LoadSystems(sources, modules.Lookup());
        std::string issues;
        for (const auto& issue : library.issues)
            issues += issue.ToString() + "\n";
        INFO(issues);
        REQUIRE(library.systems.size() == sources.size());
        world.Load(std::move(library));
    }

    Frame At(float step = 1.f)
    {
        return {step, 0.0, &random, &view, &sink};
    }

    int Elements()
    {
        return world.ElementCount();
    }
};

inline SystemSource Source(const std::string& name, const std::string& body)
{
    return {name, name + ".json", R"({"formatVersion": 1, "name": ")" + name + R"(", )" + body + "}"};
}
} // namespace SystemTest
