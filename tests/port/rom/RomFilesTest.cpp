#include "port/rom/RomFiles.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using Paperboat::Rom::ListRomFiles;

namespace {

// A fresh directory under the system temp dir, removed when the test ends.
class TempDir {
public:
    TempDir() {
        std::random_device random;
        mPath = fs::temp_directory_path() / ("paperboat-test-" + std::to_string(random()));
        fs::create_directories(mPath);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(mPath, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const fs::path& Path() const {
        return mPath;
    }

    // An empty file: the scan only looks at names, never at contents.
    fs::path Touch(const std::string& name) const {
        const fs::path file = mPath / name;
        std::ofstream(file).flush();
        return file;
    }

private:
    fs::path mPath;
};

std::vector<std::string> Names(const std::vector<fs::path>& paths) {
    std::vector<std::string> names;
    for (const auto& path : paths) {
        names.push_back(path.filename().string());
    }
    return names;
}

} // namespace

TEST(RomFiles, ListsDumpsSortedAndSkipsEverythingElse) {
    TempDir dir;
    dir.Touch("b.v64");
    dir.Touch("a.Z64");
    dir.Touch("c.n64");
    dir.Touch("paperboat.o2r");
    dir.Touch("notes.txt");
    fs::create_directory(dir.Path() / "folder.z64"); // a directory, whatever its name

    EXPECT_EQ(Names(ListRomFiles(dir.Path())), (std::vector<std::string> { "a.Z64", "b.v64", "c.n64" }));
}

TEST(RomFiles, ReturnsFullPathsInsideTheDirectory) {
    TempDir dir;
    const fs::path rom = dir.Touch("baserom.us.z64");

    const auto found = ListRomFiles(dir.Path());
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(found[0], rom);
}

TEST(RomFiles, MissingDirectoryIsEmptyNotAnError) {
    TempDir dir;
    EXPECT_TRUE(ListRomFiles(dir.Path() / "does-not-exist").empty());
}

TEST(RomFiles, AFileInsteadOfADirectoryIsEmpty) {
    TempDir dir;
    EXPECT_TRUE(ListRomFiles(dir.Touch("baserom.us.z64")).empty());
}

TEST(RomFiles, EmptyPathIsEmpty) {
    EXPECT_TRUE(ListRomFiles({}).empty());
}
