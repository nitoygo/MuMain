#include "doctest.h"

#include "Render/Effects/EffectDraw.h"
#include "Render/Effects/Systems/SystemWorld.h"

#include <map>
#include <string>
#include <vector>

using namespace Render::Effects::Systems;
using Data::Effects::Systems::SystemSource;

namespace
{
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
};

class Sink final : public EventSink
{
public:
    std::vector<std::string> log;

    void PlaySound(int sound, const Vec3& at) override
    {
        log.push_back("sound " + std::to_string(sound) + " at z " + std::to_string(static_cast<int>(at[2])));
    }
    void CallHook(std::string_view hook, const OBJECT*, const Vec3&) override
    {
        log.push_back("hook " + std::string(hook));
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

SystemSource Source(const std::string& name, const std::string& body)
{
    return {name, name + ".json", R"({"formatVersion": 1, "name": ")" + name + R"(", )" + body + "}"};
}
} // namespace

TEST_CASE("A burst spawns at its times, at any frame rate [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.spears", R"("duration": {"frames": 12}, "emitters": [{"name": "spears", "capacity": 64,
        "spawn": [{"module": "burst", "count": 2, "every": {"frames": 1}, "from": {"frames": 6}, "to": {"frames": 12}}],
        "initialize": [{"module": "lifetime", "value": {"frames": 100}}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}]}])")});

    SUBCASE("a frame a reference frame")
    {
        REQUIRE(f.world.Spawn("test.spears", {}, f.At()));
        CHECK(f.Elements() == 0);
        for (int frame = 1; frame <= 5; ++frame)
            f.world.Update(f.At());
        CHECK(f.Elements() == 0);
        f.world.Update(f.At()); // age 6: the first burst
        CHECK(f.Elements() == 2);
        for (int frame = 7; frame <= 12; ++frame)
            f.world.Update(f.At());
        // Bursts at 6, 7, ..., 11; the system ends at 12 before it spawns there.
        CHECK(f.Elements() == 12);
    }
    SUBCASE("two frames a reference frame spawn the same")
    {
        REQUIRE(f.world.Spawn("test.spears", {}, f.At(0.5f)));
        for (int frame = 1; frame <= 24; ++frame)
            f.world.Update(f.At(0.5f));
        CHECK(f.Elements() == 12);
    }
}

TEST_CASE("Elements die at the end of their life and fire died [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.puff", R"("emitters": [{"name": "puff", "capacity": 4,
        "spawn": [{"module": "burst", "count": 3}],
        "initialize": [{"module": "lifetime", "value": {"frames": 3}}, {"module": "offset", "value": [0, 0, 50]}],
        "events": [{"on": "died", "do": [{"module": "playSound", "sound": "SOUND_SKILL_SWORD2"}]}]}])")});

    REQUIRE(f.world.Spawn("test.puff", {.origin = {0.f, 0.f, 10.f}}, f.At()));
    CHECK(f.Elements() == 3);
    f.world.Update(f.At());
    f.world.Update(f.At());
    CHECK(f.Elements() == 3);
    f.world.Update(f.At());
    CHECK(f.Elements() == 0);
    CHECK(f.sink.log == std::vector<std::string>(3, "sound 113 at z 60"));
    // Nothing left to spawn and nothing left alive: the system is over.
    CHECK(f.world.InstanceCount() == 0);
}

