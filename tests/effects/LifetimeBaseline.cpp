#include "stdafx.h"

#include "LifetimeBaseline.h"

#include "doctest.h"

#include <fstream>

using EffectRecorder::Record;

namespace LifetimeBaseline
{
namespace
{
// How many lines of the first differing record a check prints.
constexpr size_t PrintedRecordLines = 400;

Lines ReadLines(const std::filesystem::path& file)
{
    Lines lines;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line))
    {
        const size_t tab = line.rfind('\t');
        if (line.empty() || line[0] == '#' || tab == std::string::npos)
        {
            continue;
        }
        lines[line.substr(0, tab)] = line.substr(tab + 1);
    }
    return lines;
}

// As tests/effects/baseline/collect_lifetime_overrides.py writes it.
std::string PlatformHeader(const std::string& name)
{
    return "# The lines of " + name + ".txt whose digest differs on this platform\n" +
           "# (the baseline is written with MSVC on x64): the last bits of floats differ\n" +
           "# between platforms. Filled by collect_lifetime_overrides.py from a test log.\n";
}
} // namespace

const char* PlatformName()
{
#if defined(_MSC_VER) && defined(_M_X64)
    return nullptr;
#elif defined(__APPLE__)
    return "macos";
#elif defined(__linux__)
    return "linux";
#else
    return nullptr;
#endif
}

bool Truncated(const Record& record)
{
    return EffectRecorder::Find(record, "truncated").has_value();
}

std::string ValueOf(const Record& record)
{
    return std::to_string(EffectRecorder::Digest(record)) + (Truncated(record) ? " truncated" : "");
}

std::string File::Name() const
{
    return baseline.stem().string();
}

std::filesystem::path File::PlatformFile() const
{
    std::filesystem::path file = baseline;
    return file.replace_extension(std::string(".") + PlatformName() + ".txt");
}

Lines File::ReadBaseline() const
{
    return ReadLines(baseline);
}

Lines File::ReadPlatformLines() const
{
    return PlatformName() == nullptr ? Lines{} : ReadLines(PlatformFile());
}

Lines File::ReadExpected() const
{
    Lines expected = ReadBaseline();
    for (auto& [description, value] : ReadPlatformLines())
        expected[description] = value;
    return expected;
}

void File::Write(const std::vector<std::pair<std::string, std::string>>& lines) const
{
    std::filesystem::create_directories(baseline.parent_path());
    const bool onBaselinePlatform = PlatformName() == nullptr;
    const Lines written = onBaselinePlatform ? Lines{} : ReadBaseline();
    const std::filesystem::path file = onBaselinePlatform ? baseline : PlatformFile();
    std::ofstream out(file, std::ios::binary);
    out << (onBaselinePlatform ? std::string(header) : PlatformHeader(Name()));
    for (const auto& [description, value] : lines)
    {
        const auto line = written.find(description);
        if (onBaselinePlatform || line == written.end() || line->second != value)
            out << description << '\t' << value << '\n';
    }
    MESSAGE("wrote " << file.string());
}

Checker::Checker(const File& file) : m_prefix(file.Name() + " baseline line: "), m_expected(file.ReadExpected()) {}

void Checker::Check(const std::string& description, const Record& record)
{
    INFO(description);
    const auto expected = m_expected.find(description);
    REQUIRE(expected != m_expected.end());
    const std::string value = ValueOf(record);
    CHECK(expected->second == value);
    if (expected->second == value)
        return;
    const std::string line = m_prefix + description + "\t" + value;
    MESSAGE(line);
    if (m_printedRecord)
        return;
    m_printedRecord = true;
    std::string lines;
    size_t count = 0;
    const std::string text = EffectRecorder::ToText(record);
    for (size_t start = 0; start < text.size() && count < PrintedRecordLines; ++count)
    {
        const size_t end = text.find('\n', start);
        lines += "record: " + text.substr(start, end - start + 1);
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    MESSAGE("the first " << count << " lines of the record of " << description << ":\n" << lines);
}
} // namespace LifetimeBaseline
