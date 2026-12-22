#include "doctest.h"

#include "ContentMemoryStorage.h"
#include "Core/Content/ContentStore.h"

#include <SDL3/SDL_log.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace
{
Content::Path P(const char* text)
{
    return *Content::Path::From(text);
}

// The content for one test case, closed again at its end.
class MemoryContent
{
public:
    explicit MemoryContent(ContentMemoryStorage::Files files)
    {
        Content::Open(ContentMemoryStorage::Open(std::make_shared<ContentMemoryStorage::Files>(std::move(files))));
    }
    ~MemoryContent()
    {
        Content::Close();
    }
};

struct LogCapture
{
    LogCapture()
    {
        SDL_GetLogOutputFunction(&previous, &previousUserdata);
        SDL_SetLogOutputFunction([](void* userdata, int, SDL_LogPriority, const char* message)
                                 { static_cast<LogCapture*>(userdata)->lines.emplace_back(message); }, this);
    }
    ~LogCapture()
    {
        SDL_SetLogOutputFunction(previous, previousUserdata);
    }

    SDL_LogOutputFunction previous = nullptr;
    void* previousUserdata = nullptr;
    std::vector<std::string> lines;
};
} // namespace

TEST_CASE("content reads a file in any case and with either separator [content]")
{
    MemoryContent content({{"Data/Sound/Hit.wav", "hit"}});

    CHECK(Content::ReadAll(P("Data/Sound/Hit.wav")) == "hit");
    CHECK(Content::ReadAll(P("data\\SOUND\\hit.WAV")) == "hit");
    CHECK(Content::Exists(P("DATA/sound/hit.wav")));
}

TEST_CASE("a missing file or a folder is not read, and says which path [content]")
{
    MemoryContent content({{"Data/Sound/Hit.wav", "hit"}});

    std::string error;
    CHECK_FALSE(Content::ReadAll(P("Data/Sound/Miss.wav"), &error));
    CHECK(error == "Data/Sound/Miss.wav: not found");
    CHECK_FALSE(Content::ReadAll(P("Data/Sound"), &error));
    CHECK(error == "Data/Sound: not a file");
    CHECK_FALSE(Content::Exists(P("Data/Sound")));
    CHECK_FALSE(Content::Exists(P("Nope/Hit.wav")));
}

TEST_CASE("an empty file reads as no bytes [content]")
{
    MemoryContent content({{"Data/Empty.txt", ""}});
    CHECK(Content::ReadAll(P("Data/Empty.txt")) == "");
}

TEST_CASE("a folder lists its files and folders by their stored names [content]")
{
    MemoryContent content({{"Data/Items/Items.json", "{}"},
                           {"Data/Items/Models/Group00.json", "{}"},
                           {"Data/Sound/Hit.wav", "hit"},
                           {"Readme.txt", "r"}});

    const std::vector<Content::Entry> items = Content::List("data/items");
    REQUIRE(items.size() == 2);
    CHECK(items[0].name == "Items.json");
    CHECK_FALSE(items[0].folder);
    CHECK(items[1].name == "Models");
    CHECK(items[1].folder);

    const std::vector<Content::Entry> root = Content::List("");
    REQUIRE(root.size() == 2);
    CHECK(root[0].name == "Data");
    CHECK(root[1].name == "Readme.txt");

    CHECK(Content::List("Data/Missing").empty());
    CHECK(Content::List("Readme.txt").empty());
}

TEST_CASE("two names that differ only in case read the first in sort order, with one warning [content]")
{
    MemoryContent content({{"Data/a/x.txt", "from a"}, {"Data/A/x.txt", "from A"}});
    LogCapture log;

    // 'A' sorts before 'a'.
    CHECK(Content::ReadAll(P("data/a/X.TXT")) == "from A");
    CHECK(Content::ReadAll(P("DATA/a/x.TXT")) == "from A");
    REQUIRE(log.lines.size() == 1);
    CHECK(log.lines[0].find("differ only in case") != std::string::npos);
}

TEST_CASE("after a refresh, a file added under another case is found [content]")
{
    auto files =
        std::make_shared<ContentMemoryStorage::Files>(ContentMemoryStorage::Files{{"Data/Items/Items.json", "{}"}});
    Content::Open(ContentMemoryStorage::Open(files));

    CHECK_FALSE(Content::Exists(P("data/items/new.json")));
    (*files)["Data/Items/New.json"] = "{}";
    CHECK_FALSE(Content::Exists(P("data/items/new.json")));
    Content::Refresh();
    CHECK(Content::Exists(P("data/items/new.json")));
    Content::Close();
}

