#include "port/lang/Language.h"

#include <algorithm>

namespace Paperboat::Language {

std::vector<int32_t> Available(Region region) {
    if (region == Region::Pal) {
        return { kEnglish, kGerman, kFrench, kSpanish, kNeutralSpanish };
    }
    return { kEnglish };
}

int32_t Resolve(Region region, int32_t requested) {
    const std::vector<int32_t> languages = Available(region);
    return std::find(languages.begin(), languages.end(), requested) != languages.end() ? requested : kEnglish;
}

int32_t GameLanguageOf(int32_t setting) {
    return setting == kNeutralSpanish ? kSpanish : setting;
}

const char* Name(int32_t language) {
    switch (language) {
        case kEnglish:
            return "English";
        case kGerman:
            return "Deutsch";
        case kFrench:
            return "Français";
        case kSpanish:
            return "Español";
        case kNeutralSpanish:
            return "Español (neutro)";
        default:
            return "?";
    }
}

const char* ArchivePath(int32_t language) {
    switch (language) {
        case kGerman:
            return "__OTR__messages_de/archive";
        case kFrench:
            return "__OTR__messages_fr/archive";
        case kSpanish:
            return "__OTR__messages_es/archive";
        default:
            return nullptr;
    }
}

const char* PalArchivePath(int32_t language) {
    return language == kEnglish ? "__OTR__messages_en/archive" : ArchivePath(language);
}

} // namespace Paperboat::Language
