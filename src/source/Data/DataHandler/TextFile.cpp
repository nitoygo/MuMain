#include "stdafx.h"

#include "TextFile.h"

#include "Core/Content/ContentStore.h"
#include "Data/DataHandler/ContentSave.h"
#include "Data/DataHandler/TableFile.h"

#include <SDL3/SDL_log.h>

#include <cstddef>
#include <fstream>
#include <iterator>
#include <string_view>
#include <vector>

namespace Data
{
namespace
{
constexpr std::string_view Utf8ByteOrderMark = "\xEF\xBB\xBF";
constexpr const char* TemporaryExtension = ".tmp";

// The file's bytes as they are; nullopt when it cannot be opened or is not a
// regular file (a folder).
std::optional<std::string> ReadFileBytes(const std::filesystem::path& path)
{
    // Only a regular file: on Linux a folder opens, and reading it throws.
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
    {
        return std::nullopt;
    }
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return std::nullopt;
    }
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

bool WriteDiskFile(const std::filesystem::path& path, std::string_view text, std::string& error)
{
    return WriteTemporaryFile(path, text, error) && ReplaceWithTemporaryFile(path, error);
}

// Gives the file the content it had: `bytes`, or none for a file that was not
// there. False when it could not.
bool PutBack(const std::filesystem::path& path, const std::optional<std::string>& bytes)
{
    if (!bytes)
    {
        std::error_code error;
        std::filesystem::remove(path, error);
        Content::Refresh();
        return !error;
    }
    std::string error;
    return WriteDiskFile(path, *bytes, error);
}

// The file goes; false, with the reason in `error`, when it could not.
bool RemoveFile(const std::filesystem::path& path, std::string& error)
{
    Content::RefreshAfterWrite refresh;
    std::error_code fileError;
    std::filesystem::remove(path, fileError);
    if (fileError)
    {
        error = "could not be removed: " + fileError.message();
        return false;
    }
    return true;
}

// Each file's save (ContentSave.h); false with the file and the reason when one can't be saved.
bool PlanSaves(std::span<const TextFileToWrite> files, std::vector<ContentSave>& saves, std::filesystem::path& failed,
               std::string& error)
{
    for (const TextFileToWrite& file : files)
    {
        std::optional<ContentSave> save = PlanContentSave(file.path, std::string(file.text), nullptr, error);
        if (!save)
        {
            failed = file.path;
            return false;
        }
        saves.push_back(std::move(*save));
    }
    return true;
}
} // namespace

std::optional<std::string> ReadTextFile(const std::filesystem::path& path)
{
    if (path.is_relative() && path.extension() == ".json")
    {
        const std::u8string name = path.generic_u8string();
        if (const std::optional<TableLayout> layout =
                TableLayoutOf(std::string_view(reinterpret_cast<const char*>(name.data()), name.size())))
        {
            std::vector<std::string> problems;
            std::optional<std::string> table = ReadTableFile(path, *layout, problems);
            for (const std::string& problem : problems)
            {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Table: %s", problem.c_str());
            }
            return table;
        }
    }
    std::optional<std::string> text = Content::ReadFile(path);
    if (text && text->starts_with(Utf8ByteOrderMark))
    {
        text->erase(0, Utf8ByteOrderMark.size());
    }
    return text;
}

std::filesystem::path GetTemporaryPath(const std::filesystem::path& path)
{
    std::filesystem::path temporaryPath = path;
    temporaryPath += TemporaryExtension;
    return temporaryPath;
}

bool WriteTemporaryFile(const std::filesystem::path& path, std::string_view text, std::string& error)
{
    const std::filesystem::path temporaryPath = GetTemporaryPath(path);
    std::error_code fileError;
    std::filesystem::create_directories(path.parent_path(), fileError);
    std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
    stream << text;
    // Closing flushes; checking only afterwards also catches a failing final
    // write (e.g. a full disk) before the old file is replaced.
    stream.close();
    if (!stream)
    {
        error = "could not be written";
        std::filesystem::remove(temporaryPath, fileError);
        return false;
    }
    return true;
}

bool ReplaceWithTemporaryFile(const std::filesystem::path& path, std::string& error)
{
    const std::filesystem::path temporaryPath = GetTemporaryPath(path);
    std::error_code fileError;
    std::filesystem::rename(temporaryPath, path, fileError);
    if (fileError)
    {
        error = "could not be replaced: " + fileError.message();
        std::filesystem::remove(temporaryPath, fileError);
        return false;
    }
    // A new file is found by content lookups in any case only once they list its folder again.
    Content::Refresh();
    return true;
}

bool WriteTextFile(const std::filesystem::path& path, std::string_view text, std::string& error)
{
    const std::optional<ContentSave> save = PlanContentSave(path, std::string(text), nullptr, error);
    if (!save)
    {
        return false;
    }
    if (!save->text)
    {
        return !save->current || RemoveFile(save->file, error);
    }
    return WriteDiskFile(save->file, *save->text, error);
}

bool WriteTextFiles(std::span<const TextFileToWrite> files, std::filesystem::path& failed, std::string& error)
{
    std::vector<ContentSave> saves;
    if (!PlanSaves(files, saves, failed, error))
    {
        return false;
    }

    std::error_code ignored;
    std::vector<std::optional<std::string>> before;
    before.reserve(saves.size());
    for (const ContentSave& save : saves)
    {
        before.push_back(ReadFileBytes(save.file));
    }

    for (std::size_t index = 0; index < saves.size(); ++index)
    {
        if (!saves[index].text || WriteTemporaryFile(saves[index].file, *saves[index].text, error))
        {
            continue;
        }
        failed = GetTemporaryPath(saves[index].file);
        for (std::size_t written = 0; written < index; ++written)
        {
            std::filesystem::remove(GetTemporaryPath(saves[written].file), ignored);
        }
        return false;
    }

    for (std::size_t index = 0; index < saves.size(); ++index)
    {
        const ContentSave& save = saves[index];
        if (save.text ? ReplaceWithTemporaryFile(save.file, error) : (!before[index] || RemoveFile(save.file, error)))
        {
            continue;
        }
        failed = save.file;
        for (std::size_t later = index + 1; later < saves.size(); ++later)
        {
            std::filesystem::remove(GetTemporaryPath(saves[later].file), ignored);
        }
        for (std::size_t replaced = 0; replaced < index; ++replaced)
        {
            if (!PutBack(saves[replaced].file, before[replaced]))
            {
                error += "; " + saves[replaced].file.generic_string() + " could not be put back";
            }
        }
        return false;
    }
    return true;
}
} // namespace Data
