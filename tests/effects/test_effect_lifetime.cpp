#include "stdafx.h"

#include "doctest.h"

#include "EffectRecorder.h"
#include "EffectTestData.h"
#include "LifetimeBaseline.h"
#include "PinnedWorld.h"

#include "Core/Globals/_enum.h"
#include "Data/GameData/EffectData/EffectKind.h"
#include "Data/GameData/EffectData/EffectTypeCatalogue.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace EffectRecorder;
using Data::Effects::EffectKind;
using LifetimeBaseline::Truncated;

namespace
{
// The effect lifetime baseline (LifetimeBaseline.h).
constexpr const char* LifetimeBaselineHeader =
    "# What CreateEffect and the MoveEffects frames after it do for every effect\n"
    "# type: one line per recorded call, the name of the type and the call, then a\n"
    "# digest of its whole lifetime record (EffectRecorder::RecordEffectLifetime).\n"
    "# Moving an effect's creation or move into data leaves its lines as they are; a\n"
    "# deliberate change rewrites them (MU_EFFECT_RECORDER_WRITE=1).\n";
const LifetimeBaseline::File Baseline{MU_EFFECT_LIFETIME_BASELINE, LifetimeBaselineHeader};

// The effect draws baseline: the same lines, each with the digest of what the call's frames drew.
constexpr const char* DrawsBaselineHeader =
    "# What the effect passes draw in each frame of every effect type's recorded lifetime:\n"
    "# one line per recorded call, then a digest of its draws (DrawRecorder::DrawFrame).\n"
    "# Moving an effect into an effect system leaves its lines as they are; a deliberate\n"
    "# change rewrites them (MU_EFFECT_RECORDER_WRITE=1).\n";
const LifetimeBaseline::File DrawsBaseline{MU_EFFECT_DRAWS_BASELINE, DrawsBaselineHeader};

// The SubTypes other than 0 that a type's creation data or its code in CreateEffect, MoveEffect or its move handler
// tells apart.
const std::map<std::string, std::vector<int>, std::less<>> MoreSubTypes = {
    {"airForce", {1}},
    {"aliceBuffSkillEffect", {1, 2, 3, 4}},
    {"aliceBuffSkillEffect2", {1, 2, 3, 4}},
    {"arrow", {1, 2, 3, 4, 5}},
    {"arrowAutoLoad", {1}},
    {"arrowBomb", {2, 99}},
    {"arrowDarkStinger", {1, 2, 3, 4}},
    {"arrowDrill", {2}},
    {"arrowGamble", {1, 2, 3, 4}},
    {"arrowHoly", {1}},
    {"arrowImpact", {1}},
    {"arrowLaser", {1, 2, 3, 4}},
    {"arrowNature", {1, 2, 3, 4}},
    {"arrowRing", {1, 2, 3, 4}},
    {"arrowSaw", {1, 2, 3, 4}},
    {"arrowSpark", {1, 2, 3, 4}},
    {"arrowSteel", {1, 2, 3, 4}},
    {"arrowTanker", {1, 2, 3, 4}},
    {"arrowTankerHit", {1, 2}},
    {"arrowThunder", {1, 2, 3, 4}},
    {"arrowV", {1, 2, 3, 4}},
    {"arrowWing", {1, 2, 3, 4}},
    {"arrowsre6", {1, 2}},
    {"bigStone1", {5}},
    {"bigStone2", {5}},
    {"bigStonePart1", {2, 3}},
    {"bigStonePart2", {2, 3}},
    {"bladeSkill", {1}},
    {"blizzard", {1}},
    {"blizzardModel", {1, 2}},
    {"blowOfDestruction", {1, 2}},
    {"bone1", {5}},
    {"bone2", {5}},
    {"bossAttack", {1, 10, 12, 13, 14}},
    {"bossLaser", {1, 2}},
    {"bossLaser2", {1, 2}},
    {"bossLaser3", {1, 2}},
    {"butterfly1", {1, 2, 3}},
    {"chainLightning", {1, 2}},
    {"changeUpCylinder", {1, 2}},
    {"changeUpEffect", {1, 2}},
    {"changeUpNasa", {1, 2, 3}},
    {"circle", {1, 2, 3, 4}},
    {"circleLight", {1, 2, 3, 4}},
    {"condraStone", {1, 2}},
    {"condraStone1", {1, 2}},
    {"condraStone2", {1, 2}},
    {"condraStone3", {1, 2}},
    {"condraStone4", {1, 2}},
    {"condraStone5", {1, 2}},
    {"crater", {1, 2}},
    {"damage01Mono", {1}},
    {"darkLordSkill", {1, 2}},
    {"darkScream", {1, 2, 3, 4}},
    {"darkScreamFire", {1, 2, 3, 4}},
    {"deathSpiSkill", {1}},
    {"doorCrushEffect", {1}},
    {"earthQuake1", {1}},
    {"earthQuake2", {1, 2}},
    {"earthQuake5", {1}},
    {"earthQuake8", {1}},
    {"effectSapitresAttack2", {1, 10, 12, 13, 14}},
    {"effectSkuraItem", {1}},
    {"effectThunderNapinAttack1", {1}},
    {"empireGuardianBlowOfDestruction", {1}},
    {"empireGuardianBossFlameStrike", {1, 3, 11, 12, 20}},
    {"eventCloud", {1}},
    {"fallStoneEffect", {1, 2, 3}},
    {"feather", {1, 2, 3}},
    {"featherForeign", {4}},
    {"fenrirFootThunder", {1, 2, 3, 4}},
    {"fenrirSkillDamage", {1, 2, 3}},
    {"fenrirThunder", {1, 2, 3}},
    {"fireCursedLich", {1, 2, 3, 4, 12}},
    {"fireHik2Mono", {1}},
    {"fireModel", {1, 2, 3, 4, 5, 6, 7, 8, 9}},
    {"firecracker", {1}},
    {"firecracker2", {1}},
    {"flame", {1, 2, 3, 4, 5, 6}},
    {"flare", {1, 2, 3}},
    {"flareForce", {1, 2, 4, 5, 7}},
    {"flyBigStone1", {1, 2, 88, 99}},
    {"flyBigStone2", {1, 88, 99}},
    {"gate", {1, 2}},
    {"gate2", {1, 2}},
    {"gatePart1", {1, 2}},
    {"gatePart2", {1, 2}},
    {"gatePart3", {1, 2}},
    {"gathering", {1, 2, 3}},
    {"golemStone", {2, 3}},
    {"halloweenCandyBlue", {1}},
    {"halloweenCandyHobak", {1}},
    {"halloweenCandyOrange", {1}},
    {"halloweenCandyRed", {1}},
    {"halloweenCandyStar", {1}},
    {"halloweenCandyYellow", {1}},
    {"ice", {1, 2}},
    {"iceSmall", {1, 10, 12, 13, 14}},
    {"illusionOfKundun", {1, 2, 3, 4, 5}},
    {"infinityArrow", {1}},
    {"infinityArrow1", {1, 2, 3}},
    {"infinityArrow2", {1, 2, 3}},
    {"infinityArrow3", {1, 2, 3}},
    {"jointForce", {1}},
    {"jointThunder", {1}},
    {"knightPlancrackA", {1}},
    {"kundunPart1", {1, 2, 3, 4, 5}},
    {"kundunPart2", {1, 2, 3, 4, 5}},
    {"kundunPart3", {1, 2, 3, 4, 5}},
    {"kundunPart4", {1, 2, 3, 4, 5}},
    {"kundunPart5", {1, 2, 3, 4, 5}},
    {"kundunPart6", {1, 2, 3, 4, 5}},
    {"kundunPart7", {1, 2, 3, 4, 5}},
    {"kundunPart8", {1, 2, 3, 4, 5}},
    {"kundunSkill", {1, 2}},
    {"laceArrow", {1, 2, 3, 4}},
    {"laser", {3}},
    {"light", {1, 2, 3}},
    {"lightRed", {1, 3, 4}},
    {"lightning2", {1}},
    {"lightningOrb", {1}},
    {"lightningShock", {1, 2}},
    {"magic", {2, 3, 4, 7, 8, 9, 10, 11, 12, 13, 14}},
    {"magic2", {2}},
    {"magicCircle1", {1, 4, 6, 7, 8, 9, 10, 11, 12, 13, 15}},
    {"magicCircle1Model", {1, 2}},
    {"magicGround2", {1, 4, 6, 7, 8, 9, 10, 11, 12, 13, 15}},
    {"magicZin", {1, 2}},
    {"manaRune", {1}},
    {"mayaHandSkill", {1}},
    {"meteo1", {1, 10, 12, 13, 14}},
    {"meteo2", {1, 10, 12, 13, 14}},
    {"moonHarvestMoon", {1, 2}},
    {"multiShot1", {1, 2, 3, 4}},
    {"multiShot2", {1, 2, 3, 4}},
    {"multiShot3", {1, 2, 3, 4}},
    {"narcondraStone", {1, 2}},
    {"narcondraStone1", {1, 2}},
    {"narcondraStone2", {1, 2}},
    {"narcondraStone3", {1, 2}},
    {"orora", {1, 2, 3}},
    {"pierPart", {1, 2}},
    {"piercing", {1, 2, 3}},
    {"piercing2", {1, 2}},
    {"pinLight", {1, 2, 3, 4}},
    {"ring", {1, 3, 5}},
    {"shieldCrash", {1, 2}},
    {"shiny5", {1, 2, 3}},
    {"shockWave", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14}},
    {"shockWave1", {1, 2, 3, 4, 5}},
    {"shockWaveGround1", {1, 2}},
    {"shockWaveSpin1", {1}},
    {"skillInferno", {1, 2, 3, 4, 5, 6, 8, 9, 10}},
    {"skillJavelin", {1, 2}},
    {"skinShell", {1}},
    {"skull", {1, 2, 3, 4}},
    {"skullModel", {1}},
    {"snow2", {5, 10, 11, 12, 13, 14}},
    {"snow3", {5, 10, 11, 12, 13, 14}},
    {"stone1", {5, 10, 11, 12, 13, 14}},
    {"stone2", {5, 10, 11, 12, 13, 14}},
    {"stoneCoffin", {1, 2}},
    {"stoneCoffin2", {1, 2}},
    {"storm", {1, 2, 3, 4, 5, 6, 7, 8}},
    {"storm2", {1, 2}},
    {"stunStone", {1}},
    {"summonerEquipHeadNeil", {1}},
    {"summonerEquipHeadSahamutt", {1}},
    {"summonerSummonLagul", {1}},
    {"summonerSummonNeil", {1, 2}},
    {"summonerSummonSahamutt", {1, 2}},
    {"swordEffectMono", {1, 2}},
    {"swordForce", {1}},
    {"swordForceModel", {1, 2, 3}},
    {"swordLeft01EmpireGuardianBossGaion", {1, 3, 11, 12, 20}},
    {"swordLeft02EmpireGuardianBossGaion", {1, 3, 11, 12, 20}},
    {"swordMain01EmpireGuardianBossGaion", {1, 3, 11, 12, 20}},
    {"swordRight01EmpireGuardianBossGaion", {1, 3, 11, 12, 20}},
    {"swordRight02EmpireGuardianBossGaion", {1, 3, 11, 12, 20}},
    {"targetMonsterEffect", {1}},
    {"twinTailEffect", {1, 2}},
    {"twlight", {1, 2, 3, 4, 5}},
    {"volcanoOfMonk", {1, 2, 3}},
    {"wallPart1", {2, 3}},
    {"wallPart2", {2, 3}},
    {"warp", {1}},
    {"warp2", {1}},
    {"warp3", {1}},
    {"warp4", {1}},
    {"warp5", {1}},
    {"warp6", {1}},
    {"waves", {1, 2, 3, 4, 5, 6}},
    {"windForce", {1, 2, 3, 4, 5}},
    {"wolfHeadEffect", {1, 2}},
    {"wolfHeadEffect2", {3, 4, 5, 6}},
    {"woosistone", {1}},
};

