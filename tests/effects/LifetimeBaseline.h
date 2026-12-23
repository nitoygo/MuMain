#pragma once

#include "EffectRecorder.h"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A lifetime baseline (ParticleLifetime.txt, EffectLifetime.txt): one line per recorded call, its description, a tab,
// then the digest of its whole record, marked " truncated" when the frame limit cut the recording off. It is written
// with MSVC on x64. The last bits of floats differ between platforms (their sinf, cosf and powf, and fused
// multiply-adds), so another platform has a file of its own (ParticleLifetime.linux.txt) with the lines whose digest
// differs there, read over the baseline. Every other line still has to match the baseline, and a line that differs
// and is not in the platform's file fails.
namespace LifetimeBaseline
{
// "linux" or "macos", or null where the baseline itself holds (MSVC on x64, or a platform without a file).
const char* PlatformName();

bool Truncated(const EffectRecorder::Record& record);

// A baseline line's value: the record's digest, marked when the frame limit cut the recording off.
std::string ValueOf(const EffectRecorder::Record& record);

using Lines = std::map<std::string, std::string>;

struct File
{
    std::filesystem::path baseline;
    // What the baseline file starts with.
    const char* header;

    // "ParticleLifetime", what a mismatch's line starts with.
    std::string Name() const;
    std::filesystem::path PlatformFile() const;
    Lines ReadBaseline() const;
    // The lines of this platform's file; none where the baseline holds.
    Lines ReadPlatformLines() const;
    // The baseline with this platform's lines over it.
    Lines ReadExpected() const;
    // On the baseline's platform the baseline; on another, the file of that platform with the lines that differ from
    // the baseline there.
    void Write(const std::vector<std::pair<std::string, std::string>>& lines) const;
};

// Checks each recording against the expected lines. On a mismatch it prints "<Name> baseline line: <description>\t
// <value>", which tests/effects/baseline/collect_lifetime_overrides.py takes out of a test log into the platform's
// file, and for the first mismatch the first lines of its record, to compare field by field with the record of the
// baseline's platform.
class Checker
{
public:
    explicit Checker(const File& file);
    void Check(const std::string& description, const EffectRecorder::Record& record);

private:
    std::string m_prefix;
    Lines m_expected;
    bool m_printedRecord = false;
};
} // namespace LifetimeBaseline
