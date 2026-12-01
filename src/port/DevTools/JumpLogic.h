#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Engine-free logic behind the debug jump tools (Dev Tools > Jump): what a jump
// is, whether the game can take one right now, and how a jump is named, stored
// and handed from the UI thread to the game thread. DebugJump.cpp fills these
// structures from the game's own tables and performs the jump on the game thread.

namespace Paperboat::Jump {

// The game's map and battle tables, reduced to what the jump tools show and check.
struct MapInfo {
    std::string name; // "kmr_20"
    int32_t entryCount = 0;
};

struct AreaInfo {
    std::string name; // "kmr" (gAreas id without "area_")
    std::vector<MapInfo> maps;
};

struct BattleAreaInfo {
    std::string name;                    // "kpa2", as in BTL_KPA2_FORMATION_01
    std::vector<std::string> formations; // one label per formation, see FormationLabel
    std::vector<std::string> stages;     // the map id each stage is named after
};

struct Catalog {
    std::vector<AreaInfo> areas;
    std::vector<BattleAreaInfo> battleAreas;
};

enum class Kind : uint8_t {
    Map,
    Battle,
};

struct Target {
    Kind kind = Kind::Map;

    // Map: indexes into Catalog::areas and AreaInfo::maps, plus the entrance.
    int32_t area = 0;
    int32_t map = 0;
    int32_t entry = 0;
    // Map: GB_StoryProgress to set before warping, so story-gated scenes play.
    std::optional<int32_t> storyProgress;

    // Battle: indexes into Catalog::battleAreas, BattleAreaInfo::formations and
    // BattleAreaInfo::stages. Stage -1 keeps the formation's own stage.
    int32_t battleArea = 0;
    int32_t formation = 0;
    int32_t stage = -1;

    bool operator==(const Target&) const = default;
};

// GB_StoryProgress is a signed byte.
constexpr int32_t kMinStoryProgress = -128;
constexpr int32_t kMaxStoryProgress = 127;

// The game's battle id: battle area in the high byte, formation index in the low byte
// (UNPACK_BTL_AREA and UNPACK_BTL_INDEX in include/macros.h).
constexpr int32_t PackBattleId(int32_t battleArea, int32_t formation) {
    return (battleArea << 8) | formation;
}

enum class TargetError : uint8_t {
    None,
    BadArea,
    BadMap,
    BadEntry,
    BadStoryProgress,
    BadBattleArea,
    BadFormation,
    BadStage,
};

TargetError CheckTarget(const Target& target, const Catalog& catalog);
const char* DescribeTargetError(TargetError error);

// Game modes (enum GameMode in include/game_modes.h) and encounter states (enum
// EncounterStates in include/enums.h) as the game numbers them. DebugJump.cpp
// static_asserts that they still match.
namespace GameMode {
    constexpr int32_t kStartup = 0;
    constexpr int32_t kLogos = 1;
    constexpr int32_t kTitleScreen = 2;
    constexpr int32_t kEnterDemoWorld = 3;
    constexpr int32_t kEnterWorld = 4;
    constexpr int32_t kWorld = 5;
    constexpr int32_t kChangeMap = 6;
    constexpr int32_t kGameOver = 7;
    constexpr int32_t kBattle = 8;
    constexpr int32_t kEndBattle = 9;
    constexpr int32_t kPause = 10;
    constexpr int32_t kUnpause = 11;
    constexpr int32_t kFileSelect = 12;
    constexpr int32_t kEndFileSelect = 13;
    constexpr int32_t kIntro = 14;
    constexpr int32_t kDemo = 15;
} // namespace GameMode

constexpr int32_t kEncounterNeutral = 2;

// The parts of the game's state that decide whether a jump can start now.
struct GameState {
    int32_t gameMode = GameMode::kStartup;
    int32_t encounterState = 0;
    int32_t demoState = 0; // non-zero while the title screen's demo reel plays
};

enum class Blocker : uint8_t {
    None,
    NoFileLoaded, // logos, title screen, file select, intro or demo reel
    NotInWorld,   // battle, pause menu, map change or game over
    Busy,         // an encounter or conversation is starting, running or ending
};

// Both kinds of jump need a loaded file, the overworld and no encounter in
// flight: a warp is a map change, and a battle starts from an encounter.
Blocker CheckGameState(const GameState& state);
const char* DescribeBlocker(Blocker blocker);

// "Goomba x2, Paragoomba": each actor once, in formation order, with its count.
// An empty name (an actor type with no known name) shows as "?".
std::string FormationLabel(const std::vector<std::string>& actorNames);

// For the window, the on-screen button and the log: "kkj_13 entry 0",
// "kkj_13 entry 0, story -128", "kpa2 #1 Intro Bowser", "kpa2 #1 Intro Bowser, stage kkj_13".
// An invalid target gives "?".
std::string DescribeTarget(const Target& target, const Catalog& catalog);

// A jump as stored in a CVar: "map kkj_13 0", "map kkj_13 0 story -128",
// "battle kpa2 1 -1" (area, formation, stage). Names instead of indexes keep
// it readable in paperboat.cfg.json. Formatting an invalid target gives "".
std::string FormatTarget(const Target& target, const Catalog& catalog);
// Anything malformed, unknown or out of range gives nullopt.
std::optional<Target> ParseTarget(std::string_view text, const Catalog& catalog);

// A jump handed from the UI thread to the game thread, and how it went.
struct Job {
    uint32_t ticket = 0;
    Target target;
};

struct Report {
    uint32_t ticket = 0; // 0 until the first job finishes
    bool started = false;
    std::string message;
};

// One pending job: posting again before the game thread takes it replaces it.
class Channel {
public:
    // UI thread. Returns the job's ticket, never 0.
    uint32_t Post(const Target& target);
    bool HasPending() const;
    Report LastReport() const;

    // Game thread.
    std::optional<Job> Take();
    void Finish(uint32_t ticket, bool started, std::string message);

private:
    mutable std::mutex mMutex;
    uint32_t mNextTicket = 1;
    std::optional<Job> mPending;
    Report mReport;
};

} // namespace Paperboat::Jump
