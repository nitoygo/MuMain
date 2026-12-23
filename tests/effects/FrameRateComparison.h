#pragma once

#include "EffectRecorder.h"

#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>

// What a recorded call does differently at frame factor 0.5 (50 FPS) than at frame factor 1 (25 FPS, the rate the game
// was made for), in reference time: frame k at 25 FPS is frame 2k at 50 FPS. A call whose move steps by the frame and
// not by the time it covers moves, dies or spawns differently; one that steps by time does the same within float
// steps. The 25 FPS record is the reference: it is the game as it was made.
namespace FrameRateComparison
{
// The recorded call's own object and how the recorder treats what it makes.
struct Subject
{
    // "Effects[0]" or "Particles[0]": the slot of the call's own object.
    std::string_view slot;
    // The pools the recorder empties after each frame ("Particles[", "Joints["): a live slot there is a spawn of
    // that frame, so their live slots count spawns, not time alive.
    std::span<const std::string_view> spawnPools;
};

// The records of one call: at 25 FPS and at 50 FPS, each also with another seed (what chance changes at that rate).
struct Records
{
    const EffectRecorder::Record& reference;
    const EffectRecorder::Record& otherSeed;
    const EffectRecorder::Record& half;
    const EffectRecorder::Record& halfOtherSeed;
};

// The differences, "; " between them, or "" when the call does the same at both rates in reference time. What the
// other seed changes is chance, not the frame rate: those fields are left out, and lifetimes and children differ only
// when both seeds at 50 FPS lie apart from both at 25 FPS.
//  - "<field> at <k>": the first reference frame where a field of the subject differs beyond float steps;
//  - "lives <a> vs <b>": reference frames the subject lives at 25 and at 50 FPS;
//  - "spawns <a> vs <b>": objects it makes in the spawn pools, at 25 and at 50 FPS (the same game time);
//  - "children <a> vs <b>": reference frames the other objects it keeps alive live in all, at 25 and at 50 FPS.
[[nodiscard]] std::string Compare(const Records& records, Subject subject);

// The description of a call without its frame factor, so the two records of one call share it.
[[nodiscard]] std::string CallOf(std::string_view description);

// A list of the calls that differ (EffectFrameRate.txt): "<call>\t<differences>" per line, the other calls left out.
using Findings = std::map<std::string, std::string, std::less<>>;
[[nodiscard]] Findings Read(const std::filesystem::path& file);
void Write(const std::filesystem::path& file, std::string_view header, const Findings& findings);
} // namespace FrameRateComparison
