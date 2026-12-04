#include "port/lang/FileMenuMessages.h"

#include <gtest/gtest.h>

#include <vector>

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

// The PAL table (40 messages) in the order pmret/papermario's enum names it.
TEST(FileMenuMessages, TheFirstMessagesKeepTheirNumber) {
    EXPECT_EQ(PalMessageIndex(0), std::optional<int32_t>(0)); // none
    EXPECT_EQ(PalMessageIndex(1), std::optional<int32_t>(1)); // Select file to start
    EXPECT_EQ(PalMessageIndex(2), std::optional<int32_t>(2)); // Select file to delete
}

TEST(FileMenuMessages, MessagesPalDropped) {
    EXPECT_FALSE(PalMessageIndex(3).has_value());  // Select file to save
    EXPECT_FALSE(PalMessageIndex(17).has_value()); // Override to New Data
    EXPECT_FALSE(PalMessageIndex(18).has_value()); // Save OK?
}

TEST(FileMenuMessages, MessagesMoveByWhatPalDroppedAndAdded) {
    EXPECT_EQ(PalMessageIndex(4), std::optional<int32_t>(3));   // Copy which file?
    EXPECT_EQ(PalMessageIndex(16), std::optional<int32_t>(15)); // Delete
    EXPECT_EQ(PalMessageIndex(19), std::optional<int32_t>(16)); // File name is :
    EXPECT_EQ(PalMessageIndex(21), std::optional<int32_t>(18)); // OK?
    EXPECT_EQ(PalMessageIndex(22), std::optional<int32_t>(19)); // File
    EXPECT_EQ(PalMessageIndex(23), std::optional<int32_t>(21)); // will be deleted.
    EXPECT_EQ(PalMessageIndex(25), std::optional<int32_t>(23)); // Start game with
    EXPECT_EQ(PalMessageIndex(26), std::optional<int32_t>(25)); // File
    EXPECT_EQ(PalMessageIndex(30), std::optional<int32_t>(29)); // to
    EXPECT_EQ(PalMessageIndex(31), std::optional<int32_t>(31)); // has been created.
    EXPECT_EQ(PalMessageIndex(32), std::optional<int32_t>(33)); // Enter a file name!
    EXPECT_EQ(PalMessageIndex(34), std::optional<int32_t>(35)); // .
}

TEST(FileMenuMessages, PalOnlyMessagesHaveTheirOwnNumbers) {
    EXPECT_EQ(PalMessageIndex(kPalFile20), std::optional<int32_t>(20));
    EXPECT_EQ(PalMessageIndex(kPalQuestion24), std::optional<int32_t>(24));
    EXPECT_EQ(PalMessageIndex(kPalPeriod30), std::optional<int32_t>(30));
    EXPECT_EQ(PalMessageIndex(kPalArticle), std::optional<int32_t>(32));
    EXPECT_EQ(PalMessageIndex(kPalFileNum1), std::optional<int32_t>(36));
    EXPECT_EQ(PalMessageIndex(kPalFileNum1 + 3), std::optional<int32_t>(39));
}

TEST(FileMenuMessages, EveryPalMessageIsReachableOnce) {
    // The 40 PAL messages: each reached by exactly one number.
    std::vector<int> hits(kPalMessageCount, 0);
    for (int32_t id = 0; id < kPalFileNum1 + 4; id++) {
        if (const auto index = PalMessageIndex(id)) {
            ASSERT_GE(*index, 0);
            ASSERT_LT(*index, kPalMessageCount);
            hits[*index]++;
        }
    }
    for (int32_t index = 0; index < kPalMessageCount; index++) {
        EXPECT_EQ(hits[index], 1) << index;
    }
}

TEST(FileMenuMessages, OutOfRange) {
    EXPECT_FALSE(PalMessageIndex(-1).has_value());
    EXPECT_FALSE(PalMessageIndex(kPalFileNum1 + 4).has_value());
}
