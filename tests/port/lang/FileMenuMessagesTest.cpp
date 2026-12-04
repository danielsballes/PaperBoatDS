#include "port/lang/FileMenuMessages.h"

#include <gtest/gtest.h>

using namespace Paperboat::FileMenu;
using Paperboat::Language::Region;

TEST(FileMenuLayout, PalLayoutsOnlyForPalLanguagesOtherThanEnglish) {
    EXPECT_FALSE(UsesPalLayout(Region::Us, 0));
    EXPECT_FALSE(UsesPalLayout(Region::Pal, 0));
    EXPECT_TRUE(UsesPalLayout(Region::Pal, 1));
    EXPECT_TRUE(UsesPalLayout(Region::Pal, 3));
    // A language the US ROM doesn't have never switches it to the PAL layout.
    EXPECT_FALSE(UsesPalLayout(Region::Us, 2));
}

TEST(FileMenuMessages, TheFirstMessagesKeepTheirNumber) {
    EXPECT_EQ(PalMessageIndex(0), std::optional<int32_t>(0)); // none
    EXPECT_EQ(PalMessageIndex(1), std::optional<int32_t>(1)); // Select file to start
    EXPECT_EQ(PalMessageIndex(2), std::optional<int32_t>(2)); // Select file to delete
}

TEST(FileMenuMessages, SelectFileToSaveIsNotInPal) {
    EXPECT_FALSE(PalMessageIndex(3).has_value());
}

TEST(FileMenuMessages, MessagesAfterItMoveDownOne) {
    EXPECT_EQ(PalMessageIndex(4), std::optional<int32_t>(3));   // Copy which file?
    EXPECT_EQ(PalMessageIndex(21), std::optional<int32_t>(20)); // OK?
    EXPECT_EQ(PalMessageIndex(31), std::optional<int32_t>(30)); // has been created.
}

TEST(FileMenuMessages, TheLastOnesMoveUpOnePastPalsInsertions) {
    EXPECT_EQ(PalMessageIndex(32), std::optional<int32_t>(33)); // Enter a file name!
    EXPECT_EQ(PalMessageIndex(33), std::optional<int32_t>(34)); // ?
    EXPECT_EQ(PalMessageIndex(34), std::optional<int32_t>(35)); // .
}

TEST(FileMenuMessages, PalOnlyMessagesHaveTheirOwnNumbers) {
    EXPECT_EQ(PalMessageIndex(kPalUnk1), std::optional<int32_t>(31));
    EXPECT_EQ(PalMessageIndex(kPalUnk2), std::optional<int32_t>(32));
    // The four file numbers.
    EXPECT_EQ(PalMessageIndex(kPalFileNumber), std::optional<int32_t>(36));
    EXPECT_EQ(PalMessageIndex(kPalFileNumber + 3), std::optional<int32_t>(39));
}

TEST(FileMenuMessages, OutOfRange) {
    EXPECT_FALSE(PalMessageIndex(-1).has_value());
    EXPECT_FALSE(PalMessageIndex(kPalFileNumber + 4).has_value());
}
