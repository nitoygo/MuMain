#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <doctest.h>

#include "Render/Textures/TexturePack.h"
#include "../core/ContentMemoryStorage.h"
#include "Core/Content/ContentStore.h"

namespace
{
namespace TexturePack = Render::Textures::TexturePack;

// A fresh folder under the temp directory, removed when the test ends; one per process, so parallel cases
// cannot delete each other's files.
struct TempFolder
{
    std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        ("mu_texture_pack_tests_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    TempFolder()
    {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~TempFolder() { std::filesystem::remove_all(path); }
};

} // namespace

TEST_CASE("a pack name is a plain folder name [render][texture_pack]")
{
    CHECK(TexturePack::IsValidName(L"upscaled"));
    CHECK(TexturePack::IsValidName(L"HD_textures-2"));
    CHECK_FALSE(TexturePack::IsValidName(L""));
    CHECK_FALSE(TexturePack::IsValidName(L".."));
    CHECK_FALSE(TexturePack::IsValidName(L"a/b"));
    CHECK_FALSE(TexturePack::IsValidName(L"a\\b"));
    CHECK_FALSE(TexturePack::IsValidName(L"my pack"));
}

TEST_CASE("a pack's folder is in Data/TexturePacks [render][texture_pack]")
{
    CHECK(TexturePack::PackFolder(L"upscaled") == L"Data\\TexturePacks\\upscaled");
}

TEST_CASE("pack names compare in any case [render][texture_pack]")
{
    CHECK(TexturePack::SameName(L"upscaled", L"Upscaled"));
    CHECK(TexturePack::SameName(L"HD-2", L"hd-2"));
    CHECK_FALSE(TexturePack::SameName(L"upscaled", L"upscaled2"));
    CHECK_FALSE(TexturePack::SameName(L"upscaled", L""));
}

TEST_CASE("the packs are the folders with a valid name, sorted [render][texture_pack]")
{
    const TempFolder folder;
    std::filesystem::create_directory(folder.path / "upscaled");
    std::filesystem::create_directory(folder.path / "Classic");
    std::filesystem::create_directory(folder.path / "not valid");
    std::ofstream(folder.path / "readme.txt") << "a file, not a pack";

    CHECK(TexturePack::ListPacks(folder.path) == std::vector<std::wstring>{L"Classic", L"upscaled"});
}

TEST_CASE("a missing packs folder has no packs [render][texture_pack]")
{
    CHECK(TexturePack::ListPacks(std::filesystem::temp_directory_path() / "mu_no_such_folder").empty());
}

TEST_CASE("a pack is a mount of its folder at Data [render][texture_pack]")
{
    Content::Open(ContentMemoryStorage::Open(std::make_shared<ContentMemoryStorage::Files>(
        ContentMemoryStorage::Files{{"Data/TexturePacks/upscaled/World1/TileGrass01.OZJ", "x"}})));

    std::string problem;
    const std::optional<Content::Mount> mount = TexturePack::MountOf(L"upscaled", &problem);
    REQUIRE(mount);
    CHECK(*mount == Content::Mount{"Data/TexturePacks/upscaled", "Data"});
    CHECK(problem.empty());

    CHECK_FALSE(TexturePack::MountOf(L""));
    CHECK_FALSE(TexturePack::MountOf(L"missing", &problem));
    CHECK(problem == "Data/TexturePacks/missing is not there");
    CHECK_FALSE(TexturePack::MountOf(L"../up", &problem));
    CHECK(problem == "the name is not a plain folder name");
    Content::Close();
}
