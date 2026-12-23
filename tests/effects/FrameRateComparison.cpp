#include "stdafx.h"

#include "FrameRateComparison.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace FrameRateComparison
{
namespace
{
using EffectRecorder::Record;

// Frames at 50 FPS per frame at 25 FPS.
constexpr int HalfFramesPerReferenceFrame = 2;

// How far a field may differ and still be the same move. Stepping by time in two half steps instead of one full step
// rounds differently, and an integration (a velocity added to a position, then slowed) lands a little apart; a
// move that steps by the frame differs by about what it moves in a frame, far more.
constexpr double FieldAbsoluteStep = 0.01;
constexpr double FieldRelativeStep = 0.001;

// Reference frames a lifetime may differ by: a life that runs out between two half frames ends one half frame later.
constexpr int LifeToleranceFrames = 1;

// Children differ beyond chance when one rate keeps this many times as much alive as the other, and at least this
// many reference frames of it: a chance per frame that scales with the frame factor keeps about as much alive at
// either rate.
constexpr double ChildRatio = 1.5;
constexpr int ChildFloor = 4;

constexpr std::string_view FramePrefix = "frame ";
constexpr std::string_view LiveField = ".Live";
constexpr std::string_view True = "true";
// Sprites are made anew each frame, not spawned to live on.
constexpr std::string_view SpriteSlots = "Sprites[";

using Frame = std::map<std::string, std::string, std::less<>>;
using Frames = std::map<int, Frame>;

Frames FramesOf(const Record& record)
{
    Frames frames;
    for (const auto& [path, value] : record)
    {
        if (!path.starts_with(FramePrefix))
            continue;
        const size_t colon = path.find(": ", FramePrefix.size());
        if (colon == std::string::npos)
            continue;
        const int frame = std::atoi(path.c_str() + FramePrefix.size());
        frames[frame][path.substr(colon + 2)] = value;
    }
    return frames;
}

std::string Field(const Frames& frames, int frame, std::string_view name)
{
    const auto at = frames.find(frame);
    if (at == frames.end())
        return {};
    const auto field = at->second.find(name);
    return field == at->second.end() ? std::string{} : field->second;
}

// The last frame the subject is alive in.
int LastLiveFrame(const Frames& frames, const std::string& live)
{
    int last = 0;
    for (const auto& [frame, fields] : frames)
    {
        const auto field = fields.find(live);
        if (field != fields.end() && field->second == True)
            last = frame;
    }
    return last;
}

bool Number(const std::string& text, double& number)
{
    if (text.empty())
        return false;
    char* end = nullptr;
    number = std::strtod(text.c_str(), &end);
    return end == text.c_str() + text.size();
}

bool SameMove(double reference, double half)
{
    return std::abs(reference - half) <=
           FieldAbsoluteStep + FieldRelativeStep * (std::max)(std::abs(reference), std::abs(half));
}

bool InSpawnPool(std::string_view name, const Subject& subject)
{
    return std::ranges::any_of(subject.spawnPools, [name](std::string_view pool) { return name.starts_with(pool); });
}

// What the call makes besides the subject and the frame's sprites: live slots summed over the record's frames. In the
// spawn pools (`spawns`) that counts the objects made, each live in the one frame it appears; elsewhere it counts how
// long the objects live in all, in frames of the record's rate. A slot freed and taken again within one frame stays
// alive in the record, so counting new slots would miss a spawn each frame; the time alive does not.
int ChildFrames(const Frames& frames, const Subject& subject, bool spawns)
{
    int alive = 0;
    for (const auto& [frame, fields] : frames)
    {
        for (const auto& [name, value] : fields)
        {
            if (value == True && name.ends_with(LiveField) && !name.starts_with(subject.slot) &&
                !name.starts_with(SpriteSlots) && InSpawnPool(name, subject) == spawns)
                ++alive;
        }
    }
    return alive;
}

// What the two seeds gave at one rate.
struct Spread
{
    int least;
    int most;
};

Spread SpreadOf(int first, int second)
{
    return {(std::min)(first, second), (std::max)(first, second)};
}

// Whether both seeds at 50 FPS lie apart from both at 25 FPS, on the same side, by more than `slack`.
bool ApartByCount(Spread reference, Spread half, int slack)
{
    return half.least > reference.most + slack || half.most < reference.least - slack;
}

// Whether both seeds at 50 FPS keep more than ChildRatio times as much alive as both at 25 FPS, or less than its
// inverse.
bool ChildrenApart(Spread reference, Spread half)
{
    if ((std::max)(reference.most, half.most) < ChildFloor)
        return false;
    return half.least > reference.most * ChildRatio || half.most * ChildRatio < reference.least;
}

// The subject's fields that differ between two records of one rate somewhere in their first `frames` frames.
void AddRandomFields(const Frames& first, const Frames& second, const std::string& fieldPrefix, int frames,
                     std::set<std::string, std::less<>>& random)
{
    for (int frame = 1; frame <= frames; ++frame)
    {
        const auto fields = first.find(frame);
        if (fields == first.end())
            continue;
        for (const auto& [name, value] : fields->second)
        {
            if (!name.starts_with(fieldPrefix))
                continue;
            double firstValue = 0.0;
            double secondValue = 0.0;
            const std::string other = Field(second, frame, name);
            if (Number(value, firstValue) && Number(other, secondValue) ? !SameMove(firstValue, secondValue)
                                                                        : value != other)
                random.insert(name);
        }
    }
}

int HalfToReference(int halfFrames)
{
    return (halfFrames + HalfFramesPerReferenceFrame - 1) / HalfFramesPerReferenceFrame;
}
} // namespace

std::string Compare(const Records& records, Subject subject)
{
    const Frames referenceFrames = FramesOf(records.reference);
    const Frames otherSeedFrames = FramesOf(records.otherSeed);
    const Frames halfFrames = FramesOf(records.half);
    const Frames halfOtherSeedFrames = FramesOf(records.halfOtherSeed);
    const std::string slot(subject.slot);
    const std::string fieldPrefix = slot + ".";
    const std::string live = slot + std::string(LiveField);

    std::vector<std::string> differences;

    const int referenceLife = LastLiveFrame(referenceFrames, live);
    const int otherSeedLife = LastLiveFrame(otherSeedFrames, live);
    const int halfFramesLive = LastLiveFrame(halfFrames, live);
    const int halfOtherSeedFramesLive = LastLiveFrame(halfOtherSeedFrames, live);
    const int halfLife = HalfToReference(halfFramesLive);

    std::set<std::string, std::less<>> random;
    AddRandomFields(referenceFrames, otherSeedFrames, fieldPrefix, (std::min)(referenceLife, otherSeedLife), random);
    AddRandomFields(halfFrames, halfOtherSeedFrames, fieldPrefix, (std::min)(halfFramesLive, halfOtherSeedFramesLive),
                    random);

    for (int frame = 1; frame <= (std::min)(referenceLife, halfLife); ++frame)
    {
        const auto fields = referenceFrames.find(frame);
        if (fields == referenceFrames.end())
            continue;
        std::string diverged;
        for (const auto& [name, value] : fields->second)
        {
            if (!name.starts_with(fieldPrefix) || name == live || random.contains(name))
                continue;
            double referenceValue = 0.0;
            double halfValue = 0.0;
            if (!Number(value, referenceValue) ||
                !Number(Field(halfFrames, frame * HalfFramesPerReferenceFrame, name), halfValue))
                continue;
            if (!SameMove(referenceValue, halfValue))
            {
                diverged = name.substr(fieldPrefix.size()) + " at " + std::to_string(frame);
                break;
            }
        }
        if (!diverged.empty())
        {
            differences.push_back(diverged);
            break;
        }
    }

    if (ApartByCount(SpreadOf(referenceLife, otherSeedLife),
                     SpreadOf(halfLife, HalfToReference(halfOtherSeedFramesLive)), LifeToleranceFrames))
        differences.push_back("lives " + std::to_string(referenceLife) + " vs " + std::to_string(halfLife));

    // Spawns count objects, so both rates count the same game time as they are; time alive is in frames of each rate.
    constexpr bool Spawns = true;
    const int referenceSpawns = ChildFrames(referenceFrames, subject, Spawns);
    const int halfSpawns = ChildFrames(halfFrames, subject, Spawns);
    if (ChildrenApart(SpreadOf(referenceSpawns, ChildFrames(otherSeedFrames, subject, Spawns)),
                      SpreadOf(halfSpawns, ChildFrames(halfOtherSeedFrames, subject, Spawns))))
        differences.push_back("spawns " + std::to_string(referenceSpawns) + " vs " + std::to_string(halfSpawns));

    const int referenceChildren = ChildFrames(referenceFrames, subject, !Spawns);
    const int halfChildren = HalfToReference(ChildFrames(halfFrames, subject, !Spawns));
    if (ChildrenApart(SpreadOf(referenceChildren, ChildFrames(otherSeedFrames, subject, !Spawns)),
                      SpreadOf(halfChildren, HalfToReference(ChildFrames(halfOtherSeedFrames, subject, !Spawns)))))
        differences.push_back("children " + std::to_string(referenceChildren) + " vs " + std::to_string(halfChildren));

    std::string joined;
    for (const std::string& difference : differences)
        joined += (joined.empty() ? "" : "; ") + difference;
    return joined;
}

std::string CallOf(std::string_view description)
{
    constexpr std::string_view Factor = " frameFactor ";
    std::string call(description);
    const size_t at = call.find(Factor);
    if (at == std::string::npos)
        return call;
    const size_t end = call.find(' ', at + Factor.size());
    call.erase(at, (end == std::string::npos ? call.size() : end) - at);
    return call;
}

Findings Read(const std::filesystem::path& file)
{
    Findings findings;
    std::ifstream in(file, std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t tab = line.find('\t');
        if (line.empty() || line.front() == '#' || tab == std::string::npos)
            continue;
        findings[line.substr(0, tab)] = line.substr(tab + 1);
    }
    return findings;
}

void Write(const std::filesystem::path& file, std::string_view header, const Findings& findings)
{
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << header;
    for (const auto& [call, differences] : findings)
        out << call << '\t' << differences << '\n';
}
} // namespace FrameRateComparison