TEST_CASE("A curve over life sets the scale each frame [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.shrink", R"("emitters": [{"name": "dot", "capacity": 1,
        "spawn": [{"module": "burst", "count": 1}],
        "initialize": [{"module": "lifetime", "value": {"frames": 4}}],
        "update": [{"module": "scaleOverLife", "value": {"curve": [[0, 1.0], [1, 0.0]]}}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg", "size": 40}]}])")});

    REQUIRE(f.world.Spawn("test.shrink", {}, f.At()));
    f.world.Update(f.At()); // the update runs before the age moves on: scale at age 0
    Drawer drawer;
    f.world.Describe(f.At(), drawer);
    REQUIRE(drawer.sprites.size() == 1);
    CHECK(drawer.sprites[0].width == doctest::Approx(40.f));
    f.world.Update(f.At()); // at age 1 of 4
    drawer.sprites.clear();
    f.world.Describe(f.At(), drawer);
    CHECK(drawer.sprites[0].width == doctest::Approx(30.f));
    CHECK(drawer.sprites[0].texture == 77);
    CHECK(drawer.blends.front() == Render::EffectDrawing::Blend::Glow);
}

TEST_CASE("Offsets in the facing frame turn with the system [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.ahead", R"("emitters": [{"name": "dot", "capacity": 1,
        "spawn": [{"module": "burst", "count": 1}],
        "initialize": [{"module": "offset", "value": [0, 100, 0]}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}]}])")});

    // Facing 90 degrees, ahead is (-1, 0): the way the skill code moves things in front of a caster.
    REQUIRE(f.world.Spawn("test.ahead", {.origin = {500.f, 500.f, 0.f}, .facing = 90.f}, f.At()));
    Drawer drawer;
    f.world.Describe(f.At(), drawer);
    REQUIRE(drawer.sprites.size() == 1);
    CHECK(drawer.sprites[0].position[0] == doctest::Approx(400.f));
    CHECK(drawer.sprites[0].position[1] == doctest::Approx(500.f).epsilon(0.001));
}

TEST_CASE("Owner-space elements follow their owner and go with it [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.aura", R"("parameters": {"caster": {"type": "object"}},
        "emitters": [{"name": "glow", "capacity": 2, "space": "owner",
        "spawn": [{"module": "burst", "count": 1}],
        "initialize": [{"module": "atAttachPoint", "object": {"parameter": "caster"}, "point": "weapon.right"}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}],
        "events": [{"on": "ownerGone", "do": [{"module": "hook", "hook": "auraLost"}]}]}])")});

    SpawnRequest request{.origin = f.view.positions[f.caster], .owner = f.caster, .parameters = {{"caster", f.caster}}};
    REQUIRE(f.world.Spawn("test.aura", request, f.At()));
    f.view.positions[f.caster] = {1100.f, 2000.f, 0.f};
    f.world.Update(f.At());
    Drawer drawer;
    f.world.Describe(f.At(), drawer);
    REQUIRE(drawer.sprites.size() == 1);
    CHECK(drawer.sprites[0].position[0] == doctest::Approx(1100.f));
    CHECK(drawer.sprites[0].position[2] == doctest::Approx(120.f));

    f.view.alive[f.caster] = false;
    f.world.Update(f.At());
    CHECK(f.sink.log == std::vector<std::string>{"hook auraLost"});
    CHECK(f.world.InstanceCount() == 0);
}

TEST_CASE("An event starts another system after the update [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.spark", R"("emitters": [{"name": "spark", "capacity": 1,
                "spawn": [{"module": "burst", "count": 1}], "initialize": [{"module": "lifetime", "value": {"frames": 2}}],
                "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}]}])"),
            Source("test.bolt", R"("emitters": [{"name": "bolt", "capacity": 1,
                "spawn": [{"module": "burst", "count": 1}], "initialize": [{"module": "lifetime", "value": {"frames": 1}}],
                "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}],
                "events": [{"on": "died", "do": [{"module": "spawnSystem", "system": "test.spark"}]}]}])")});

    REQUIRE(f.world.Spawn("test.bolt", {}, f.At()));
    f.world.Update(f.At());
    // The bolt died this update and the spark started after it.
    CHECK(f.world.InstanceCount() == 1);
    CHECK(f.Elements() == 1);
}

