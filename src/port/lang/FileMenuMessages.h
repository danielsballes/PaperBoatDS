#pragma once

#include "port/lang/Language.h"

#include <cstdint>
#include <optional>

// Engine-free logic for the PAL file select (src/filemenu/), ported to run
// alongside the US one.
//
// The game code numbers the file select's messages as the US version does
// (enum FileMenuMessages in include/enums.h, US build). The PAL version
// dropped one (3, "Select file to save") and added three, so its tables
// number them differently. The ported PAL code asks with US numbers, plus
// numbers above the US range for the messages only PAL has.

namespace Paperboat::FileMenu {

// The first number past the US messages (FILE_MESSAGE_PERIOD_34 + 1).
constexpr int32_t kUsMessageCount = 35;
// PAL-only messages, numbered past the US ones (see filemenu.h).
constexpr int32_t kPalUnk1 = kUsMessageCount;          // FILE_MESSAGE_PAL_UNK1
constexpr int32_t kPalUnk2 = kUsMessageCount + 1;      // FILE_MESSAGE_PAL_UNK2
constexpr int32_t kPalFileNumber = kUsMessageCount + 2; // FILE_MESSAGE_PAL_UNK3: "1".."4"
constexpr int32_t kPalFileNumbers = 4;

// Whether the file select draws the PAL layout: the PAL ROM in a language
// other than English. English keeps the US layout.
bool UsesPalLayout(Language::Region region, int32_t language);

// The PAL table index of a file select message, or nullopt if PAL lacks it.
std::optional<int32_t> PalMessageIndex(int32_t usMessage);

} // namespace Paperboat::FileMenu
