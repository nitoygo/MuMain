#include "stdafx.h"

#include "Core/Utilities/FileStamp.h"

#include <algorithm>
#include <system_error>

namespace Core::Files
{
namespace
{
void Stamp(const std::filesystem::path& file, FileStamp& stamp)
{
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    if (error)
        return;
    const auto written = std::filesystem::last_write_time(file, error);
    if (error)
        return;
    // The clock's own ticks, compared only for equality; libc++ counts them in a 128-bit integer.
    stamp.files.push_back({file.generic_string(), size, static_cast<std::int64_t>(written.time_since_epoch().count())});
}
} // namespace

FileStamp StampFiles(std::span<const std::filesystem::path> roots)
{
    FileStamp stamp;
    for (const std::filesystem::path& root : roots)
    {
        std::error_code error;
        if (std::filesystem::is_regular_file(root, error))
        {
            Stamp(root, stamp);
            continue;
        }
        if (!std::filesystem::is_directory(root, error))
            continue;
        for (auto it = std::filesystem::recursive_directory_iterator(root, error);
             !error && it != std::filesystem::recursive_directory_iterator(); it.increment(error))
        {
            if (it->is_regular_file(error))
                Stamp(it->path(), stamp);
        }
    }
    std::ranges::sort(stamp.files, {}, &StampedFile::path);
    return stamp;
}
} // namespace Core::Files