TEST_CASE("A rate spawns its share of an element per frame [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.smoke", R"("emitters": [{"name": "smoke", "capacity": 64,
        "spawn": [{"module": "rate", "rate": {"perSecond": 25}}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}]}])")});

    REQUIRE(f.world.Spawn("test.smoke", {}, f.At(0.5f)));
    for (int frame = 0; frame < 10; ++frame)
        f.world.Update(f.At(0.5f));
    // 25 a second is one a reference frame: half a frame each update, so five in ten updates.
    CHECK(f.Elements() == 5);
}

TEST_CASE("A texture sheet frame picks its cell [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.sheet", R"("emitters": [{"name": "dot", "capacity": 1,
        "spawn": [{"module": "burst", "count": 1}],
        "initialize": [{"module": "lifetime", "value": {"frames": 8}}],
        "update": [{"module": "frameOverLife", "frames": 4}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg", "columns": 2, "rows": 2}]}])")});

    REQUIRE(f.world.Spawn("test.sheet", {}, f.At()));
    for (int frame = 0; frame < 7; ++frame)
        f.world.Update(f.At());
    Drawer drawer;
    f.world.Describe(f.At(), drawer);
    REQUIRE(drawer.sprites.size() == 1);
    // At age 6 of 8 the frame is 3: the second column of the second row.
    CHECK(drawer.sprites[0].u == doctest::Approx(0.5f));
    CHECK(drawer.sprites[0].v == doctest::Approx(0.5f));
    CHECK(drawer.sprites[0].uWidth == doctest::Approx(0.5f));
}

TEST_CASE("Later elements go further ahead on a curve over the system's age [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.spears", R"("duration": {"frames": 4}, "emitters": [{"name": "spears", "capacity": 8,
        "spawn": [{"module": "burst", "count": 1, "every": {"frames": 2}, "to": {"frames": 2}}],
        "initialize": [{"module": "alongFacing", "distance": {"curve": [[0, 80], [2, 140]], "over": "systemAge"}}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}]}])")});

    REQUIRE(f.world.Spawn("test.spears", {}, f.At()));
    f.world.Update(f.At());
    f.world.Update(f.At());
    Drawer drawer;
    f.world.Describe(f.At(), drawer);
    REQUIRE(drawer.sprites.size() == 2);
    // Facing 0, ahead is +y.
    CHECK(drawer.sprites[0].position[1] == doctest::Approx(80.f));
    CHECK(drawer.sprites[1].position[1] == doctest::Approx(140.f));
}

TEST_CASE("A mesh renderer draws the model at each element in its light [effects][systems]")
{
    Fixture f;
    f.Load({Source("test.spear", R"("emitters": [{"name": "spear", "capacity": 2,
        "spawn": [{"module": "burst", "count": 1}],
        "initialize": [{"module": "rotation", "value": [0, 0, 45]}, {"module": "scale", "value": 1.5},
                       {"module": "color", "value": [1, 0.5, 0.5, 0.8]}],
        "renderers": [{"renderer": "mesh", "model": "Skill/spear01", "light": [0.5, 1, 1], "blendMesh": -2}]}])")});

    REQUIRE(f.world.Spawn("test.spear", {.origin = {10.f, 20.f, 30.f}}, f.At()));
    Drawer drawer;
    Models models;
    f.world.Describe(f.At(), drawer, &models);
    REQUIRE(models.drawn.size() == 1);
    const ModelInstance& model = models.drawn[0];
    CHECK(model.model == 321);
    CHECK(model.position[2] == doctest::Approx(30.f));
    CHECK(model.angle[2] == doctest::Approx(45.f));
    CHECK(model.scale == doctest::Approx(1.5f));
    CHECK(model.light[0] == doctest::Approx(0.5f));
    CHECK(model.light[1] == doctest::Approx(0.5f));
    CHECK(model.alpha == doctest::Approx(0.8f));
    CHECK(model.blendMesh == -2);
    // A pass without models draws none.
    models.drawn.clear();
    f.world.Describe(f.At(), drawer);
    CHECK(models.drawn.empty());
}
