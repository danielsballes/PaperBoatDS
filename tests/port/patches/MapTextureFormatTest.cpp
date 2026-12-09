#include "port/patches/MapTextureFormat.h"

#include <gtest/gtest.h>

using namespace Paperboat::MapTexture;

namespace {
// Fast::TextureType values (libultraship include/fast/resource/type/Texture.h).
constexpr uint32_t kError = 0;
constexpr uint32_t kRgba32 = 1;
constexpr uint32_t kRgba16 = 2;
constexpr uint32_t kPalette4 = 3;
constexpr uint32_t kPalette8 = 4;
constexpr uint32_t kGray4 = 5;
constexpr uint32_t kGray8 = 6;
constexpr uint32_t kGrayAlpha4 = 7;
constexpr uint32_t kGrayAlpha8 = 8;
constexpr uint32_t kGrayAlpha16 = 9;

constexpr Format kCi4 { Fmt::kCi, Siz::k4b };
constexpr Format kIa4 { Fmt::kIa, Siz::k4b };
} // namespace

TEST(MapTextureFormat, MapsEveryTextureType) {
    EXPECT_EQ(FormatOfTextureType(kRgba32), (Format { Fmt::kRgba, Siz::k32b }));
    EXPECT_EQ(FormatOfTextureType(kRgba16), (Format { Fmt::kRgba, Siz::k16b }));
    EXPECT_EQ(FormatOfTextureType(kPalette4), kCi4);
    EXPECT_EQ(FormatOfTextureType(kPalette8), (Format { Fmt::kCi, Siz::k8b }));
    EXPECT_EQ(FormatOfTextureType(kGray4), (Format { Fmt::kI, Siz::k4b }));
    EXPECT_EQ(FormatOfTextureType(kGray8), (Format { Fmt::kI, Siz::k8b }));
    EXPECT_EQ(FormatOfTextureType(kGrayAlpha4), kIa4);
    EXPECT_EQ(FormatOfTextureType(kGrayAlpha8), (Format { Fmt::kIa, Siz::k8b }));
    EXPECT_EQ(FormatOfTextureType(kGrayAlpha16), (Format { Fmt::kIa, Siz::k16b }));
}

TEST(MapTextureFormat, UnknownTypesHaveNoFormat) {
    EXPECT_FALSE(FormatOfTextureType(kError).has_value());
    EXPECT_FALSE(FormatOfTextureType(10).has_value());
    EXPECT_FALSE(FormatOfTextureType(0xFFFFFFFF).has_value());
}

TEST(MapTextureFormat, TheExtractedFormatWins) {
    // PAL's iwa_roadtif: the US table says CI4, the extracted texture is IA4.
    EXPECT_EQ(ResolveFormat(kCi4, kIa4), kIa4);
}

TEST(MapTextureFormat, TheTableStandsWhenTheyAgreeOrNothingIsKnown) {
    EXPECT_EQ(ResolveFormat(kCi4, kCi4), kCi4);
    EXPECT_EQ(ResolveFormat(kCi4, std::nullopt), kCi4);
}

TEST(MapTextureFormat, NamesFormatsForTheLog) {
    EXPECT_STREQ(FormatName(kCi4), "CI4");
    EXPECT_STREQ(FormatName(kIa4), "IA4");
    EXPECT_STREQ(FormatName({ Fmt::kRgba, Siz::k32b }), "RGBA32");
    EXPECT_STREQ(FormatName({ Fmt::kI, Siz::k8b }), "I8");
    EXPECT_STREQ(FormatName({ 1, Siz::k16b }), "?");
}

TEST(MapTextureOrder, PutsEachPalTextureAfterTheOneItFollows) {
    const std::vector<std::string> us = { "signtif", "walltif" };
    const std::vector<std::pair<std::string, std::string>> pal = { { "signtif", "signP1tif" },
                                                                   { "signP1tif", "signP2tif" },
                                                                   { "walltif", "wallP1tif" } };
    const std::vector<int32_t> expected = { 0, -1, -2, 1, -3 };
    EXPECT_EQ(ArchiveOrder(us, pal), expected);
}

TEST(MapTextureOrder, KeepsTheUsOrderWithoutPalTextures) {
    const std::vector<int32_t> expected = { 0, 1, 2 };
    EXPECT_EQ(ArchiveOrder({ "a", "b", "c" }, {}), expected);
}

TEST(MapTextureOrder, LeavesOutAPalTextureThatFollowsNothingKnown) {
    const std::vector<int32_t> expected = { 0 };
    EXPECT_EQ(ArchiveOrder({ "a" }, { { "zzz", "orphan" } }), expected);
}
