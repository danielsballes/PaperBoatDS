#pragma once

#ifdef __cplusplus
#include <cstdint>
extern "C" {
#else
#include <stdint.h>
#endif

// The game text's language (Settings > General > Language), applied at the
// start of each game frame. See port/lang/Language.h.

// Message `msgID` (section << 16 | index, US numbering) in the current
// language, or NULL for English, a ROM without the language, or a message the
// language lacks: the caller then loads the English asset.
uint8_t* GameLanguage_LoadMessage(uint32_t msgID);

// Whether the file select draws the PAL layout: the PAL ROM in a language
// other than English (port/lang/FileMenuMessages.h).
int32_t GameLanguage_UsesPalFileMenu(void);

// The PAL table index of file select message `usMessage` (enum
// FileMenuMessages, US numbering), or -1 if PAL lacks it.
int32_t GameLanguage_FileMenuPalMessage(int32_t usMessage);

#ifdef __cplusplus
}

#include "port/lang/Language.h"
#include <optional>

namespace Paperboat::GameLanguage {

// The ROM the game archive was extracted from; nullopt until the game has
// started (the archive is checked on the first game frame).
std::optional<Language::Region> GetRegion();

// The region of the loaded game archive, detected now if no game frame has
// run yet. Needs the game archive (pm64.o2r) loaded.
Language::Region CurrentRegion();

} // namespace Paperboat::GameLanguage
#endif
