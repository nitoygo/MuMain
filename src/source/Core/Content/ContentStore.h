#pragma once

#include "Core/Content/ContentPath.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Storage;
struct SDL_IOStream;

// The game's content (Data/, fonts/, shaders/ ...) read by logical path from one read-only source: the client folder
// on desktop, the APK's assets on Android, whatever a port or a test plugs in. Lookups ignore case on every platform.
// Reads are safe from any thread; Open and Close are not, and run while nothing reads.
namespace Content
{
// Takes over `storage` (SDL_OpenTitleStorage, or SDL_OpenStorage with an interface of one's own) and closes the
// previous one. Without one, content is read relative to the working directory. The mounts stay as they are.
void Open(SDL_Storage* storage);
void Close();

// A folder of the content whose files are read in place of the content's own at `at`: with {"Override", ""},
// Override/Data/Player/player.glb is read for Data/Player/player.glb; with {"Data/TexturePacks/hd", "Data"},
// Data/TexturePacks/hd/World1/Tile.OZJ for Data/World1/Tile.OZJ. Both are content paths ("" for `at` is the
// whole content), matched in any case.
struct Mount
{
    std::string folder;
    std::string at;

    friend bool operator==(const Mount&, const Mount&) = default;
};

// Override, laid out like the content: a fork or a mod puts the files it changes there.
std::vector<Mount> DefaultMounts();

// The mounts read before the content's own files, the first one first; a file a mount lacks comes from the next.
// A folder lists the files of every mount once, the first one's spelling winning. A mount adds and replaces files,
// it can't take one away. They start as DefaultMounts(), and change, like Open, only while nothing reads.
void SetMounts(std::vector<Mount> mounts);
const std::vector<Mount>& Mounts();

// Mounts written as text, as a setting gives them: entries separated by ',', each "folder" (over the whole content)
// or "folder@at"; spaces around a part are dropped and empty entries skipped. An entry that is not a content folder
// is left out, its text added to `rejected`.
std::vector<Mount> MountsFromText(std::string_view text, std::vector<std::string>* rejected = nullptr);

// Where each place that has `path` stores it, the one read first first (a mount's copy, then the content's own),
// for a reader that falls back to the next copy when one does not load. Each is a content path.
std::vector<Path> Stack(const Path& path);

// One place `path` can be stored: a mount that covers it, or the content itself.
struct Layer
{
    // The mount's folder; empty for the content's own files.
    std::string folder;
    // Where the place holds `path`, as written.
    Path place;
    // The copy stored there, its name as stored; nullopt when the place has none.
    std::optional<Path> stored;
};
// Every place `path` can be stored, the one read first first, whether it holds a copy or not: for a writer that
// picks the place a save goes to (Stack gives the copies only).
std::vector<Layer> Layers(const Path& path);

// The file's bytes; nullopt when it is missing, a folder, or can't be read, with "<path>: <reason>" in `error`.
std::optional<std::string> ReadAll(const Path& path, std::string* error = nullptr);
// The file stored at `path` itself, no mount read in its place: for a copy Stack named.
std::optional<std::string> ReadStored(const Path& path, std::string* error = nullptr);

// True for a file (not a folder).
bool Exists(const Path& path);

struct Entry
{
    std::string name;
    bool folder = false;
};

// What a folder holds, its names as stored, sorted; empty for a missing folder. An empty `folder` is the root.
std::vector<Entry> List(std::string_view folder);

// For code that takes any path (tests and the editor pass absolute ones): a relative path is read as content; an
// absolute one, or one that leaves the content, is a file on disk.
std::optional<std::string> ReadFile(const std::filesystem::path& path, std::string* error = nullptr);

struct StreamCloser
{
    void operator()(SDL_IOStream* stream) const noexcept;
};
// A stream over a file's bytes, for code that reads piece by piece or a library that takes a stream; it owns the
// bytes and frees them when it closes.
using Stream = std::unique_ptr<SDL_IOStream, StreamCloser>;
// Null when the file can't be read, with "<path>: <reason>" in `error`.
Stream OpenIO(const std::filesystem::path& path, std::string* error = nullptr);

enum class Found
{
    Nothing,
    File,
    Folder,
    // A path on disk whose existence can't be checked (an unreadable folder, a name too long).
    Unknown,
};
Found Probe(const std::filesystem::path& path);
// The folder's entries, sorted by name; empty for a missing folder.
std::vector<Entry> ListFolder(const std::filesystem::path& folder);

// A pack of content a target may deliver after start-up, like a map's files (Data/Maps/Files/Map<n>.json is pack
// "map<n>"): a browser's download, an asset pack an app store installs later.
struct PackStatus
{
    enum class State
    {
        Ready,
        Pending,
        Failed,
    };
    State state = State::Ready;
    // How much of a pending pack has arrived, from 0 to 1.
    float progress = 1.0f;
    // Why a pack failed, for the log.
    std::string error;
};
// Asks the target for a pack: the first ask starts its delivery, later asks report on it. Called once a frame while
// it is pending; the first time a pack is ready, the folder listings are refreshed. A source that delivers a pack no
// one asked for calls Refresh itself. Thread: the main thread.
using PackSource = std::function<PackStatus(std::string_view pack)>;
// Without a source, as on desktop where every file is on disk, every pack is ready.
void SetPackSource(PackSource source);
PackStatus RequestPack(std::string_view pack);

// Forgets the folder listings it holds, after something wrote or removed content. Writes are rare (editor saves),
// so it drops them all rather than finding the folder under every spelling.
void Refresh();

// Refreshes when it goes out of scope: the first line of a function that writes into the content, so every way out
// of it, a failed write included, leaves the layer seeing what is on disk.
struct RefreshAfterWrite
{
    RefreshAfterWrite() = default;
    RefreshAfterWrite(const RefreshAfterWrite&) = delete;
    RefreshAfterWrite& operator=(const RefreshAfterWrite&) = delete;
    ~RefreshAfterWrite()
    {
        Refresh();
    }
};
} // namespace Content
