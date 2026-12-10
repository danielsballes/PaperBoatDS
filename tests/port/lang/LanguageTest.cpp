#include "port/lang/Language.h"

#include <gtest/gtest.h>

using namespace Paperboat::Language;

TEST(Language, TheUsRomOnlyHasEnglish) {
    EXPECT_EQ(Available(Region::Us), (std::vector<int32_t> { kEnglish }));
}

TEST(Language, ThePalRomHasItsFourLanguages) {
    EXPECT_EQ(Available(Region::Pal), (std::vector<int32_t> { kEnglish, kGerman, kFrench, kSpanish }));
}

TEST(Language, ALanguageTheRomDoesNotHaveFallsBackToEnglish) {
    EXPECT_EQ(Resolve(Region::Pal, kGerman), kGerman);
    EXPECT_EQ(Resolve(Region::Pal, kSpanish), kSpanish);
    EXPECT_EQ(Resolve(Region::Us, kGerman), kEnglish);
    EXPECT_EQ(Resolve(Region::Pal, -1), kEnglish);
    EXPECT_EQ(Resolve(Region::Pal, 4), kEnglish);
}

TEST(Language, NamesEachLanguageInItself) {
    EXPECT_STREQ(Name(kEnglish), "English");
    EXPECT_STREQ(Name(kGerman), "Deutsch");
    EXPECT_STREQ(Name(kFrench), "Français");
    EXPECT_STREQ(Name(kSpanish), "Español");
    EXPECT_STREQ(Name(7), "?");
}

TEST(Language, EachPalLanguageHasItsArchive) {
    EXPECT_STREQ(ArchivePath(kGerman), "__OTR__messages_de/archive");
    EXPECT_STREQ(ArchivePath(kFrench), "__OTR__messages_fr/archive");
    EXPECT_STREQ(ArchivePath(kSpanish), "__OTR__messages_es/archive");
}

TEST(Language, EnglishHasNoArchive) {
    EXPECT_EQ(ArchivePath(kEnglish), nullptr);
    EXPECT_EQ(ArchivePath(9), nullptr);
}

TEST(Language, PalOnlyMessagesComeFromEveryLanguagesArchive) {
    EXPECT_STREQ(PalArchivePath(kEnglish), "__OTR__messages_en/archive");
    EXPECT_STREQ(PalArchivePath(kGerman), "__OTR__messages_de/archive");
    EXPECT_STREQ(PalArchivePath(kFrench), "__OTR__messages_fr/archive");
    EXPECT_STREQ(PalArchivePath(kSpanish), "__OTR__messages_es/archive");
    EXPECT_EQ(PalArchivePath(9), nullptr);
}

TEST(Language, TheRegionProbeIsThePalGermanArchive) {
    EXPECT_STREQ(kPalProbePath, ArchivePath(kGerman));
}
