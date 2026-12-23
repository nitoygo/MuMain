#include "doctest.h"

#include "SystemTestWorld.h"

#include "Data/GameData/EffectData/Cues/CueJson.h"
#include "Render/Effects/Systems/CuePlayer.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Data::Effects::Cues;
using namespace SystemTest;

namespace
{
constexpr int DeathStab = 43;
constexpr int QueenRainier = 70;

CueLibrary Read(const std::string& cues)
{
    return ReadCues(R"({"formatVersion": 1, "cues": [)" + cues + "]}", "Cues.json");
}

std::string Issues(const std::vector<Data::Items::ItemDataIssue>& issues)
{
    std::string text;
    for (const auto& issue : issues)
        text += issue.ToString() + "\n";
    return text;
}

bool HasIssueAt(const std::vector<Data::Items::ItemDataIssue>& issues, const std::string& field)
{
    for (const auto& issue : issues)
    {
        if (issue.field == field && issue.severity == Data::Items::ItemDataIssueSeverity::Fatal)
            return true;
    }
    return false;
}

constexpr const char* DeathStabCue = R"({"id": "skill.deathStab", "trigger": {"skill": 43},
    "phases": {"cast": [{"system": "test.strike", "at": "caster", "parameters": {"victim": "target"}},
                        {"hook": "markHurt", "at": "target"}]}})";
} // namespace

TEST_CASE("A cue file names skill and monster triggers and the steps of their phases [effects][cues]")
{
    const CueLibrary library = Read(std::string(DeathStabCue) + R"(,
        {"id": "monster.queenRainier.attack", "trigger": {"monster": 70, "action": "attack1"},
         "phases": {"hit": [{"system": "test.strike", "at": "target"}]}})");
    INFO(Issues(library.issues));
    REQUIRE(library.cues.size() == 2);
    CHECK(library.issues.empty());

    const Cue* deathStab = library.Find({.kind = CueTrigger::Kind::Skill, .number = DeathStab});
    REQUIRE(deathStab != nullptr);
    CHECK(deathStab->id == "skill.deathStab");
    const std::vector<CueStep>& cast = deathStab->StepsOf(CuePhase::Cast);
    REQUIRE(cast.size() == 2);
    CHECK(cast[0].system == "test.strike");
    CHECK(cast[0].at == CueRole::Caster);
    REQUIRE(cast[0].parameters.size() == 1);
    CHECK(cast[0].parameters[0].name == "victim");
    CHECK(cast[0].parameters[0].role == CueRole::Target);
    CHECK(cast[1].hook == "markHurt");
    CHECK(cast[1].at == CueRole::Target);
    CHECK(deathStab->StepsOf(CuePhase::Hit).empty());

    // A monster's trigger is its number and the animation's name.
    const Cue* queen = library.Find({.kind = CueTrigger::Kind::Monster, .number = QueenRainier, .animation = 3});
    REQUIRE(queen != nullptr);
    CHECK(queen->StepsOf(CuePhase::Hit).size() == 1);
    CHECK(library.Find({.kind = CueTrigger::Kind::Monster, .number = QueenRainier, .animation = 4}) == nullptr);
    CHECK(library.Find({.kind = CueTrigger::Kind::Skill, .number = QueenRainier}) == nullptr);
}

TEST_CASE("A cue that is wrong is left out with the problem [effects][cues]")
{
    SUBCASE("two cues of one trigger")
    {
        const CueLibrary library = Read(std::string(DeathStabCue) + R"(,
            {"id": "skill.deathStab2", "trigger": {"skill": 43}, "phases": {"cast": [{"hook": "x"}]}})");
        CHECK(library.cues.size() == 1);
        CHECK(HasIssueAt(library.issues, "cues[1].trigger"));
    }
    SUBCASE("two cues of one id")
    {
        const CueLibrary library = Read(std::string(DeathStabCue) + R"(,
            {"id": "skill.deathStab", "trigger": {"skill": 44}, "phases": {"cast": [{"hook": "x"}]}})");
        CHECK(library.cues.size() == 1);
        CHECK(HasIssueAt(library.issues, "cues[1].id"));
    }
    SUBCASE("a phase that is not one")
    {
        const CueLibrary library =
            Read(R"({"id": "skill.a", "trigger": {"skill": 1}, "phases": {"impact": [{"hook": "x"}]}})");
        CHECK(library.cues.empty());
        CHECK(HasIssueAt(library.issues, "cues[0].phases.impact"));
    }
    SUBCASE("a step with a system and a hook")
    {
        const CueLibrary library = Read(
            R"({"id": "skill.a", "trigger": {"skill": 1}, "phases": {"cast": [{"system": "test.strike", "hook": "x"}]}})");
        CHECK(library.cues.empty());
        CHECK(HasIssueAt(library.issues, "cues[0].phases.cast[0]"));
    }
    SUBCASE("a monster animation that is not one")
    {
        const CueLibrary library = Read(
            R"({"id": "monster.a", "trigger": {"monster": 1, "action": "dance"}, "phases": {"hit": [{"hook": "x"}]}})");
        CHECK(library.cues.empty());
        CHECK(HasIssueAt(library.issues, "cues[0].trigger.action"));
    }
    SUBCASE("a role that is not one")
    {
        const CueLibrary library =
            Read(R"({"id": "skill.a", "trigger": {"skill": 1}, "phases": {"cast": [{"hook": "x", "at": "ally"}]}})");
        CHECK(library.cues.empty());
        CHECK(HasIssueAt(library.issues, "cues[0].phases.cast[0].at"));
    }
    SUBCASE("another format version")
    {
        const CueLibrary library = ReadCues(R"({"formatVersion": 2, "cues": []})", "Cues.json");
        CHECK(HasIssueAt(library.issues, "formatVersion"));
    }
}

