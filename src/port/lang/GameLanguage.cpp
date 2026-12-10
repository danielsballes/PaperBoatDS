#include "port/lang/GameLanguage.h"

#include "port/lang/FileMenuMessages.h"
#include "port/lang/MessageArchive.h"
#include "port/lang/PalMessageIndex.h"
#include "port/lang/PauseMenuMessages.h"

#include "port/Engine.h"
#include "port/ShipInit.hpp"
#include "port/hooks/Events.h"
#include "port/ui/cvar_prefixes.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/spdlog.h>
#include <atomic>
#include "common.h"

extern "C" s32 gCurrentLanguage;

namespace Paperboat::GameLanguage {

namespace Language = Paperboat::Language;
namespace FileMenu = Paperboat::FileMenu;

static_assert(Language::kEnglish == LANGUAGE_EN && Language::kGerman == LANGUAGE_DE);
static_assert(Language::kFrench == LANGUAGE_FR && Language::kSpanish == LANGUAGE_ES);
static_assert(FileMenu::kUsMessageCount == FILE_MESSAGE_PERIOD_34 + 1);
static_assert(
    FileMenu::kPalFile20 == FILE_MESSAGE_PAL_FILE_20 && FileMenu::kPalQuestion24 == FILE_MESSAGE_PAL_QUESTION_24
);
static_assert(
    FileMenu::kPalPeriod30 == FILE_MESSAGE_PAL_PERIOD_30 && FileMenu::kPalArticle == FILE_MESSAGE_PAL_ARTICLE
);
static_assert(
    FileMenu::kPalFileNum1 == FILE_MESSAGE_PAL_FILENUM_1 && FILE_MESSAGE_PAL_FILENUM_4 == FileMenu::kPalFileNum1 + 3
);

namespace {

    constexpr int kUnknown = -1;
    // Language::Region as an int, or kUnknown before the first game frame.
    std::atomic<int> sRegion { kUnknown };
    // The Language setting value last applied (game thread only).
    int32_t sSetting = kUnknown;

    Language::Region DetectRegion() {
        const bool pal = GameEngine_GetDataExact(Language::kPalProbePath) != nullptr;
        const Language::Region region = pal ? Language::Region::Pal : Language::Region::Us;
        SPDLOG_INFO("[Language] Game archive from the {} ROM", pal ? "PAL" : "US");
        return region;
    }

    // Game thread, at the start of each frame: a language changed in the menu
    // takes effect from the next message the game loads.
    void ApplyLanguage() {
        if (sRegion.load() == kUnknown) {
            sRegion.store(static_cast<int>(DetectRegion()));
        }
        const auto region = static_cast<Language::Region>(sRegion.load());
        const int32_t requested = CVarGetInteger(CVAR_SETTING("Language"), Language::kEnglish);
        const int32_t setting = Language::Resolve(region, requested);
        const int32_t language = Language::GameLanguageOf(setting);
        if (setting != sSetting || language != gCurrentLanguage) {
            SPDLOG_INFO("[Language] Text language: {}", Language::Name(setting));
            sSetting = setting;
            gCurrentLanguage = language;
        }
    }

    void RegisterGameLanguage() {
        REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) { ApplyLanguage(); });
    }

    RegisterShipInitFunc sInitGameLanguage(RegisterGameLanguage);

} // namespace

Language::Region CurrentRegion() {
    if (sRegion.load() == kUnknown) {
        sRegion.store(static_cast<int>(DetectRegion()));
    }
    return static_cast<Language::Region>(sRegion.load());
}

std::optional<Language::Region> GetRegion() {
    const int region = sRegion.load();
    if (region == kUnknown) {
        return std::nullopt;
    }
    return static_cast<Language::Region>(region);
}

} // namespace Paperboat::GameLanguage

namespace {

uint8_t* LoadFromArchive(const char* archivePath, uint32_t msgID, int32_t section, std::optional<int32_t> index) {
    namespace Language = Paperboat::Language;
    if (archivePath == nullptr) {
        return nullptr;
    }
    auto* archive = static_cast<uint8_t*>(GameEngine_GetDataExact(archivePath));
    const size_t size = GameEngine_GetSizeExact(archivePath);
    if (archive == nullptr || !index) {
        return nullptr;
    }
    const std::optional<size_t> offset = Language::FindMessage(archive, size, section, *index);
    if (!offset) {
        SPDLOG_WARN("[Language] Message {:#x} missing from {}; showing English", msgID, archivePath);
        return nullptr;
    }
    return archive + *offset;
}

} // namespace

extern "C" uint8_t* GameLanguage_LoadMessage(uint32_t msgID) {
    const int32_t section = static_cast<int32_t>(msgID >> 16);
    return LoadFromArchive(
        Paperboat::Language::ArchivePath(gCurrentLanguage), msgID, section,
        Paperboat::Language::PalMessageIndex(section, static_cast<int32_t>(msgID & 0xFFFF))
    );
}

extern "C" uint8_t* GameLanguage_LoadPalMessage(int32_t section, int32_t index) {
    const auto msgID = (static_cast<uint32_t>(section) << 16) | static_cast<uint32_t>(index & 0xFFFF);
    return LoadFromArchive(Paperboat::Language::PalArchivePath(gCurrentLanguage), msgID, section, index);
}

extern "C" int32_t GameLanguage_PauseMenuPalMessage(int32_t pauseMessage) {
    return Paperboat::PauseMenu::PalMessage(pauseMessage);
}

extern "C" int32_t GameLanguage_PauseMenuPalText(int32_t pauseMessage) {
    return Paperboat::PauseMenu::PalMenuMessage(pauseMessage).value_or(-1);
}

extern "C" int32_t GameLanguage_UsesPalMenus(void) {
    const std::optional<Paperboat::Language::Region> region = Paperboat::GameLanguage::GetRegion();
    return region && Paperboat::FileMenu::UsesPalLayout(*region, gCurrentLanguage);
}

extern "C" int32_t GameLanguage_IsPalRom(void) {
    return Paperboat::GameLanguage::CurrentRegion() == Paperboat::Language::Region::Pal;
}

extern "C" int32_t GameLanguage_PalImageLanguage(void) {
    constexpr int32_t kPalImageLanguages = 4; // LANGUAGE_EN..LANGUAGE_ES
    if (!GameLanguage_UsesPalMenus() || gCurrentLanguage < 0 || gCurrentLanguage >= kPalImageLanguages) {
        return 0; // LANGUAGE_EN
    }
    return gCurrentLanguage;
}

extern "C" int32_t GameLanguage_FileMenuPalMessage(int32_t usMessage) {
    return Paperboat::FileMenu::PalMessageIndex(usMessage).value_or(-1);
}
