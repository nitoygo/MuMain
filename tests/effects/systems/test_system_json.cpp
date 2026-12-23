#include "doctest.h"

#include "Data/GameData/EffectData/Systems/SystemJson.h"

#include <string>
#include <vector>

using namespace Data::Effects::Systems;

namespace
{
// A few modules of each stage, as the runtime would register them.
const std::vector<ModuleSpec>& Specs()
{
    static const std::vector<ModuleSpec> specs = []
    {
        std::vector<ModuleSpec> list;
        list.push_back({"burst",
                        Stage::Spawn,
                        {{"count", ArgKind::Count, ValueSize::Scalar, "elements", 1.f, 1000.f, {}, true, ""},
                         {"every", ArgKind::Duration, ValueSize::Scalar, "", {}, {}, {}, false, ""},
                         {"from", ArgKind::Duration, ValueSize::Scalar, "", {}, {}, {}, false, ""}},
                        ""});
        list.push_back({"lifetime",
                        Stage::Initialize,
                        {{"value", ArgKind::Duration, ValueSize::Scalar, "", {}, {}, {}, true, ""}},
                        ""});
        list.push_back({"atAttachPoint",
                        Stage::Initialize,
                        {{"object", ArgKind::Object, ValueSize::Scalar, "", {}, {}, {}, true, ""},
                         {"point", ArgKind::AttachPoint, ValueSize::Scalar, "", {}, {}, {}, true, ""}},
                        ""});
        list.push_back({"scaleOverLife",
                        Stage::Update,
                        {{"value", ArgKind::Value, ValueSize::Scalar, "times", 0.f, {}, {}, true, ""}},
                        ""});
        list.push_back({"mesh",
                        Stage::Render,
                        {{"model", ArgKind::Model, ValueSize::Scalar, "", {}, {}, {}, true, ""},
                         {"light", ArgKind::Value, ValueSize::Vector4, "linear colour", {}, {}, {}, false, ""},
                         {"blend", ArgKind::Choice, ValueSize::Scalar, "", {}, {}, {"normal", "additive"}, false, ""}},
                        ""});
        list.push_back(
            {"playSound", Stage::Event, {{"sound", ArgKind::Sound, ValueSize::Scalar, "", {}, {}, {}, true, ""}}, ""});
        list.push_back({"spawnSystem",
                        Stage::Event,
                        {{"system", ArgKind::System, ValueSize::Scalar, "", {}, {}, {}, true, ""}},
                        ""});
        return list;
    }();
    return specs;
}

const ModuleLookup Lookup = [](std::string_view name) -> const ModuleSpec*
{
    for (const ModuleSpec& spec : Specs())
        if (spec.name == name)
            return &spec;
    return nullptr;
};

constexpr const char* DeathStab = R"({
  "formatVersion": 1,
  "name": "skill.deathStab.cast",
  "parameters": {
    "caster": {"type": "object"},
    "weapon": {"type": "attachPoint", "default": "weapon.right"},
    "light": {"type": "color", "default": [1.0, 1.0, 1.0]}
  },
  "duration": {"frames": 12},
  "emitters": [{
    "name": "spears",
    "capacity": 32,
    "spawn": [{"module": "burst", "count": 2, "every": {"frames": 1}, "from": {"frames": 6}}],
    "initialize": [
      {"module": "atAttachPoint", "object": {"parameter": "caster"}, "point": {"parameter": "weapon"}},
      {"module": "lifetime", "value": {"seconds": 0.4}}
    ],
    "update": [{"module": "scaleOverLife", "value": {"curve": [[0, 1.0], [1, 0.2]]}}],
    "renderers": [{"renderer": "mesh", "model": "Skill/spear01", "light": {"parameter": "light"}, "blend": "additive"}]
  }],
  "events": [{"on": "systemStart", "do": [{"module": "playSound", "sound": "SOUND_SKILL_SWORD2"}]}]
})";

struct Loaded
{
    SystemLibrary library;

    bool HasIssue(const std::string& field, const std::string& text) const
    {
        for (const auto& issue : library.issues)
            if (issue.field == field && issue.message.find(text) != std::string::npos)
                return true;
        return false;
    }

