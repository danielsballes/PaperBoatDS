#include "port/lang/FileMenuMessages.h"

namespace Paperboat::FileMenu {

namespace {
    // US numbers (enum FileMenuMessages).
    constexpr int32_t kSelectFileToSave = 3;
    constexpr int32_t kHasBeenCreated = 31;
    // PAL inserts its two extra messages after "has been created.".
    constexpr int32_t kPalInserted = 2;
} // namespace

bool UsesPalLayout(Language::Region region, int32_t language) {
    return region == Language::Region::Pal && Language::Resolve(region, language) != Language::kEnglish;
}

std::optional<int32_t> PalMessageIndex(int32_t usMessage) {
    if (usMessage < 0) {
        return std::nullopt;
    }
    if (usMessage < kSelectFileToSave) {
        return usMessage;
    }
    if (usMessage == kSelectFileToSave) {
        return std::nullopt;
    }
    if (usMessage <= kHasBeenCreated) {
        return usMessage - 1;
    }
    if (usMessage < kUsMessageCount) {
        return usMessage - 1 + kPalInserted;
    }
    if (usMessage == kPalUnk1 || usMessage == kPalUnk2) {
        return kHasBeenCreated + (usMessage - kPalUnk1);
    }
    if (usMessage >= kPalFileNumber && usMessage < kPalFileNumber + kPalFileNumbers) {
        // After the last US message (PAL 35) come the file numbers.
        return kUsMessageCount + 1 + (usMessage - kPalFileNumber);
    }
    return std::nullopt;
}

} // namespace Paperboat::FileMenu