TEST_CASE("A cue starts only systems that exist, with object parameters they declare [effects][cues]")
{
    Fixture f;
    const auto systems = Data::Effects::Systems::LoadSystems(
        std::vector{Source("test.strike",
                           R"("parameters": {"victim": {"type": "object"}, "power": {"type": "number", "default": 1}},
            "emitters": [{"name": "spark", "capacity": 4, "spawn": [{"module": "burst", "count": 1}],
            "initialize": [{"module": "lifetime", "value": {"frames": 5}}]}])")},
        f.modules.Lookup());
    REQUIRE(systems.systems.size() == 1);

    std::vector<Data::Items::ItemDataIssue> issues;
    CheckCueSystems(Read(DeathStabCue), systems, "Cues.json", issues);
    INFO(Issues(issues));
    CHECK(issues.empty());

    CheckCueSystems(Read(R"({"id": "skill.a", "trigger": {"skill": 1},
        "phases": {"cast": [{"system": "test.missing"}, {"system": "test.strike", "parameters": {"power": "target"}}]}})"),
                    systems, "Cues.json", issues);
    CHECK(HasIssueAt(issues, "skill.a.cast"));
    CHECK(HasIssueAt(issues, "skill.a.cast.parameters.power"));
}

TEST_CASE("A cue's phase starts its systems at their roles and calls its hooks [effects][cues]")
{
    Fixture f;
    // An element at the victim's weapon, so where it is shows which object the parameter got.
    f.Load({Source("test.strike", R"("parameters": {"victim": {"type": "object"}},
        "emitters": [{"name": "spark", "capacity": 4, "spawn": [{"module": "burst", "count": 1}],
        "initialize": [{"module": "lifetime", "value": {"frames": 5}},
                       {"module": "atAttachPoint", "object": {"parameter": "victim"}, "point": "weapon.right"}],
        "renderers": [{"renderer": "billboard", "texture": "Effect/flare01.jpg"}]}])")});
    const CueLibrary library = Read(DeathStabCue);
    REQUIRE(library.cues.size() == 1);
    const Cue& cue = library.cues[0];
    const CueActor caster{f.caster, f.view.positions[f.caster], 90.f};
    const CueActor target{f.target, f.view.positions[f.target], 0.f};

    SUBCASE("with a target")
    {
        CHECK(PlayCuePhase(cue, CuePhase::Cast, {caster, target}, f.world, f.At()) == 1);
        CHECK(f.Elements() == 1);
        CHECK(f.sink.log == std::vector<std::string>{"hook markHurt"});
        Drawer drawer;
        f.world.Describe(f.At(), drawer);
        REQUIRE(drawer.sprites.size() == 1);
        CHECK(drawer.sprites[0].position[0] == doctest::Approx(1500.f));
        CHECK(drawer.sprites[0].position[2] == doctest::Approx(120.f));
    }
    SUBCASE("a phase without steps plays nothing")
    {
        CHECK(PlayCuePhase(cue, CuePhase::Hit, {caster, target}, f.world, f.At()) == 0);
        CHECK(f.Elements() == 0);
    }
    SUBCASE("without a target, the steps that need one are skipped")
    {
        CHECK(PlayCuePhase(cue, CuePhase::Cast, {caster, {}}, f.world, f.At()) == 0);
        CHECK(f.Elements() == 0);
        CHECK(f.sink.log.empty());
    }
}

TEST_CASE("The shipped cue file reads, and its systems are shipped [effects][cues]")
{
    const std::filesystem::path data = MU_TEST_DATA_DIR;
    std::ifstream file(data / "Effects" / "Cues.json", std::ios::binary);
    REQUIRE(file.is_open());
    std::ostringstream text;
    text << file.rdbuf();
    const CueLibrary cues = ReadCues(text.str(), "Data/Effects/Cues.json");
    INFO(Issues(cues.issues));
    CHECK(cues.issues.empty());

    std::vector<SystemSource> sources;
    const std::filesystem::path systems = data / "Effects" / "Systems";
    if (std::filesystem::exists(systems))
    {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(systems))
        {
            if (entry.path().extension() != ".json")
                continue;
            std::ifstream system(entry.path(), std::ios::binary);
            std::ostringstream systemText;
            systemText << system.rdbuf();
            sources.push_back({entry.path().stem().string(), entry.path().generic_string(), systemText.str()});
        }
    }
    Fixture f;
    const auto library = Data::Effects::Systems::LoadSystems(sources, f.modules.Lookup());
    std::vector<Data::Items::ItemDataIssue> issues;
    CheckCueSystems(cues, library, "Data/Effects/Cues.json", issues);
    INFO(Issues(issues));
    CHECK(issues.empty());
}
