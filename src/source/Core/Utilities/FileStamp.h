#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

// What the files below some folders look like on disk (path, size, time written), so a tool can tell when one of
// them was added, removed or saved: the editor reloads the effect systems when their files change.
namespace Core::Files
{
struct StampedFile
{
    std::string path;
    std::uintmax_t size = 0;
    std::int64_t written = 0;

    bool operator==(const StampedFile&) const = default;
};

struct FileStamp
{
    // In path order.
    std::vector<StampedFile> files;

    bool operator==(const FileStamp&) const = default;
};

// The files of each root: a file itself, or every file below a folder. A root that does not exist adds nothing.
[[nodiscard]] FileStamp StampFiles(std::span<const std::filesystem::path> roots);
} // namespace Core::Files
