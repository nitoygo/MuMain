#include "doctest.h"

#include "Core/Utilities/FileStamp.h"

#include <chrono>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using Core::Files::StampFiles;

namespace
{
void Write(const fs::path& file, const char* text)
{
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

struct Folder
{
    fs::path path = fs::temp_directory_path() / "mu_test_file_stamp";
    Folder()
    {
        fs::remove_all(path);
    }
    ~Folder()
    {
        fs::remove_all(path);
    }
};
} // namespace

TEST_CASE("a file stamp changes when a file below its roots is added, saved or removed [core][files]")
{
    const Folder folder;
    Write(folder.path / "Systems" / "maps" / "a.json", "{}");
    const fs::path roots[] = {folder.path / "Systems", folder.path / "Cues.json", folder.path / "Missing"};

    const auto first = StampFiles(roots);
    REQUIRE(first.files.size() == 1);
    CHECK(StampFiles(roots) == first);

    SUBCASE("a new file")
    {
        Write(folder.path / "Cues.json", "{}");
        CHECK(StampFiles(roots).files.size() == 2);
    }
    SUBCASE("a file saved again")
    {
        Write(folder.path / "Systems" / "maps" / "a.json", "{\"name\": 1}");
        CHECK(StampFiles(roots) != first);
    }
    SUBCASE("a file saved at another time with the same size")
    {
        const fs::path file = folder.path / "Systems" / "maps" / "a.json";
        fs::last_write_time(file, fs::last_write_time(file) + std::chrono::seconds(2));
        CHECK(StampFiles(roots) != first);
    }
    SUBCASE("a file removed")
    {
        fs::remove(folder.path / "Systems" / "maps" / "a.json");
        CHECK(StampFiles(roots).files.empty());
    }
}
