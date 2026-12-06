#pragma once

#include <cstdint>
#include <optional>

// Engine-free logic for the PAL pause menu (src/pause/), ported to run
// alongside the US one.
//
// The game code numbers the pause menu's messages as the US version does
// (enum PauseMenuMessages in include/pause/pause_common.h, US build). The US
// version writes its labels ("Coins", "Level", "Boots"...) as English strings
// in the code; the PAL version reads them from its message archive, section
// 0x1F (pmret/papermario's MSG_PAL_Menu_0039 to _0054), one per language.

namespace Paperboat::PauseMenu {

// The PAL message section that holds the pause menu labels.
constexpr int32_t kPalMenuSection = 0x1F;

// US message numbers (enum PauseMenuMessages) this file refers to.
constexpr int32_t kLabelCoins = 0x32;    // PAUSE_MSG_LBL_COINS, first of the labels
constexpr int32_t kNoBoots = 0x3B;       // PAUSE_MSG_3B
constexpr int32_t kBootsLevel1 = 0x3C;   // PAUSE_MSG_3C
constexpr int32_t kNoHammer = 0x3F;      // PAUSE_MSG_3F
constexpr int32_t kHammerLevel1 = 0x40;  // PAUSE_MSG_40
constexpr int32_t kNoItem = 0x45;        // PAUSE_MSG_NO_BADGE
constexpr int32_t kBadgeBp = 0x46;       // PAUSE_MSG_BADGE_BP
constexpr int32_t kAllBadges = 0x47;     // PAUSE_MSG_ALL_BADGES
constexpr int32_t kKeyItems = 0x4F;      // PAUSE_MSG_KEY_ITEMS
constexpr int32_t kPartnerHp = 0x53;     // PAUSE_MSG_PARTNER_HP
constexpr int32_t kUnknownSpirit = 0x56; // PAUSE_MSG_UNKNOWN_SPIRIT, the last one

// The first number past the US messages.
constexpr int32_t kUsMessageCount = kUnknownSpirit + 1;
// PAL-only messages, numbered past the US ones: a second line under a tab
// title that doesn't fit on one ("Alle" / "Orden"), empty in English.
constexpr int32_t kAllBadgesSecondLine = kUsMessageCount;    // PAUSE_MSG_PAL_42
constexpr int32_t kKeyItemsSecondLine = kUsMessageCount + 1; // PAUSE_MSG_PAL_4B

// The PAL message to show for US message `message`: PAL says "None" instead of
// "You don't have any" for missing boots and hammer.
int32_t PalMessage(int32_t message);

// The index in section kPalMenuSection of the PAL text for `message`, or
// nullopt for the messages both versions take from the message tables.
std::optional<int32_t> PalMenuMessage(int32_t message);

} // namespace Paperboat::PauseMenu
