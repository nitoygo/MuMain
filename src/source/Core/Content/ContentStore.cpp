#include "Core/Content/ContentStore.h"

#include "Core/Content/ContentAudit.h"

#ifndef _WIN32
#include "Core/Platform/PathResolve.h"
#endif

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_storage.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <unordered_map>
#include <utility>

namespace Content
{
namespace
{
// A folder's names by their lower case, each to its stored spelling.
using Listing = std::unordered_map<std::string, std::string>;

struct State
{
    SDL_Storage* storage = nullptr;
    // Read before the content's own files, the first one first.
    std::vector<Mount> mounts = DefaultMounts();
    std::shared_mutex mutex;
    // By the folder's stored spelling ("" for the root).
    std::unordered_map<std::string, Listing> listings;
    // Counts Refresh and Close calls, so a listing taken before one isn't kept after it.
    std::uint64_t generation = 0;
};

State& GetState()
{
    static State state;
    return state;
}

// shortcut: never closed, it lives until exit; only tests and tools read content without opening any.
SDL_Storage* WorkingDirectory()
{
    // "./", not "": SDL lists an empty path's root as the drives on Windows.
    static SDL_Storage* const storage = SDL_OpenTitleStorage("./", 0);
    return storage;
}

SDL_Storage* CurrentStorage(const State& state)
{
    return state.storage ? state.storage : WorkingDirectory();
}

std::optional<Path> AsContent(const std::filesystem::path& path)
{
    if (!path.is_relative())
    {
        return std::nullopt;
    }
    return Path::From(reinterpret_cast<const char*>(path.generic_u8string().c_str()));
}

// A path on disk as the file system spells it: on POSIX, '\' becomes '/' and each part takes the case it has on
// disk, as the game's file shims did.
std::filesystem::path OnDisk(const std::filesystem::path& path)
{
#ifdef _WIN32
    return path;
#else
    const std::string resolved = MuResolvePath(reinterpret_cast<const char*>(path.u8string().c_str()));
    return std::filesystem::path(reinterpret_cast<const char8_t*>(resolved.c_str()));
#endif
}

// ASCII only, whatever the C locale: names are UTF-8, and their other bytes stay as they are.
std::string Lower(std::string_view text)
{
    std::string lower(text);
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; });
    return lower;
}

std::string Join(std::string_view folder, std::string_view name)
{
    if (folder.empty())
    {
        return std::string(name);
    }
    if (name.empty())
    {
        return std::string(folder);
    }
    return std::string(folder) + "/" + std::string(name);
}

std::vector<std::string> EnumerateNames(SDL_Storage* storage, const std::string& folder)
{
    std::vector<std::string> names;
    SDL_EnumerateStorageDirectory(
        storage, folder.c_str(),
        [](void* userdata, const char*, const char* name) -> SDL_EnumerationResult
        {
            static_cast<std::vector<std::string>*>(userdata)->emplace_back(name);
            return SDL_ENUM_CONTINUE;
        },
        &names);
    std::sort(names.begin(), names.end());
    return names;
}

Listing MakeListing(SDL_Storage* storage, const std::string& folder)
{
    Listing listing;
    for (std::string& stored : EnumerateNames(storage, folder))
    {
        // Sorted, so the first spelling wins on every platform.
        const auto [existing, added] = listing.try_emplace(Lower(stored), stored);
        if (!added)
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Content: %s and %s differ only in case; reading %s",
                        Join(folder, existing->second).c_str(), Join(folder, stored).c_str(),
                        Join(folder, existing->second).c_str());
        }
    }
    return listing;
}

std::optional<std::string> Lookup(const Listing& listing, const std::string& key)
{
    const auto found = listing.find(key);
    return found == listing.end() ? std::nullopt : std::optional<std::string>(found->second);
}

// The stored spelling of `name` in `folder` (stored spelling), ignoring case. An opened storage's folders are listed
// once; the working directory's every time, since a test may have moved it.
std::optional<std::string> FindStored(State& state, const std::string& folder, std::string_view name)
{
    const std::string key = Lower(name);
    if (state.storage == nullptr)
    {
        return Lookup(MakeListing(WorkingDirectory(), folder), key);
    }

    std::uint64_t generation = 0;
    {
        std::shared_lock lock(state.mutex);
        if (const auto listing = state.listings.find(folder); listing != state.listings.end())
        {
            return Lookup(listing->second, key);
        }
        generation = state.generation;
    }

    Listing listing = MakeListing(state.storage, folder);
    std::optional<std::string> stored = Lookup(listing, key);
    std::unique_lock lock(state.mutex);
    if (state.generation == generation)
    {
        state.listings.try_emplace(folder, std::move(listing));
    }
    return stored;
}