TEST_CASE("a file of a pack that arrived is found in another case [content]")
{
    auto files =
        std::make_shared<ContentMemoryStorage::Files>(ContentMemoryStorage::Files{{"Data/Object1/Tree01.bmd", "x"}});
    Content::Open(ContentMemoryStorage::Open(files));
    auto state = Content::PackStatus::State::Pending;
    Content::SetPackSource([&state](std::string_view) { return Content::PackStatus{.state = state}; });

    CHECK_FALSE(Content::Exists(P("data/object1/bird.ozt")));
    CHECK(Content::RequestPack("map0").state == Content::PackStatus::State::Pending);
    (*files)["Data/Object1/bird.OZT"] = "x";
    state = Content::PackStatus::State::Ready;
    CHECK(Content::RequestPack("map0").state == Content::PackStatus::State::Ready);
    CHECK(Content::Exists(P("data/object1/bird.ozt")));

    Content::SetPackSource({});
    Content::Close();
}

TEST_CASE("a file of a pack delivered during the ask is found in another case [content]")
{
    auto files =
        std::make_shared<ContentMemoryStorage::Files>(ContentMemoryStorage::Files{{"Data/Object92/Tree01.bmd", "x"}});
    Content::Open(ContentMemoryStorage::Open(files));
    Content::SetPackSource(
        [files](std::string_view)
        {
            (*files)["Data/Object92/bird.OZT"] = "x";
            return Content::PackStatus{};
        });

    CHECK_FALSE(Content::Exists(P("data/object92/bird.ozt")));
    CHECK(Content::RequestPack("map0").state == Content::PackStatus::State::Ready);
    CHECK(Content::Exists(P("data/object92/bird.ozt")));

    Content::SetPackSource({});
    Content::Close();
}

TEST_CASE("a file a saver writes is found in another case once the saver returns [content]")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "mu_content_saver_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "Data" / "World1");
    const std::u8string root = folder.u8string();
    Content::Open(SDL_OpenTitleStorage(reinterpret_cast<const char*>(root.c_str()), 0));

    // The miss lists Data/World1 without the file.
    CHECK_FALSE(Content::Exists(P("data/world1/terrain.map")));
    {
        const Content::RefreshAfterWrite refreshAfterWrite;
        std::ofstream(folder / "Data" / "World1" / "Terrain.map", std::ios::binary) << "map";
    }
    CHECK(Content::ReadAll(P("data/world1/terrain.map")) == "map");

    Content::Close();
    std::filesystem::remove_all(folder);
}

TEST_CASE("content is read from several threads at once [content]")
{
    ContentMemoryStorage::Files files;
    for (int i = 0; i < 64; ++i)
    {
        files["Data/Texture/T" + std::to_string(i) + ".ozj"] = std::to_string(i);
    }
    MemoryContent content(std::move(files));

    std::atomic<int> wrong = 0;
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
    {
        threads.emplace_back(
            [&wrong]
            {
                for (int i = 0; i < 64; ++i)
                {
                    const auto path = Content::Path::From("data/texture/t" + std::to_string(i) + ".OZJ");
                    if (Content::ReadAll(*path) != std::to_string(i))
                    {
                        ++wrong;
                    }
                }
            });
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    CHECK(wrong == 0);
}

TEST_CASE("a relative path reads content and an absolute one reads the disk [content]")
{
    const std::filesystem::path disk = std::filesystem::temp_directory_path() / "mu_content_any_path.txt";
    std::ofstream(disk, std::ios::binary) << "disk";
    MemoryContent content({{"Data/Hit.txt", "memory"}});

    CHECK(Content::ReadFile("Data\\hit.TXT") == "memory");
    CHECK(Content::ReadFile(disk) == "disk");
    CHECK(Content::Probe("data/hit.txt") == Content::Found::File);
    CHECK(Content::Probe(disk) == Content::Found::File);
    CHECK(Content::Probe("DATA") == Content::Found::Folder);
    CHECK(Content::Probe("Data/Miss.txt") == Content::Found::Nothing);
    CHECK(Content::Probe(disk.parent_path() / "mu_content_no_such_file") == Content::Found::Nothing);
    CHECK(Content::ListFolder("data").size() == 1);
    CHECK(Content::ListFolder(disk.parent_path()).size() > 0);

    std::filesystem::remove(disk);
}

TEST_CASE("without opened content, files are read from the working directory in any case [content]")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "mu_content_store_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "Data");
    std::ofstream(folder / "Data" / "Hit.txt", std::ios::binary) << "hit";
    const std::filesystem::path previous = std::filesystem::current_path();
    std::filesystem::current_path(folder);

    CHECK(Content::ReadAll(P("Data/Hit.txt")) == "hit");
    CHECK(Content::ReadAll(P("data/HIT.txt")) == "hit");
    CHECK(Content::List("Data").size() == 1);
    const std::vector<Content::Entry> root = Content::List("");
    REQUIRE(root.size() == 1);
    CHECK(root[0].name == "Data");
    CHECK(root[0].folder);

    std::filesystem::current_path(previous);
    std::filesystem::remove_all(folder);
}

