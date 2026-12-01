#include "DebugJump.h"

#include "port/ActorTypeNames.h"
#include "port/ShipInit.hpp"
#include "port/hooks/Events.h"
#include "port/ui/cvar_prefixes.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/spdlog.h>

#include <array>
#include <atomic>
#include <string>

#include "common.h"
#include "game_modes.h"
#include "battle/battle.h"

extern "C" {
extern s32 CurGameModeID;
// Defined in src/dx/debug_menu.c: starts a battle through a dummy encounter that
// encounter.c knows to leave alone once the battle ends.
void dx_debug_begin_battle_with_IDs(s16 battle, s16 stage);
}

namespace Jump = Paperboat::Jump;

static_assert(Jump::GameMode::kStartup == GAME_MODE_STARTUP);
static_assert(Jump::GameMode::kLogos == GAME_MODE_LOGOS);
static_assert(Jump::GameMode::kTitleScreen == GAME_MODE_TITLE_SCREEN);
static_assert(Jump::GameMode::kEnterDemoWorld == GAME_MODE_ENTER_DEMO_WORLD);
static_assert(Jump::GameMode::kEnterWorld == GAME_MODE_ENTER_WORLD);
static_assert(Jump::GameMode::kWorld == GAME_MODE_WORLD);
static_assert(Jump::GameMode::kChangeMap == GAME_MODE_CHANGE_MAP);
static_assert(Jump::GameMode::kGameOver == GAME_MODE_GAME_OVER);
static_assert(Jump::GameMode::kBattle == GAME_MODE_BATTLE);
static_assert(Jump::GameMode::kEndBattle == GAME_MODE_END_BATTLE);
static_assert(Jump::GameMode::kPause == GAME_MODE_PAUSE);
static_assert(Jump::GameMode::kUnpause == GAME_MODE_UNPAUSE);
static_assert(Jump::GameMode::kFileSelect == GAME_MODE_FILE_SELECT);
static_assert(Jump::GameMode::kEndFileSelect == GAME_MODE_END_FILE_SELECT);
static_assert(Jump::GameMode::kIntro == GAME_MODE_INTRO);
static_assert(Jump::GameMode::kDemo == GAME_MODE_DEMO);
static_assert(Jump::kEncounterNeutral == ENCOUNTER_STATE_NEUTRAL);