// The stored spelling of a path of the storage: as written when that exists, else found folder by folder ignoring
// case. Mounts play no part.
std::optional<std::string> Resolve(State& state, std::string_view logical, SDL_PathInfo& info)
{
    const std::string written(logical);
    SDL_Storage* const storage = CurrentStorage(state);
    if (storage == nullptr)
    {
        return std::nullopt;
    }
    if (SDL_GetStoragePathInfo(storage, written.c_str(), &info))
    {
        return written;
    }

    std::string resolved;
    std::size_t start = 0;
    while (start < logical.size())
    {
        std::size_t end = logical.find('/', start);
        if (end == std::string_view::npos)
        {
            end = logical.size();
        }
        const std::optional<std::string> stored = FindStored(state, resolved, logical.substr(start, end - start));
        if (!stored)
        {
            return std::nullopt;
        }
        resolved = Join(resolved, *stored);
        start = end + 1;
    }
    if (!SDL_GetStoragePathInfo(storage, resolved.c_str(), &info))
    {
        return std::nullopt;
    }
    return resolved;
}

// Where `logical` lies in a mount's folder: the folder joined with what follows the mount point; nothing when the
// path is outside the mount point.
std::optional<std::string> InMount(const Mount& mount, std::string_view logical)
{
    const std::string_view at = mount.at;
    if (at.empty())
    {
        return Join(mount.folder, logical);
    }
    if (logical.size() < at.size() || Lower(logical.substr(0, at.size())) != Lower(at))
    {
        return std::nullopt;
    }
    if (logical.size() == at.size())
    {
        return mount.folder;
    }
    if (logical[at.size()] != '/')
    {
        return std::nullopt;
    }
    return Join(mount.folder, logical.substr(at.size() + 1));
}

// The places a logical path is read from, the first that has it winning: each mount's copy, then the path itself.
std::vector<std::string> Candidates(const State& state, std::string_view logical)
{
    std::vector<std::string> candidates;
    for (const Mount& mount : state.mounts)
    {
        if (std::optional<std::string> inMount = InMount(mount, logical))
        {
            candidates.push_back(std::move(*inMount));
        }
    }
    candidates.emplace_back(logical);
    return candidates;
}

// The stored path that `logical` reads: in the first mount that has it, else in the content itself.
std::optional<std::string> Locate(State& state, std::string_view logical, SDL_PathInfo& info)
{
    for (const std::string& candidate : Candidates(state, logical))
    {
        if (std::optional<std::string> stored = Resolve(state, candidate, info))
        {
            return stored;
        }
    }
    return std::nullopt;
}
} // namespace

std::vector<Mount> DefaultMounts()
{
    return {{"Override", ""}};
}

void Open(SDL_Storage* storage)
{
    Close();
    GetState().storage = storage;
}

void Close()
{
    State& state = GetState();
    if (state.storage != nullptr)
    {
        SDL_CloseStorage(state.storage);
        state.storage = nullptr;
    }
    state.listings.clear();
    ++state.generation;
}

void SetMounts(std::vector<Mount> mounts)
{
    std::vector<Mount> normalized;
    for (const Mount& mount : mounts)
    {
        const std::optional<Path> folder = Path::From(mount.folder);
        const std::optional<Path> at = mount.at.empty() ? std::optional<Path>() : Path::From(mount.at);
        if (!folder || (!mount.at.empty() && !at))
        {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Content: mount %s at '%s' is not a content folder; left out",
                        mount.folder.c_str(), mount.at.c_str());
            continue;
        }
        normalized.push_back({folder->str(), at ? at->str() : std::string()});
    }
    GetState().mounts = std::move(normalized);
}

const std::vector<Mount>& Mounts()
{
    return GetState().mounts;
}

std::vector<Mount> MountsFromText(std::string_view text, std::vector<std::string>* rejected)
{
    const auto trim = [](std::string_view part)
    {
        const std::size_t first = part.find_first_not_of(" \t");
        if (first == std::string_view::npos)
        {
            return std::string_view();
        }
        return part.substr(first, part.find_last_not_of(" \t") - first + 1);
    };

    std::vector<Mount> mounts;
    std::size_t start = 0;
    while (start <= text.size())
    {
        const std::size_t end = std::min(text.find(',', start), text.size());
        const std::string_view entry = trim(text.substr(start, end - start));
        start = end + 1;
        if (entry.empty())
        {
            continue;
        }
        const std::size_t separator = entry.find('@');
        const std::string_view folderText = trim(entry.substr(0, separator));
        const std::string_view atText =
            separator == std::string_view::npos ? std::string_view() : trim(entry.substr(separator + 1));
        const std::optional<Path> folder = Path::From(folderText);
        const std::optional<Path> at = atText.empty() ? std::optional<Path>() : Path::From(atText);
        const bool atValid = separator == std::string_view::npos || (!atText.empty() && at);
        if (!folder || !atValid)
        {
            if (rejected != nullptr)
            {
                rejected->emplace_back(entry);
            }
            continue;
        }
        mounts.push_back({folder->str(), at ? at->str() : std::string()});
    }
    return mounts;
}