TEST_CASE("a folder storage names each file the game read, by its stored name [content]")
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "mu_content_read_log_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "Data");
    std::ofstream(folder / "Data" / "Hit.txt", std::ios::binary) << "hit";
    std::ofstream(folder / "Data" / "Probed.txt", std::ios::binary) << "probed";
    auto reads = std::make_shared<ContentMemoryStorage::ReadLog>();
    Content::Open(ContentMemoryStorage::OpenFolder(folder, reads));

    CHECK(Content::ReadAll(P("data/HIT.txt")) == "hit");
    CHECK(Content::OpenIO("Data/Hit.txt") != nullptr);
    CHECK(Content::Exists(P("Data/Probed.txt")));
    CHECK_FALSE(Content::ReadAll(P("Data/Missing.txt")));

    CHECK(reads->Take() == std::set<std::string>{"Data/Hit.txt"});
    CHECK(reads->Take().empty());
    Content::Close();
    std::filesystem::remove_all(folder);
}

namespace
{
// Content over `files` with `mounts`; the default mounts and no content again at its end.
class MountedContent
{
public:
    MountedContent(ContentMemoryStorage::Files files, std::vector<Content::Mount> mounts)
    {
        Content::Open(ContentMemoryStorage::Open(std::make_shared<ContentMemoryStorage::Files>(std::move(files))));
        Content::SetMounts(std::move(mounts));
    }
    ~MountedContent()
    {
        Content::SetMounts(Content::DefaultMounts());
        Content::Close();
    }
};
} // namespace

TEST_CASE("content starts with the Override folder mounted over the whole content [content]")
{
    CHECK(Content::Mounts() == Content::DefaultMounts());
    REQUIRE(Content::DefaultMounts().size() == 1);
    CHECK(Content::DefaultMounts()[0] == Content::Mount{"Override", ""});
}

TEST_CASE("a mount's file replaces the content's own, in any case on either side [content]")
{
    MountedContent content({{"Data/Player/player.glb", "base"},
                            {"Data/Sound/Hit.wav", "hit"},
                            {"override/data/PLAYER/Player.GLB", "override"}},
                           Content::DefaultMounts());

    CHECK(Content::ReadAll(P("Data/Player/player.glb")) == "override");
    CHECK(Content::ReadAll(P("data/player/PLAYER.glb")) == "override");
    CHECK(Content::OpenIO("Data/Player/player.glb") != nullptr);
    // A file the mount lacks is the content's own.
    CHECK(Content::ReadAll(P("data/sound/hit.wav")) == "hit");
    CHECK(Content::Probe("Data/Sound/Hit.wav") == Content::Found::File);
    CHECK_FALSE(Content::Exists(P("Data/Sound/Missing.wav")));
    // The mount's own files stay content too.
    CHECK(Content::ReadAll(P("Override/Data/Player/player.glb")) == "override");
}

TEST_CASE("a mount at a folder serves only paths below it [content]")
{
    MountedContent content({{"Data/World1/Tile.OZJ", "base"},
                            {"Data/TexturePacks/hd/World1/Tile.OZJ", "hd"},
                            {"Data/TexturePacks/hd/Readme.txt", "pack readme"},
                            {"Readme.txt", "readme"}},
                           {{"Data/TexturePacks/hd", "Data"}});

    CHECK(Content::ReadAll(P("data/world1/tile.ozj")) == "hd");
    CHECK(Content::ReadAll(P("Readme.txt")) == "readme");
    CHECK(Content::ReadAll(P("Data/Readme.txt")) == "pack readme");
    CHECK(Content::ReadAll(P("Database/World1/Tile.OZJ")) == std::nullopt);
}