    std::string Issues() const
    {
        std::string text;
        for (const auto& issue : library.issues)
            text += issue.ToString() + "\n";
        return text;
    }
};

Loaded Load(std::vector<SystemSource> sources)
{
    return {LoadSystems(sources, Lookup)};
}

Loaded LoadOne(const std::string& name, const std::string& text)
{
    return Load({{name, name + ".json", text}});
}

std::string Replace(std::string text, const std::string& from, const std::string& to)
{
    const size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}
} // namespace

TEST_CASE("An effect system file reads into its asset [effects][systems]")
{
    const Loaded loaded = LoadOne("skill.deathStab.cast", DeathStab);
    INFO(loaded.Issues());
    REQUIRE(loaded.library.systems.size() == 1);
    const SystemAsset& system = loaded.library.systems[0];

    CHECK(system.name == "skill.deathStab.cast");
    REQUIRE(system.parameters.size() == 3);
    CHECK(system.parameters[1].name == "weapon");
    CHECK(std::get<std::string>(system.parameters[1].defaultValue) == "weapon.right");
    CHECK(system.duration->referenceFrames == 12.0);

    REQUIRE(system.emitters.size() == 1);
    const EmitterAsset& spears = system.emitters[0];
    CHECK(spears.capacity == 32);
    CHECK(std::get<long long>(spears.spawn[0].args[0]) == 2);
    CHECK(std::get<Duration>(spears.spawn[0].args[2]).referenceFrames == 6.0);

    // Seconds become reference frames: 0.4 s at 25 frames a second.
    CHECK(std::get<Duration>(spears.initialize[1].args[0]).referenceFrames == doctest::Approx(10.0));

    // Parameter references point at their parameter.
    CHECK(std::get<ParameterRef>(spears.initialize[0].args[0]).index == 0);
    CHECK(std::get<ParameterRef>(spears.initialize[0].args[1]).index == 1);
    const Value& light = std::get<Value>(spears.renderers[0].args[1]);
    CHECK(std::get<ParameterRef>(light.form).index == 2);

    const Curve& curve = std::get<Curve>(std::get<Value>(spears.update[0].args[0]).form);
    REQUIRE(curve.keys.size() == 2);
    CHECK(curve.over == CurveDomain::Life);
    CHECK(curve.keys[1].value[0] == doctest::Approx(0.2f));

    REQUIRE(system.events.size() == 1);
    CHECK(system.events[0].on == EventKind::SystemStart);
    CHECK(std::get<std::string>(system.events[0].actions[0].args[0]) == "SOUND_SKILL_SWORD2");
}

TEST_CASE("A system file's mistakes are reported where they are [effects][systems]")
{
    SUBCASE("a number without its unit")
    {
        const Loaded loaded =
            LoadOne("skill.deathStab.cast", Replace(DeathStab, R"("duration": {"frames": 12})", R"("duration": 12)"));
        CHECK(loaded.library.systems.empty());
        CHECK(loaded.HasIssue("duration", "{\"frames\": n} or {\"seconds\": x}"));
    }
    SUBCASE("a module that does not exist")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast", Replace(DeathStab, "scaleOverLife", "scaleOverLight"));
        CHECK(loaded.HasIssue("emitters[spears].update[0].module", "no module named \"scaleOverLight\""));
    }
    SUBCASE("a module in the wrong stage")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast",
                                      Replace(DeathStab, R"({"module": "scaleOverLife")", R"({"module": "lifetime")"));
        CHECK(loaded.HasIssue("emitters[spears].update[0].module", "does not belong in this list"));
    }
    SUBCASE("a value out of its bounds")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast", Replace(DeathStab, "[1, 0.2]", "[1, -0.2]"));
        CHECK(loaded.HasIssue("emitters[spears].update[0].value.curve[1]", "at least"));
    }
    SUBCASE("a parameter the system does not have")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast",
                                      Replace(DeathStab, R"({"parameter": "light"})", R"({"parameter": "glow"})"));
        CHECK(loaded.HasIssue("emitters[spears].renderers[0].light", "no parameter \"glow\""));
    }
    SUBCASE("a parameter of the wrong type")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast", Replace(DeathStab, R"("object": {"parameter": "caster"})",
                                                                      R"("object": {"parameter": "light"})"));
        CHECK(loaded.HasIssue("emitters[spears].initialize[0].object", "wrong type"));
    }
    SUBCASE("a name that is not the file's")
    {
        const Loaded loaded = LoadOne("skill.other", DeathStab);
        CHECK(loaded.HasIssue("name", "must be \"skill.other\""));
    }
    SUBCASE("an unknown field is a warning, and the system still loads")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast",
                                      Replace(DeathStab, R"("capacity": 32,)", R"("capacity": 32, "colour": 1,)"));
        CHECK(loaded.library.systems.size() == 1);
        CHECK(loaded.HasIssue("emitters[spears].colour", "unknown field"));
    }
    SUBCASE("a system it spawns that is missing")
    {
        const Loaded loaded = LoadOne("skill.deathStab.cast",
                                      Replace(DeathStab, R"({"module": "playSound", "sound": "SOUND_SKILL_SWORD2"})",
                                              R"({"module": "spawnSystem", "system": "common.hit.spark"})"));
        CHECK(loaded.library.systems.size() == 1);
        CHECK(loaded.HasIssue("", "names the system \"common.hit.spark\", which is missing"));
    }
}

