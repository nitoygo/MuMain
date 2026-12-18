#include "doctest.h"

#include "UI/HUD/Skills/SkillHotkeyAssign.h"

using UI::Skills::HotkeyAssign;
using UI::Skills::HotkeyAssignHoldMs;

namespace
{
constexpr int Skill = 7;
constexpr std::uint64_t Start = 1000;
} // namespace

TEST_CASE("Skill hotkey assign: a quick click picks the skill and arms nothing [ui][skills]")
{
    HotkeyAssign assign;
    assign.Press(Skill, Start);
    assign.Update(Start + HotkeyAssignHoldMs - 1);
    CHECK(assign.TakeClick());
    CHECK(assign.Armed() == HotkeyAssign::NoSkill);
}

TEST_CASE("Skill hotkey assign: a held press arms the skill and swallows its click [ui][skills]")
{
    HotkeyAssign assign;
    assign.Press(Skill, Start);
    assign.Update(Start + HotkeyAssignHoldMs);
    CHECK(assign.Armed() == Skill);
    CHECK_FALSE(assign.TakeClick());
    // The next press is an ordinary click again; the skill stays armed until a digit or Disarm().
    assign.Press(Skill, Start + 2000);
    CHECK(assign.TakeClick());
    CHECK(assign.Armed() == Skill);
    assign.Disarm();
    CHECK(assign.Armed() == HotkeyAssign::NoSkill);
}

TEST_CASE("Skill hotkey assign: leaving the skill before the hold arms nothing [ui][skills]")
{
    HotkeyAssign assign;
    assign.Press(Skill, Start);
    assign.Leave();
    assign.Update(Start + HotkeyAssignHoldMs * 2);
    CHECK(assign.Armed() == HotkeyAssign::NoSkill);
}

TEST_CASE("Skill hotkey assign: a press that armed its skill swallows its click even after leaving it [ui][skills]")
{
    HotkeyAssign assign;
    assign.Press(Skill, Start);
    assign.Update(Start + HotkeyAssignHoldMs);
    REQUIRE(assign.Armed() == Skill);
    // The pointer slips off the cell and back before the release.
    assign.Leave();
    CHECK_FALSE(assign.TakeClick());
    CHECK(assign.Armed() == Skill);
}

TEST_CASE("Skill hotkey assign: a new held press arms its own skill in place of the armed one [ui][skills]")
{
    constexpr int Other = 9;
    HotkeyAssign assign;
    assign.Press(Skill, Start);
    assign.Update(Start + HotkeyAssignHoldMs);
    CHECK_FALSE(assign.TakeClick());
    assign.Press(Other, Start + 2000);
    assign.Update(Start + 2000 + HotkeyAssignHoldMs);
    CHECK(assign.Armed() == Other);
}