TEST_CASE("mounts are read in order, the first one first, and may add files [content]")
{
    MountedContent content({{"Data/a.txt", "base"},
                            {"First/Data/a.txt", "first"},
                            {"Second/Data/a.txt", "second"},
                            {"Second/Data/New.txt", "new"}},
                           {{"First", ""}, {"Second", ""}});

    CHECK(Content::ReadAll(P("Data/a.txt")) == "first");
    CHECK(Content::ReadAll(P("data/new.txt")) == "new");
}

TEST_CASE("the stack names each copy of a file, the one read first first, and each reads as stored [content]")
{
    MountedContent content({{"Data/a.txt", "base"}, {"Pack/a.txt", "pack"}, {"Override/Data/A.TXT", "override"}},
                           {{"Pack", "Data"}, {"Override", ""}});

    const std::vector<Content::Path> stack = Content::Stack(P("data/a.txt"));
    REQUIRE(stack.size() == 3);
    CHECK(stack[0].str() == "Pack/a.txt");
    CHECK(stack[1].str() == "Override/Data/A.TXT");
    CHECK(stack[2].str() == "Data/a.txt");
    CHECK(Content::ReadStored(stack[2]) == "base");
    CHECK(Content::ReadStored(stack[1]) == "override");
    // Read as a content path, the content's own copy is still the first mount's.
    CHECK(Content::ReadAll(stack[2]) == "pack");
    CHECK(Content::Stack(P("Data/missing.txt")).empty());
}

TEST_CASE("a folder lists the files of every mount once, the first one's spelling winning [content]")
{
    MountedContent content({{"Data/Items/Items.json", "{}"},
                            {"Data/Items/Models/Group00.json", "{}"},
                            {"Override/data/items/ITEMS.json", "{}"},
                            {"Override/data/items/Extra.json", "{}"}},
                           Content::DefaultMounts());

    const std::vector<Content::Entry> items = Content::List("Data/Items");
    REQUIRE(items.size() == 3);
    CHECK(items[0].name == "Extra.json");
    CHECK(items[1].name == "ITEMS.json");
    CHECK(items[2].name == "Models");
    CHECK(items[2].folder);
    CHECK(Content::List("Data/Missing").empty());
}

TEST_CASE("no mounts read the content alone [content]")
{
    MountedContent content({{"Data/a.txt", "base"}, {"Override/Data/a.txt", "override"}}, {});
    CHECK(Content::ReadAll(P("Data/a.txt")) == "base");
    REQUIRE(Content::Stack(P("Data/a.txt")).size() == 1);
}

TEST_CASE("a mount that is not a content folder is left out [content]")
{
    MountedContent content({{"Data/a.txt", "base"}}, {{"../Outside", ""}, {"Override", "C:/Data"}, {"Override", ""}});
    REQUIRE(Content::Mounts().size() == 1);
    CHECK(Content::Mounts()[0] == Content::Mount{"Override", ""});
}

TEST_CASE("after a refresh, a file added to a mount replaces the content's own [content]")
{
    auto files = std::make_shared<ContentMemoryStorage::Files>(
        ContentMemoryStorage::Files{{"Data/Monster/Monster14.glb", "base"}, {"Override/x", "x"}});
    Content::Open(ContentMemoryStorage::Open(files));

    CHECK(Content::ReadAll(P("data/monster/monster14.glb")) == "base");
    (*files)["Override/Data/Monster/Monster14.glb"] = "override";
    Content::Refresh();
    CHECK(Content::ReadAll(P("data/monster/monster14.glb")) == "override");
    Content::Close();
}

TEST_CASE("mounts are read from text: folders, each over the whole content or @ a folder [content]")
{
    std::vector<std::string> rejected;
    const std::vector<Content::Mount> mounts =
        Content::MountsFromText(" Override , Mods/hd @ Data,, Extra\\Pack@Data\\World1 ,../up, x@ ,@Data", &rejected);
    REQUIRE(mounts.size() == 3);
    CHECK(mounts[0] == Content::Mount{"Override", ""});
    CHECK(mounts[1] == Content::Mount{"Mods/hd", "Data"});
    CHECK(mounts[2] == Content::Mount{"Extra/Pack", "Data/World1"});
    CHECK(rejected == std::vector<std::string>{"../up", "x@", "@Data"});
    CHECK(Content::MountsFromText("").empty());
}