// The type and SubType ("skillInferno subType 3") of each SubType above that is not recorded, with why.
const std::map<std::string, std::string, std::less<>> NotRecorded = {
    {"skillInferno subType 3", "no caller creates it, and its move reads its owner's owner, which no caller sets"},
};

// The type and SubType of each SubType above that is created with another owner than the hero, the owner its callers
// pass, with why.
const std::map<std::string, std::pair<Owner, std::string>, std::less<>> OtherOwners = {
    {"summonerSummonLagul subType 1",
     {Owner::Joint, "the summoning joint creates it, and its creation sets that joint's target"}},
};

// The type and SubType ("warp subType 0") of each effect that outlives LifetimeFrameLimit frames by design, with why.
// They do not die with their owner: the game ends them from outside (a map change clears every effect, a buff's end
// deletes its effect), which the recording does not play. A recording of any other effect that the limit cuts off
// fails.
const std::map<std::string, std::string, std::less<>> PersistentEffects = {
    {"dragon subType 0", "its move puts its life back to 1000 at 10: map scenery, cleared with the map"},
    {"effectSdAura subType 0", "its move holds its life at 100: deleted when the SD buff ends"},
    {"swellOfMagicPowerBuffEffect subType 0", "its move holds its life at 999: deleted when the buff ends"},
    {"towerGatePlane subType 0", "its move holds its life at 100: castle siege scenery, cleared with the map"},
    {"warp subType 0", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp subType 1", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp2 subType 0", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp2 subType 1", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp3 subType 0", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp3 subType 1", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp4 subType 0", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp4 subType 1", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp5 subType 0", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp5 subType 1", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp6 subType 0", "created with 16777215 life: a warp gate, cleared with the map"},
    {"warp6 subType 1", "created with 16777215 life: a warp gate, cleared with the map"},
};

