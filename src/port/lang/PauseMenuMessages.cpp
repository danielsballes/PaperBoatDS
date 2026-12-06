#include "port/lang/PauseMenuMessages.h"

#include <array>

namespace Paperboat::PauseMenu {

namespace {
    constexpr int32_t kNone = -1;
    // The PAL section 0x1F index of each message from kLabelCoins on, after
    // pmret/papermario's src/pause/pause_gfx.c (VERSION_PAL). kNone: the
    // message comes from the message tables (menu tips, "None").
    constexpr std::array<int32_t, kUsMessageCount - kLabelCoins> kLabels = {
        0x39,  0x3A,  0x3B,  0x3C,  0x3D,  0x3E,  0x3F, 0x40,  // coins ... BP
        0x41,  kNone, 0x42,  0x43,  0x44,  kNone, 0x45, 0x46,  // dot, boots, hammer
        0x47,  0x48,  0x49,  kNone, 0x3F,  0x4A,  0x4C, 0x4D,  // ... level, none, BP, badges
        0x4E,  0x4F,  kNone, kNone, kNone, 0x51,  0x50, kNone, // ... key items, items
        kNone, 0x3D,  0x3E,  0x53,  0x54,                      // HP, FP, abilities, ???
    };
    constexpr std::array<int32_t, 2> kPalOnly = { 0x4B, 0x52 };
} // namespace

int32_t PalMessage(int32_t message) {
    return message == kNoBoots || message == kNoHammer ? kNoItem : message;
}

std::optional<int32_t> PalMenuMessage(int32_t message) {
    int32_t index = kNone;
    if (message >= kLabelCoins && message < kUsMessageCount) {
        index = kLabels[message - kLabelCoins];
    } else if (message >= kUsMessageCount && message < kUsMessageCount + static_cast<int32_t>(kPalOnly.size())) {
        index = kPalOnly[message - kUsMessageCount];
    }
    if (index == kNone) {
        return std::nullopt;
    }
    return index;
}

} // namespace Paperboat::PauseMenu
