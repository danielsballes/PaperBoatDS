#include "port/save/SaveLocation.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace Paperboat::Saves;
using Paperboat::Language::Region;

TEST(SaveLocation, EachRegionHasItsOwnFolder) {
    EXPECT_EQ(RegionFolder(Region::Us), "us");
    EXPECT_EQ(RegionFolder(Region::Pal), "pal");
}

TEST(SaveLocation, RecognisesTheGamesSaveFiles) {
    EXPECT_TRUE(IsGameSaveFile("file0.json"));
    EXPECT_TRUE(IsGameSaveFile("file3.json"));
    EXPECT_TRUE(IsGameSaveFile("globals.json"));
    EXPECT_FALSE(IsGameSaveFile("default.sav"));
    EXPECT_FALSE(IsGameSaveFile("file.json"));
    EXPECT_FALSE(IsGameSaveFile("fileA.json"));
    EXPECT_FALSE(IsGameSaveFile("notes.json"));
    EXPECT_FALSE(IsGameSaveFile("file0.json.bak"));
}

TEST(SaveLocation, MovesLegacySavesIntoTheRegionFolder) {
    const std::vector<std::string> legacy { "file0.json", "globals.json", "default.sav", "file2.json" };
    EXPECT_EQ(LegacySavesToMove(legacy, {}), (std::vector<std::string> { "file0.json", "file2.json", "globals.json" }));
}

TEST(SaveLocation, NeverOverwritesASaveAlreadyInTheRegionFolder) {
    const std::vector<std::string> legacy { "file0.json", "file1.json" };
    const std::vector<std::string> region { "file0.json" };
    EXPECT_EQ(LegacySavesToMove(legacy, region), (std::vector<std::string> { "file1.json" }));
}

TEST(SaveLocation, NothingToMoveWithoutLegacySaves) {
    EXPECT_TRUE(LegacySavesToMove({ "default.sav" }, { "file0.json" }).empty());
}