bool Persistent(std::string_view description)
{
    for (const auto& [effect, reason] : PersistentEffects)
    {
        if (description.starts_with(effect + " "))
            return true;
    }
    return false;
}

// The baseline is checked in this many parts, each a test case of its own, so each stays within the test timeout
// (MU_TEST_CASE_TIMEOUT_SECONDS) on the slowest runner: at 16 the heaviest part took 120 s on macOS.
constexpr int LifetimeParts = 32;

// The hero's effect, with the hero's key as the caster's: the move code of many effects reads its owner, and some
// the caster's character (CharactersClient[PKKey]), as the game's callers pass them together.
EffectCall CallOf(int type, int subType = 0)
{
    EffectCall call;
    call.type = type;
    call.subType = subType;
    call.owner = Owner::Hero;
    call.pkKey = 0;
    return call;
}

// Each call of the types whose place in name order is `part` modulo `parts`, with its description, at both frame
// factors in slot pattern A only: test_effect_creation already covers what an effect does with slots and owners that
// pattern B fills, and a second pattern would double the run. The records are
// made one at a time by the caller: all of them together would not fit in memory.
void ForEachCall(int part, int parts,
                 const std::function<void(const std::string&, const EffectCall&, const Conditions&)>& visit)
{
    Data::Effects::EffectTypeCatalogue catalogue;
    catalogue.Build(EffectKind::Effect,
                    EffectTestData::ShippedTypes().types[Data::Effects::ToIndex(EffectKind::Effect)]);
    const std::vector<std::string_view> names = catalogue.GetNames(EffectKind::Effect);
    for (size_t index = static_cast<size_t>(part); index < names.size(); index += static_cast<size_t>(parts))
    {
        const std::string_view name = names[index];
        std::vector<int> subTypes{0};
        if (const auto more = MoreSubTypes.find(name); more != MoreSubTypes.end())
        {
            subTypes.insert(subTypes.end(), more->second.begin(), more->second.end());
        }
        for (const int subType : subTypes)
        {
            if (NotRecorded.contains(std::string(name) + " subType " + std::to_string(subType)))
                continue;
            EffectCall call = CallOf(*catalogue.FindType(EffectKind::Effect, name), subType);
            if (const auto other = OtherOwners.find(std::string(name) + " subType " + std::to_string(subType));
                other != OtherOwners.end())
                call.owner = other->second.first;
            for (const Conditions& conditions : AllConditions())
            {
                if (conditions.pattern == SlotPattern::A)
                    visit(std::string(name) + " " + DescribeArguments(call, conditions), call, conditions);
            }
        }
    }
}
} // namespace