namespace
{
// The bytes of `stored`, the storage's own path that `asked` named; nothing with "<asked>: <reason>" in `error`.
std::optional<std::string> ReadStoredPath(State& state, const std::string& asked,
                                          const std::optional<std::string>& stored, const SDL_PathInfo& info,
                                          std::string* error)
{
    const char* reason = nullptr;
    if (!stored)
    {
        reason = "not found";
    }
    else if (info.type != SDL_PATHTYPE_FILE)
    {
        reason = "not a file";
    }
    else
    {
        std::string bytes(static_cast<std::size_t>(info.size), '\0');
        if (bytes.empty() || SDL_ReadStorageFile(CurrentStorage(state), stored->c_str(), bytes.data(), info.size))
        {
            // A file read, not one looked for under a name it does not have: the lists name files that exist, by
            // the path they are stored at, a mount's folder included.
            Audit::NoteRead(*stored);
            return bytes;
        }
        reason = SDL_GetError();
    }
    if (error != nullptr)
    {
        *error = asked + ": " + reason;
    }
    return std::nullopt;
}
} // namespace

std::optional<std::string> ReadAll(const Path& path, std::string* error)
{
    State& state = GetState();
    SDL_PathInfo info{};
    const std::optional<std::string> stored = Locate(state, path.str(), info);
    return ReadStoredPath(state, path.str(), stored, info, error);
}

std::optional<std::string> ReadStored(const Path& path, std::string* error)
{
    State& state = GetState();
    SDL_PathInfo info{};
    const std::optional<std::string> stored = Resolve(state, path.str(), info);
    return ReadStoredPath(state, path.str(), stored, info, error);
}

bool Exists(const Path& path)
{
    SDL_PathInfo info{};
    return Locate(GetState(), path.str(), info) && info.type == SDL_PATHTYPE_FILE;
}

std::vector<Path> Stack(const Path& path)
{
    std::vector<Path> stack;
    for (Layer& layer : Layers(path))
    {
        if (layer.stored)
        {
            stack.push_back(std::move(*layer.stored));
        }
    }
    return stack;
}

std::vector<Layer> Layers(const Path& path)
{
    State& state = GetState();
    std::vector<Layer> layers;
    const auto add = [&](std::string folder, std::string_view candidate)
    {
        std::optional<Path> place = Path::From(candidate);
        if (!place)
        {
            return;
        }
        SDL_PathInfo info{};
        const std::optional<std::string> stored = Resolve(state, candidate, info);
        std::optional<Path> found;
        if (stored && info.type == SDL_PATHTYPE_FILE)
        {
            found = Path::From(*stored);
        }
        layers.push_back({std::move(folder), std::move(*place), std::move(found)});
    };
    for (const Mount& mount : state.mounts)
    {
        if (const std::optional<std::string> inMount = InMount(mount, path.str()))
        {
            add(mount.folder, *inMount);
        }
    }
    add("", path.str());
    return layers;
}

