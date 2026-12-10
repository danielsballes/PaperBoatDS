#pragma once

#include <cstdint>
#include <vector>

// Engine-free logic behind the game language setting (GameLanguage.cpp).
//
// The game code is the US code; the PAL ROM adds German, French and Spanish
// text. tools/pal/make_pal_yamls.py extracts English one message per asset
// (messages/MSG_...), as for the US ROM, and each language, English included,
// as a whole archive (messages_de/archive...), read with MessageArchive.

namespace Paperboat::Language {

// The game's own numbering (enum Languages in include/enums.h), which
// gCurrentLanguage holds. GameLanguage.cpp static_asserts that they match.
constexpr int32_t kEnglish = 0;
constexpr int32_t kGerman = 1;
constexpr int32_t kFrench = 2;
constexpr int32_t kSpanish = 3;

// A value of the Language setting, not of gCurrentLanguage: neutral Latin
// American Spanish, PAL ROM only. The game runs in Spanish (kSpanish), so it
// keeps the PAL Spanish font, name entry keyboard, graphics and layouts; only
// the text differs. Until the neutral archive exists it shows the Castilian
// text.
constexpr int32_t kNeutralSpanish = 4;

enum class Region : uint8_t {
    Us,
    Pal,
};

// An asset only the PAL extraction has: its presence in the game archive
// means the archive came from the PAL ROM.
constexpr const char* kPalProbePath = "__OTR__messages_de/archive";

// The Language setting's values the ROM offers, in menu order.
std::vector<int32_t> Available(Region region);

// The setting value `requested` if the ROM offers it, English otherwise.
int32_t Resolve(Region region, int32_t requested);

// The game language (gCurrentLanguage) that setting value runs the game in.
int32_t GameLanguageOf(int32_t setting);

// The setting value's name in its own language, for the menu.
const char* Name(int32_t language);

// The asset holding `language`'s whole message archive ("__OTR__messages_de/archive"),
// or nullptr for English, whose messages are separate assets.
const char* ArchivePath(int32_t language);

// The asset holding the PAL `language`'s whole message archive, English
// included, for the PAL-only messages: they have no US id, so English has them
// only in its archive. nullptr for an unknown language.
const char* PalArchivePath(int32_t language);

} // namespace Paperboat::Language
