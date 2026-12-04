#pragma once

#include "port/lang/Language.h"

#include <cstdint>
#include <optional>

// Engine-free logic for the PAL file select (src/filemenu/), ported to run
// alongside the US one.
//
// The game code numbers the file select's messages as the US version does
// (enum FileMenuMessages in include/enums.h, US build). The PAL version
// dropped three and added eight (pmret/papermario's enum names them), so its
// table (40 messages) numbers them differently. The ported PAL code asks with
// US numbers, plus numbers past the US range for the messages only PAL has.

namespace Paperboat::FileMenu {

// The first number past the US messages (FILE_MESSAGE_PERIOD_34 + 1).
constexpr int32_t kUsMessageCount = 35;
constexpr int32_t kPalMessageCount = 40;
// PAL-only messages, numbered past the US ones (include/enums.h).
constexpr int32_t kPalFile20 = kUsMessageCount;          // FILE_MESSAGE_PAL_FILE_20: "File" / "Fich."
constexpr int32_t kPalQuestion24 = kUsMessageCount + 1;  // FILE_MESSAGE_PAL_QUESTION_24: "?" / "beginnen?"
constexpr int32_t kPalPeriod30 = kUsMessageCount + 2;    // FILE_MESSAGE_PAL_PERIOD_30: "." / "kopieren."
constexpr int32_t kPalArticle = kUsMessageCount + 3;     // FILE_MESSAGE_PAL_ARTICLE: "" / "Le" / "El"
constexpr int32_t kPalFileNum1 = kUsMessageCount + 4;    // FILE_MESSAGE_PAL_FILENUM_1..4

// Whether the file select draws the PAL layout: the PAL ROM in a language
// other than English. English keeps the US layout.
bool UsesPalLayout(Language::Region region, int32_t language);

// The PAL table index of a file select message, or nullopt if PAL lacks it.
std::optional<int32_t> PalMessageIndex(int32_t message);

} // namespace Paperboat::FileMenu
