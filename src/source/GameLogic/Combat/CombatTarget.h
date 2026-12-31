#pragma once

class CHARACTER;

// Resolves the current attack target tile from the selection (or the ground
// cursor) and records it on the character. `skill` and `distance` are the skill
// being cast and its range, used to keep a direction skill's aim within range.
// Extracted from ZzzInterface.cpp.
namespace GameLogic::Combat
{
bool CheckTarget(CHARACTER* c, int skill, float distance);

// While one is alive, CheckTarget aims at the caster's own tile and ignores the selection and the cursor. The class
// attack code calls CheckTarget again on its own, so an automated cast without a target needs this for the whole call:
// a resting cursor behind a wall would otherwise send the hero walking there instead of casting.
class SelfAimScope
{
public:
    SelfAimScope();
    ~SelfAimScope();
    SelfAimScope(const SelfAimScope&) = delete;
    SelfAimScope& operator=(const SelfAimScope&) = delete;

private:
    bool m_previous;
};

// CheckTarget's ground branch: aims `c` at the ground point `ground` (x, y, z in world units), pulled into range for a
// direction skill, and sets TargetX/TargetY to its tile.
void AimAtGround(CHARACTER* c, int skill, float distance, const float ground[3]);
}