TEST_CASE("A system that extends another states only what differs [effects][systems]")
{
    const std::string strengthened = R"({
      "formatVersion": 1, "name": "skill.deathStab.cast.strengthened", "extends": "skill.deathStab.cast",
      "parameters": {"light": {"type": "color", "default": [0.6, 0.8, 1.0]}},
      "emitters": [{"name": "spears", "capacity": 48}]
    })";
    const Loaded loaded = Load(
        {{"skill.deathStab.cast", "a.json", DeathStab}, {"skill.deathStab.cast.strengthened", "b.json", strengthened}});
    INFO(loaded.Issues());
    const SystemAsset* system = loaded.library.Find("skill.deathStab.cast.strengthened");
    REQUIRE(system != nullptr);
    CHECK(system->extends == "skill.deathStab.cast");
    CHECK(system->emitters[0].capacity == 48);
    // The parent's modules stay.
    CHECK(system->emitters[0].spawn.size() == 1);
    const Value& light = std::get<Value>(system->parameters[2].defaultValue);
    CHECK(std::get<Constant>(light.form).value[0] == doctest::Approx(0.6f));
    CHECK(system->parameters[1].name == "weapon");
}

TEST_CASE("A later file of the same name replaces the earlier: the override folder [effects][systems]")
{
    const Loaded loaded =
        Load({{"skill.deathStab.cast", "shipped.json", DeathStab},
              {"skill.deathStab.cast", "override.json", Replace(DeathStab, R"("capacity": 32)", R"("capacity": 8)")}});
    REQUIRE(loaded.library.systems.size() == 1);
    CHECK(loaded.library.systems[0].emitters[0].capacity == 8);
}

TEST_CASE("Systems that extend each other in a loop are refused [effects][systems]")
{
    const Loaded loaded = Load({{"a.one", "a.json", R"({"formatVersion": 1, "name": "a.one", "extends": "a.two"})"},
                                {"a.two", "b.json", R"({"formatVersion": 1, "name": "a.two", "extends": "a.one"})"}});
    CHECK(loaded.library.systems.empty());
    CHECK(loaded.HasIssue("extends", "loop"));
}

TEST_CASE("Names are dot-separated words starting lower-case [effects][systems]")
{
    CHECK(IsDottedName("skill.deathStab.cast"));
    CHECK(IsDottedName("spears"));
    CHECK_FALSE(IsDottedName(""));
    CHECK_FALSE(IsDottedName("Skill.cast"));
    CHECK_FALSE(IsDottedName("skill..cast"));
    CHECK_FALSE(IsDottedName("skill.cast."));
    CHECK_FALSE(IsDottedName("skill_cast"));
}