std::vector<Entry> List(std::string_view folder)
{
    State& state = GetState();
    std::string logical;
    if (!folder.empty())
    {
        const std::optional<Path> path = Path::From(folder);
        if (!path)
        {
            return {};
        }
        logical = path->str();
    }

    // Each place's entries, those a place before it already named (in any case) left out.
    SDL_Storage* const storage = CurrentStorage(state);
    std::vector<Entry> entries;
    std::set<std::string, std::less<>> named;
    bool found = false;
    for (const std::string& candidate : Candidates(state, logical))
    {
        std::string stored;
        if (!candidate.empty())
        {
            SDL_PathInfo info{};
            const std::optional<std::string> resolved = Resolve(state, candidate, info);
            if (!resolved || info.type != SDL_PATHTYPE_DIRECTORY)
            {
                continue;
            }
            stored = *resolved;
        }
        found = true;
        std::set<std::string, std::less<>> namedHere;
        for (std::string& name : EnumerateNames(storage, stored))
        {
            std::string key = Lower(name);
            if (named.contains(key))
            {
                continue;
            }
            SDL_PathInfo info{};
            const bool folderEntry = SDL_GetStoragePathInfo(storage, Join(stored, name).c_str(), &info) &&
                                     info.type == SDL_PATHTYPE_DIRECTORY;
            entries.push_back({std::move(name), folderEntry});
            namedHere.insert(std::move(key));
        }
        named.merge(namedHere);
    }
    if (!found)
    {
        return {};
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    return entries;
}

std::optional<std::string> ReadFile(const std::filesystem::path& requested, std::string* error)
{
    if (const std::optional<Path> content = AsContent(requested))
    {
        return ReadAll(*content, error);
    }
    const std::filesystem::path path = OnDisk(requested);
    // Only a regular file: on Linux a folder opens, and reading it throws.
    std::error_code fileError;
    std::optional<std::string> bytes;
    if (std::filesystem::is_regular_file(path, fileError))
    {
        if (std::ifstream file(path, std::ios::binary); file)
        {
            bytes.emplace(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }
    }
    if (!bytes && error != nullptr)
    {
        *error = reinterpret_cast<const char*>(requested.u8string().c_str()) + std::string(": cannot be read");
    }
    return bytes;
}

void StreamCloser::operator()(SDL_IOStream* stream) const noexcept
{
    SDL_CloseIO(stream);
}

Stream OpenIO(const std::filesystem::path& path, std::string* error)
{
    const std::optional<std::string> bytes = ReadFile(path, error);
    if (!bytes)
    {
        return nullptr;
    }
    // SDL frees the copy when the stream closes; an empty file still gets a buffer of its own.
    void* const memory = SDL_malloc(bytes->empty() ? 1 : bytes->size());
    if (memory == nullptr)
    {
        return nullptr;
    }
    SDL_memcpy(memory, bytes->data(), bytes->size());
    SDL_IOStream* const stream = SDL_IOFromConstMem(memory, bytes->size());
    if (stream == nullptr)
    {
        SDL_free(memory);
        return nullptr;
    }
    SDL_SetPointerProperty(SDL_GetIOProperties(stream), SDL_PROP_IOSTREAM_MEMORY_FREE_FUNC_POINTER,
                           reinterpret_cast<void*>(&SDL_free));
    return Stream(stream);
}

Found Probe(const std::filesystem::path& requested)
{
    if (const std::optional<Path> content = AsContent(requested))
    {
        SDL_PathInfo info{};
        if (!Locate(GetState(), content->str(), info))
        {
            return Found::Nothing;
        }
        if (info.type == SDL_PATHTYPE_DIRECTORY)
        {
            return Found::Folder;
        }
        return info.type == SDL_PATHTYPE_FILE ? Found::File : Found::Nothing;
    }
    const std::filesystem::path path = OnDisk(requested);
    std::error_code error;
    if (!std::filesystem::exists(path, error))
    {
        return error ? Found::Unknown : Found::Nothing;
    }
    if (std::filesystem::is_directory(path, error))
    {
        return Found::Folder;
    }
    return std::filesystem::is_regular_file(path, error) ? Found::File : Found::Unknown;
}

std::vector<Entry> ListFolder(const std::filesystem::path& requested)
{
    if (const std::optional<Path> content = AsContent(requested))
    {
        return List(content->str());
    }
    const std::filesystem::path folder = OnDisk(requested);
    std::vector<Entry> entries;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error))
    {
        std::error_code typeError;
        entries.push_back(
            {reinterpret_cast<const char*>(entry.path().filename().u8string().c_str()), entry.is_directory(typeError)});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    return entries;
}

namespace
{
PackSource& Packs()
{
    static PackSource source;
    return source;
}

// The packs that reached Ready from the current source.
std::set<std::string, std::less<>>& Delivered()
{
    static std::set<std::string, std::less<>> packs;
    return packs;
}
} // namespace

void SetPackSource(PackSource source)
{
    Packs() = std::move(source);
    Delivered().clear();
}

PackStatus RequestPack(std::string_view pack)
{
    if (!Packs())
    {
        return {};
    }
    PackStatus status = Packs()(pack);
    // A pack that arrives, later or during this very ask, brings files the folder listings don't hold yet.
    if (status.state == PackStatus::State::Ready && Delivered().emplace(pack).second)
    {
        Refresh();
    }
    return status;
}

void Refresh()
{
    State& state = GetState();
    std::unique_lock lock(state.mutex);
    state.listings.clear();
    ++state.generation;
}
} // namespace Content
