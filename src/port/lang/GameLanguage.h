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

// Whether the menus (file select, pause menu) draw the PAL layout: the PAL
// ROM in a language other than English (port/lang/FileMenuMessages.h).
int32_t GameLanguage_UsesPalMenus(void);

// The language of the PAL per-language images to show (LANGUAGE_EN..ES): the
// current language with the PAL ROM, English otherwise. Index the
// per-language HUD script tables with it.
int32_t GameLanguage_PalImageLanguage(void);

// Whether the loaded ROM is the PAL one, whatever the language: for the maps
// whose PAL geometry differs from the US one (the "Game Over" screen, gv_01).
int32_t GameLanguage_IsPalRom(void);

// Message `index` of `section` in the PAL numbering, in the current language:
// for the messages only PAL has. NULL with the US ROM or for a missing message.
uint8_t* GameLanguage_LoadPalMessage(int32_t section, int32_t index);

// The pause menu message to show in the PAL layout for `pauseMessage` (enum
// PauseMenuMessages, US numbering), and the PAL section 0x1F message holding
// its text, or -1 if it comes from the message tables
// (port/lang/PauseMenuMessages.h).
int32_t GameLanguage_PauseMenuPalMessage(int32_t pauseMessage);
int32_t GameLanguage_PauseMenuPalText(int32_t pauseMessage);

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