TEST_CASE("An effect lifetime is recorded until the effect dies and two frames more [effects][lifetime]")
{
    EffectTestData::BuildShippedRegistry();
    // MODEL_AIR_FORCE SubType 0 is created with 15 life and dies when it runs out.
    const Record record = RecordEffectLifetime(CallOf(MODEL_AIR_FORCE), {1.f, SlotPattern::A});
    CHECK(Find(record, "create: Effects[0].Live") == "true");
    CHECK(Find(record, "frames") == "17");
    CHECK_FALSE(Truncated(record));
}

TEST_CASE("An effect lifetime gives the same record when it is repeated [effects][lifetime]")
{
    EffectTestData::BuildShippedRegistry();
    const Conditions conditions{0.5f, SlotPattern::B};
    Record firstDraws;
    const Record first = RecordEffectLifetime(CallOf(MODEL_AIR_FORCE, 1), conditions, &firstDraws);
    RecordEffectLifetime(CallOf(MODEL_STORM), conditions);
    Record secondDraws;
    const Record second = RecordEffectLifetime(CallOf(MODEL_AIR_FORCE, 1), conditions, &secondDraws);
    INFO(ToText(Compare(first, second)));
    CHECK(first == second);
    INFO(ToText(Compare(firstDraws, secondDraws)));
    CHECK(firstDraws == secondDraws);
}

