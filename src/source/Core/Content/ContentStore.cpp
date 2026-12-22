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

// One storage content is read from, with its folders' listings: each storage spells its names its own way.
struct Layer
{
    SDL_Storage* storage = nullptr;
    // By the folder's stored spelling ("" for the root).
    std::unordered_map<std::string, Listing> listings;
};

struct State
{
    Layer base;
    // Read before the base, the first one first.
    std::vector<Layer> overrides;
    std::shared_mutex mutex;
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

SDL_Storage* StorageOf(const Layer& layer)
{
    return layer.storage ? layer.storage : WorkingDirectory();
}

// The layers in the order they are read: the overrides, then the base.
std::vector<Layer*> Layers(State& state)
{
    std::vector<Layer*> layers;
    layers.reserve(state.overrides.size() + 1);
    for (Layer& layer : state.overrides)
    {
        layers.push_back(&layer);
    }
    layers.push_back(&state.base);
    return layers;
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
    return folder.empty() ? std::string(name) : std::string(folder) + "/" + std::string(name);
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
std::optional<std::string> FindStored(State& state, Layer& layer, const std::string& folder, std::string_view name)
{
    const std::string key = Lower(name);
    if (layer.storage == nullptr)
    {
        return Lookup(MakeListing(WorkingDirectory(), folder), key);
    }

    std::uint64_t generation = 0;
    {
        std::shared_lock lock(state.mutex);
        if (const auto listing = layer.listings.find(folder); listing != layer.listings.end())
        {
            return Lookup(listing->second, key);
        }
        generation = state.generation;
    }

    Listing listing = MakeListing(layer.storage, folder);
    std::optional<std::string> stored = Lookup(listing, key);
    std::unique_lock lock(state.mutex);
    if (state.generation == generation)
    {
        layer.listings.try_emplace(folder, std::move(listing));
    }
    return stored;
}

// The stored spelling of a logical path in one layer: as written when that exists, else found folder by folder
// ignoring case.
std::optional<std::string> Resolve(State& state, Layer& layer, std::string_view logical, SDL_PathInfo& info)
{
    const std::string written(logical);
    SDL_Storage* const storage = StorageOf(layer);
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
        const std::optional<std::string> stored =
            FindStored(state, layer, resolved, logical.substr(start, end - start));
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

struct Located
{
    SDL_Storage* storage = nullptr;
    std::string stored;
};

// The first layer that has the path, and its spelling there.
std::optional<Located> Locate(State& state, std::string_view logical, SDL_PathInfo& info)
{
    for (Layer* layer : Layers(state))
    {
        if (std::optional<std::string> stored = Resolve(state, *layer, logical, info))
        {
            return Located{StorageOf(*layer), std::move(*stored)};
        }
    }
    return std::nullopt;
}
} // namespace

void Open(SDL_Storage* storage, std::vector<SDL_Storage*> overrides)
{
    Close();
    State& state = GetState();
    state.base.storage = storage;
    for (SDL_Storage* layer : overrides)
    {
        if (layer != nullptr)
        {
            state.overrides.push_back(Layer{layer, {}});
        }
    }
}

void Close()
{
    State& state = GetState();
    for (Layer& layer : state.overrides)
    {
        SDL_CloseStorage(layer.storage);
    }
    state.overrides.clear();
    if (state.base.storage != nullptr)
    {
        SDL_CloseStorage(state.base.storage);
        state.base.storage = nullptr;
    }
    state.base.listings.clear();
    ++state.generation;
}

std::optional<std::string> ReadAll(const Path& path, std::string* error)
{
    State& state = GetState();
    SDL_PathInfo info{};
    const std::optional<Located> located = Locate(state, path.str(), info);
    const char* reason = nullptr;
    if (!located)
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
        if (bytes.empty() || SDL_ReadStorageFile(located->storage, located->stored.c_str(), bytes.data(), info.size))
        {
            // A file read, not one looked for under a name it does not have: the lists name files that exist.
            Audit::NoteRead(path.str());
            return bytes;
        }
        reason = SDL_GetError();
    }
    if (error != nullptr)
    {
        *error = path.str() + ": " + reason;
    }
    return std::nullopt;
}

bool Exists(const Path& path)
{
    SDL_PathInfo info{};
    return Locate(GetState(), path.str(), info) && info.type == SDL_PATHTYPE_FILE;
}

std::vector<Entry> List(std::string_view folder)
{
    State& state = GetState();
    const std::optional<Path> logical = folder.empty() ? std::nullopt : Path::From(folder);
    if (!folder.empty() && !logical)
    {
        return {};
    }

    // Each layer's entries, those a layer before it already named (in any case) left out.
    std::vector<Entry> entries;
    std::set<std::string, std::less<>> named;
    for (Layer* layer : Layers(state))
    {
        std::string stored;
        if (logical)
        {
            SDL_PathInfo info{};
            const std::optional<std::string> resolved = Resolve(state, *layer, logical->str(), info);
            if (!resolved || info.type != SDL_PATHTYPE_DIRECTORY)
            {
                continue;
            }
            stored = *resolved;
        }
        SDL_Storage* const storage = StorageOf(*layer);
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
    for (Layer* layer : Layers(state))
    {
        layer->listings.clear();
    }
    ++state.generation;
}
} // namespace Content
