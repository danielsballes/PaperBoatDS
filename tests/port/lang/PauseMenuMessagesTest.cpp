#include "port/lang/PauseMenuMessages.h"

#include <gtest/gtest.h>

using namespace Paperboat::PauseMenu;

TEST(PauseMenuMessages, LabelsComeFromThePalMenuSection) {
    EXPECT_EQ(PalMenuMessage(kLabelCoins), 0x39);
    EXPECT_EQ(PalMenuMessage(kLabelCoins + 8), 0x41); // PAUSE_MSG_DOT
    EXPECT_EQ(PalMenuMessage(kBootsLevel1), 0x42);
    EXPECT_EQ(PalMenuMessage(kBootsLevel1 + 2), 0x44); // Ultra Boots
    EXPECT_EQ(PalMenuMessage(kHammerLevel1), 0x45);
    EXPECT_EQ(PalMenuMessage(kHammerLevel1 + 4), 0x49); // PAUSE_MSG_LEVEL
    EXPECT_EQ(PalMenuMessage(kUnknownSpirit), 0x54);
}

TEST(PauseMenuMessages, SharedLabelsReuseOnePalMessage) {
    EXPECT_EQ(PalMenuMessage(kBadgeBp), 0x3F);       // BP, like the stats label
    EXPECT_EQ(PalMenuMessage(kPartnerHp), 0x3D);     // HP
    EXPECT_EQ(PalMenuMessage(kPartnerHp + 1), 0x3E); // FP
}

TEST(PauseMenuMessages, BadgeAndItemTabTitles) {
    EXPECT_EQ(PalMenuMessage(kAllBadges), 0x4A);
    EXPECT_EQ(PalMenuMessage(kAllBadges + 1), 0x4C); // Active
    EXPECT_EQ(PalMenuMessage(kAllBadges + 4), 0x4F); // Don't wear more
    EXPECT_EQ(PalMenuMessage(kKeyItems), 0x51);
    EXPECT_EQ(PalMenuMessage(kKeyItems + 1), 0x50); // Items
}

TEST(PauseMenuMessages, PalOnlyMessagesArePastTheUsOnes) {
    EXPECT_EQ(kAllBadgesSecondLine, kUsMessageCount);
    EXPECT_EQ(kKeyItemsSecondLine, kUsMessageCount + 1);
    EXPECT_EQ(PalMenuMessage(kAllBadgesSecondLine), 0x4B);
    EXPECT_EQ(PalMenuMessage(kKeyItemsSecondLine), 0x52);
}

TEST(PauseMenuMessages, MessagesFromTheMessageTablesKeepTheirId) {
    EXPECT_EQ(PalMenuMessage(0), std::nullopt);               // PAUSE_MSG_NONE
    EXPECT_EQ(PalMenuMessage(kLabelCoins - 1), std::nullopt); // a menu tip
    EXPECT_EQ(PalMenuMessage(kNoItem), std::nullopt);         // MSG_MenuTip_None
    EXPECT_EQ(PalMenuMessage(kNoBoots), std::nullopt);
    EXPECT_EQ(PalMenuMessage(-1), std::nullopt);
    EXPECT_EQ(PalMenuMessage(kUsMessageCount + 2), std::nullopt);
}

TEST(PauseMenuMessages, PalShowsNoBootsAndNoHammerAsNone) {
    EXPECT_EQ(PalMessage(kNoBoots), kNoItem);
    EXPECT_EQ(PalMessage(kNoHammer), kNoItem);
    EXPECT_EQ(PalMessage(kLabelCoins), kLabelCoins);
}