namespace {

constexpr const char* kLastJumpCVar = CVAR_DEVELOPER_TOOLS("Jump.Last");

// Battle areas with formations of their own, named as in BTL_AREA_* (include/battle/battle.h).
// The AUX entries after BTL_AREA_DIG only hold extra enemy data.
constexpr std::array<const char*, BTL_AREA_DIG + 1> kBattleAreaNames = {
    "kmr_1", "kmr_2", "kmr_3", "mac",  "hos", "nok",  "trd_1", "trd_2", "trd_3", "iwa",
    "sbk",   "isk_1", "isk_2", "mim",  "arn", "dgb",  "omo",   "omo2",  "omo3",  "kgr",
    "jan",   "jan2",  "kzn",   "kzn2", "flo", "flo2", "tik",   "tik2",  "tik3",  "sam",
    "sam2",  "pra",   "pra2",  "pra3", "kpa", "kpa2", "kpa3",  "kpa4",  "kkj",   "dig",
};
static_assert(BTL_AREA_KPA2 == 0x23 && BTL_AREA_DIG == 0x27);

Jump::Catalog BuildCatalog() {
    Jump::Catalog catalog;

    // gAreas is zero-terminated.
    for (size_t a = 0; a < ARRAY_COUNT(gAreas) && gAreas[a].maps != nullptr; a++) {
        const AreaConfig& area = gAreas[a];
        Jump::AreaInfo info;
        const std::string id = area.id != nullptr ? area.id : "?";
        info.name = id.rfind("area_", 0) == 0 ? id.substr(5) : id;
        for (s32 m = 0; m < area.mapCount; m++) {
            const MapConfig& map = area.maps[m];
            info.maps.push_back(
                { map.id != nullptr ? map.id : "?", map.settings != nullptr ? map.settings->entryCount : 0 }
            );
        }
        catalog.areas.push_back(std::move(info));
    }

    for (size_t a = 0; a < kBattleAreaNames.size(); a++) {
        const BattleArea& area = gBattleAreas[a];
        Jump::BattleAreaInfo info;
        info.name = kBattleAreaNames[a];
        if (area.battles != nullptr) {
            // Zero-terminated.
            for (const Battle* battle = *area.battles; battle->formation != nullptr; battle++) {
                std::vector<std::string> actors;
                for (s32 i = 0; i < battle->formationSize; i++) {
                    const ActorBlueprint* actor = (*battle->formation)[i].actor;
                    const char* name = actor != nullptr ? ActorTypeNames_Get(actor->type) : nullptr;
                    actors.emplace_back(name != nullptr ? name : "");
                }
                info.formations.push_back(Jump::FormationLabel(actors));
            }
        }
        if (area.stages != nullptr) {
            for (const StageListRow* row = *area.stages; row->name != nullptr; row++) {
                info.stages.emplace_back(row->name);
            }
        }
        catalog.battleAreas.push_back(std::move(info));
    }

    size_t maps = 0;
    size_t formations = 0;
    for (const auto& area : catalog.areas) {
        maps += area.maps.size();
    }
    for (const auto& area : catalog.battleAreas) {
        formations += area.formations.size();
    }
    SPDLOG_INFO(
        "[DebugJump] Catalog: {} areas, {} maps, {} battle areas, {} formations", catalog.areas.size(), maps,
        catalog.battleAreas.size(), formations
    );
    return catalog;
}

Jump::Channel sChannel;

std::atomic<int32_t> sGameMode { 0 };
std::atomic<int32_t> sEncounterState { 0 };
std::atomic<int32_t> sDemoState { 0 };
std::atomic<int32_t> sArea { -1 };
std::atomic<int32_t> sMap { -1 };
std::atomic<int32_t> sEntry { -1 };
std::atomic<int32_t> sStoryProgress { 0 };
std::atomic<int32_t> sBattleId { -1 };

void Publish() {
    sGameMode = CurGameModeID;
    sEncounterState = gEncounterState;
    sDemoState = gGameStatusPtr->demoState;
    sArea = gGameStatusPtr->areaID;
    sMap = gGameStatusPtr->mapID;
    sEntry = gGameStatusPtr->entryID;
    sStoryProgress = static_cast<s8>(evt_get_variable(nullptr, GB_StoryProgress));
    sBattleId = gCurrentBattleID;
}

// Same steps as goto_map() (src/evt/map_api.c) and the DX menu's warp.
void WarpToMap(const Jump::Target& target) {
    if (target.storyProgress) {
        evt_set_variable(nullptr, GB_StoryProgress, *target.storyProgress);
    }
    gGameStatusPtr->areaID = target.area;
    gGameStatusPtr->mapID = target.map;
    gGameStatusPtr->entryID = target.entry;
    set_map_transition_effect(TRANSITION_STANDARD);
    set_game_mode(GAME_MODE_CHANGE_MAP);
    play_ambient_sounds(AMBIENT_SILENCE, 1);
}

void StartBattle(const Jump::Target& target) {
    dx_debug_begin_battle_with_IDs(
        static_cast<s16>(Jump::PackBattleId(target.battleArea, target.formation)), static_cast<s16>(target.stage)
    );
}

void RunPendingJump() {
    const std::optional<Jump::Job> job = sChannel.Take();
    if (!job) {
        return;
    }
    const Jump::Catalog& catalog = Paperboat::DebugJump::GetCatalog();
    const std::string what = Jump::DescribeTarget(job->target, catalog);

    const Jump::TargetError error = Jump::CheckTarget(job->target, catalog);
    if (error != Jump::TargetError::None) {
        const std::string message = std::string("Jump refused: ") + Jump::DescribeTargetError(error);
        SPDLOG_WARN("[DebugJump] {} ({})", message, what);
        sChannel.Finish(job->ticket, false, message);
        return;
    }
    const Jump::GameState state { CurGameModeID, gEncounterState, gGameStatusPtr->demoState };
    const Jump::Blocker blocker = Jump::CheckGameState(state);
    if (blocker != Jump::Blocker::None) {
        const std::string message = std::string("Can't jump now: ") + Jump::DescribeBlocker(blocker);
        SPDLOG_WARN(
            "[DebugJump] {} ({}; game mode {}, encounter state {})", message, what, state.gameMode, state.encounterState
        );
        sChannel.Finish(job->ticket, false, message);
        return;
    }

    if (job->target.kind == Jump::Kind::Map) {
        SPDLOG_INFO("[DebugJump] Warping to {}", what);
        WarpToMap(job->target);
    } else {
        SPDLOG_INFO(
            "[DebugJump] Starting battle {} (id 0x{:04X})", what,
            Jump::PackBattleId(job->target.battleArea, job->target.formation)
        );
        StartBattle(job->target);
    }
    sChannel.Finish(job->ticket, true, (job->target.kind == Jump::Kind::Map ? "Warped to " : "Started ") + what);
}

void RegisterDebugJump() {
    REGISTER_LISTENER(GameFrameUpdate, EVENT_PRIORITY_NORMAL, [](IEvent*) {
        Publish();
        RunPendingJump();
    });
}

RegisterShipInitFunc sInitDebugJump(RegisterDebugJump);

} // namespace

namespace Paperboat::DebugJump {

const Jump::Catalog& GetCatalog() {
    static const Jump::Catalog sCatalog = BuildCatalog();
    return sCatalog;
}

Snapshot GetSnapshot() {
    Snapshot snapshot;
    snapshot.state = { sGameMode.load(), sEncounterState.load(), sDemoState.load() };
    snapshot.area = sArea;
    snapshot.map = sMap;
    snapshot.entry = sEntry;
    snapshot.storyProgress = sStoryProgress;
    snapshot.battleId = sBattleId;
    return snapshot;
}

uint32_t Request(const Jump::Target& target) {
    const std::string text = Jump::FormatTarget(target, GetCatalog());
    if (!text.empty()) {
        CVarSetString(kLastJumpCVar, text.c_str());
        CVarSave();
    }
    return sChannel.Post(target);
}

bool HasPending() {
    return sChannel.HasPending();
}

Jump::Report LastReport() {
    return sChannel.LastReport();
}

std::optional<Jump::Target> LastJump() {
    const char* text = CVarGetString(kLastJumpCVar, "");
    return Jump::ParseTarget(text != nullptr ? text : "", GetCatalog());
}

} // namespace Paperboat::DebugJump