TEST_CASE("Each frame of an effect lifetime records what the effect passes drew [effects][lifetime]")
{
    EffectTestData::BuildShippedRegistry();
    Record draws;
    const Record record = RecordEffectLifetime(CallOf(MODEL_AIR_FORCE), {1.f, SlotPattern::A}, &draws);
    INFO(ToText(draws));
    std::string position;
    for (int axis = 0; axis < 3; ++axis)
    {
        const std::string path = "create: Effects[0].Position[" + std::to_string(axis) + "]";
        position += (axis == 0 ? "" : ",") + Find(record, path).value_or("?");
    }
    // The state its draw sets, then its model through the model drawer, where it is.
    CHECK(Find(draws, "frame 1: draw.0").value_or("").starts_with("state blend=glow "));
    const std::string mesh = Find(draws, "frame 1: draw.1").value_or("");
    CHECK(mesh.starts_with("mesh model=" + std::to_string(MODEL_AIR_FORCE) + " "));
    CHECK(mesh.find(" origin=" + position + " ") != std::string::npos);
    // Once it died, the passes only set their state: nothing is drawn.
    for (const RecordedValue& draw : draws)
    {
        if (draw.path.starts_with("frame 17: "))
        {
            CHECK_MESSAGE((draw.value.starts_with("state ") || draw.value.starts_with("renderer.blend ") ||
                           draw.value.starts_with("renderer.depthTest ") || draw.value == "renderer.disableBlend"),
                          draw.value);
        }
    }
}

TEST_CASE("Every SubType that is not recorded is one the table lists [effects][lifetime]")
{
    for (const auto& [effect, reason] : NotRecorded)
    {
        const size_t space = effect.find(" subType ");
        REQUIRE(space != std::string::npos);
        const auto more = MoreSubTypes.find(effect.substr(0, space));
        REQUIRE(more != MoreSubTypes.end());
        CHECK_MESSAGE(std::ranges::find(more->second, std::stoi(effect.substr(space + 9))) != more->second.end(),
                      effect);
    }
}

