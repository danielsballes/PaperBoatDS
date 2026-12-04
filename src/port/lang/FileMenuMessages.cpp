#include "port/lang/FileMenuMessages.h"

#include <array>

namespace Paperboat::FileMenu {

namespace {
    constexpr int32_t kNone = -1;
    // The PAL table index of each US message (enum FileMenuMessages, US build),
    // after pmret/papermario's PAL enum: PAL drops "Select file to save" (3),
    // "Override to New Data" (17) and "Save OK?" (18), and inserts messages
    // at 20, 24, 30 and 32.
    constexpr std::array<int32_t, kUsMessageCount> kUsToPal = {
        0,     1,  2,  kNone, 3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, kNone,
        kNone, 16, 17, 18,    19, 21, 22, 23, 25, 26, 27, 28, 29, 31, 33, 34, 35,
    };
    // PAL-only messages, from kPalFile20 on.
    constexpr std::array<int32_t, 8> kPalOnly = { 20, 24, 30, 32, 36, 37, 38, 39 };
} // namespace

bool UsesPalLayout(Language::Region region, int32_t language) {
    return region == Language::Region::Pal && Language::Resolve(region, language) != Language::kEnglish;
}

std::optional<int32_t> PalMessageIndex(int32_t message) {
    if (message < 0) {
        return std::nullopt;
    }
    if (message < kUsMessageCount) {
        const int32_t index = kUsToPal[static_cast<size_t>(message)];
        return index == kNone ? std::nullopt : std::optional<int32_t>(index);
    }
    if (message - kPalFile20 < static_cast<int32_t>(kPalOnly.size())) {
        return kPalOnly[static_cast<size_t>(message - kPalFile20)];
    }
    return std::nullopt;
}

} // namespace Paperboat::FileMenu