// MU_EFFECT_RECORDER_WRITE=1 writes the baseline anew from the current code.
TEST_CASE("The effect lifetime baseline has one line per recorded call [effects][lifetime]")
{
    if (std::getenv("MU_EFFECT_RECORDER_WRITE") != nullptr)
    {
        EffectTestData::BuildShippedRegistry();
        std::vector<std::pair<std::string, std::string>> lines;
        std::vector<std::pair<std::string, std::string>> drawLines;
        ForEachCall(
            0, 1,
            [&lines, &drawLines](const std::string& description, const EffectCall& call, const Conditions& conditions)
            {
                Record draws;
                lines.emplace_back(description,
                                   LifetimeBaseline::ValueOf(RecordEffectLifetime(call, conditions, &draws)));
                drawLines.emplace_back(description, LifetimeBaseline::ValueOf(draws));
            });
        Baseline.Write(lines);
        DrawsBaseline.Write(drawLines);
        return;
    }
    std::vector<std::string> calls;
    ForEachCall(0, 1, [&calls](const std::string& description, const EffectCall&, const Conditions&)
                { calls.push_back(description); });
    for (const LifetimeBaseline::File* file : {&Baseline, &DrawsBaseline})
    {
        const LifetimeBaseline::Lines expected = file->ReadBaseline();
        REQUIRE(expected.size() == calls.size());
        for (const auto& [description, digest] : file->ReadPlatformLines())
        {
            CHECK_MESSAGE(expected.contains(description), description);
        }
        for (const std::string& call : calls)
        {
            CHECK_MESSAGE(expected.contains(call), call);
        }
    }
}

namespace
{
// The whole lifetime record of each type of the part: a change to a type's creation or move, to the shared part of
// MoveEffect or to what a move creates fails.
void CheckLifetimes(int part)
{
    if (std::getenv("MU_EFFECT_RECORDER_WRITE") != nullptr)
    {
        return;
    }
    EffectTestData::BuildShippedRegistry();
    LifetimeBaseline::Checker checker(Baseline);
    LifetimeBaseline::Checker drawsChecker(DrawsBaseline);
    ForEachCall(
        part, LifetimeParts,
        [&checker, &drawsChecker](const std::string& description, const EffectCall& call, const Conditions& conditions)
        {
            Record draws;
            const std::uint64_t unnamed = PinnedWorld::UnnamedDrawKeys();
            const Record record = RecordEffectLifetime(call, conditions, &draws);
            checker.Check(description, record);
            drawsChecker.Check(description, draws);
            CHECK_MESSAGE(PinnedWorld::UnnamedDrawKeys() == unnamed,
                          description << " drew random values keyed by an object the recording cannot name");
            if (Truncated(record))
            {
                CHECK_MESSAGE(Persistent(description), description << " outlives the frame limit");
            }
        });
}
} // namespace

// One test case per part, so each stays well inside the time a test case may take.
#define MU_EFFECT_LIFETIME_PART(part)                                                                                  \
    TEST_CASE("Effect types of part " #part " of 32 live as their recorded lifetimes [effects][lifetime]")             \
    {                                                                                                                  \
        CheckLifetimes(part - 1);                                                                                      \
    }

MU_EFFECT_LIFETIME_PART(1)
MU_EFFECT_LIFETIME_PART(2)
MU_EFFECT_LIFETIME_PART(3)
MU_EFFECT_LIFETIME_PART(4)
MU_EFFECT_LIFETIME_PART(5)
MU_EFFECT_LIFETIME_PART(6)
MU_EFFECT_LIFETIME_PART(7)
MU_EFFECT_LIFETIME_PART(8)
MU_EFFECT_LIFETIME_PART(9)
MU_EFFECT_LIFETIME_PART(10)
MU_EFFECT_LIFETIME_PART(11)
MU_EFFECT_LIFETIME_PART(12)
MU_EFFECT_LIFETIME_PART(13)
MU_EFFECT_LIFETIME_PART(14)
MU_EFFECT_LIFETIME_PART(15)
MU_EFFECT_LIFETIME_PART(16)
MU_EFFECT_LIFETIME_PART(17)
MU_EFFECT_LIFETIME_PART(18)
MU_EFFECT_LIFETIME_PART(19)
MU_EFFECT_LIFETIME_PART(20)
MU_EFFECT_LIFETIME_PART(21)
MU_EFFECT_LIFETIME_PART(22)
MU_EFFECT_LIFETIME_PART(23)
MU_EFFECT_LIFETIME_PART(24)
MU_EFFECT_LIFETIME_PART(25)
MU_EFFECT_LIFETIME_PART(26)
MU_EFFECT_LIFETIME_PART(27)
MU_EFFECT_LIFETIME_PART(28)
MU_EFFECT_LIFETIME_PART(29)
MU_EFFECT_LIFETIME_PART(30)
MU_EFFECT_LIFETIME_PART(31)
MU_EFFECT_LIFETIME_PART(32)
