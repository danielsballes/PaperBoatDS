#include "GameTrace.h"

#include <atomic>
#include <cinttypes>
#include <cstdio>
#include <string>
#include <unordered_map>

#include <spdlog/spdlog.h>

#if defined(__linux__) || defined(__APPLE__) || defined(__ANDROID__)
#include <dlfcn.h>
#define GAMETRACE_HAVE_DLADDR 1
#endif

extern "C" {
extern int32_t CurGameModeID;
extern int32_t gBattleState;
extern int32_t gBattleSubState;
}

namespace {

// All of this runs on the game thread (step_game_loop and the script engine),
// so no locking.

constexpr int32_t kApiStatusBlock = 0; // ApiStatus_BLOCK in include/evt.h
constexpr int32_t kGameModeBattle = 8; // GAME_MODE_BATTLE in include/game_modes.h
constexpr uint32_t kGameRate = 30;     // the game's logic runs at 30 Hz
// Many script calls block on purpose for as long as their owner exists (enemy AI,
// texture scrolling, dialogue), so a blocked call alone means nothing. A battle
// whose state hasn't changed for this long is stuck: the longest healthy one seen
// is the prologue Bowser intro, ~24 s.
constexpr uint32_t kBattleStallFrames = 60 * kGameRate;
constexpr uint32_t kBattleStallRepeatFrames = 120 * kGameRate;
constexpr uint32_t kBlockedCallReportFrames = 10 * kGameRate; // listed in a stall report from here
constexpr size_t kMaxCallsPerReport = 16;
constexpr uint32_t kTaggedReportsInFull = 20;
constexpr uint32_t kTaggedReportEvery = 1000;

struct BlockedCall {
    const void* func = nullptr;
    uint32_t frames = 0;    // consecutive calls returning BLOCK
    uint64_t lastFrame = 0; // game frame of the last call, to skip scripts that ended
};

std::unordered_map<const void*, BlockedCall> sBlockedCalls;
uint32_t sTaggedValuesSeen = 0;
uint64_t sGameFrame = 0;
uint64_t sFramesSinceFlowChange = 0;

// Mirrors for GameTrace_GetStats, read from the render thread.
std::atomic<uint64_t> sStatGameFrames { 0 };
std::atomic<int32_t> sStatGameMode { 0 };
std::atomic<int32_t> sStatBattleState { 0 };
std::atomic<int32_t> sStatBattleSubState { 0 };
std::atomic<uint32_t> sStatFlowStalls { 0 };
std::atomic<uint32_t> sStatTaggedValues { 0 };

bool sHaveFrameState = false;
int32_t sGameMode = 0;
int32_t sBattleState = 0;
int32_t sBattleSubState = 0;

// "func_name+0x1c" when the symbol is exported, otherwise "lib.so+0x123456",
// which `llvm-addr2line -e lib.so 0x123456` resolves against an unstripped build.
std::string DescribeAddress(const void* addr) {
    char buf[256];
#ifdef GAMETRACE_HAVE_DLADDR
    Dl_info info {};
    if (addr != nullptr && dladdr(addr, &info) != 0) {
        const uintptr_t a = reinterpret_cast<uintptr_t>(addr);
        if (info.dli_sname != nullptr && info.dli_saddr != nullptr) {
            std::snprintf(
                buf, sizeof(buf), "%s+0x%" PRIxPTR, info.dli_sname, a - reinterpret_cast<uintptr_t>(info.dli_saddr)
            );
            return buf;
        }
        if (info.dli_fname != nullptr && info.dli_fbase != nullptr) {
            const char* file = info.dli_fname;
            for (const char* p = info.dli_fname; *p != '\0'; p++) {
                if (*p == '/') {
                    file = p + 1;
                }
            }
            std::snprintf(buf, sizeof(buf), "%s+0x%" PRIxPTR, file, a - reinterpret_cast<uintptr_t>(info.dli_fbase));
            return buf;
        }
    }
#endif
    std::snprintf(buf, sizeof(buf), "%p", addr);
    return buf;
}

// One warning for a battle that stopped advancing, listing the script calls that
// have been blocked for a while and were still being called last frame.
void ReportBattleStall() {
    sStatFlowStalls.fetch_add(1, std::memory_order_relaxed);
    SPDLOG_WARN(
        "[GameTrace] battle stalled: state {}/{} unchanged for {} s", gBattleState, gBattleSubState,
        sFramesSinceFlowChange / kGameRate
    );
    size_t listed = 0;
    size_t skipped = 0;
    for (auto it = sBlockedCalls.begin(); it != sBlockedCalls.end();) {
        const BlockedCall& call = it->second;
        if (sGameFrame - call.lastFrame > 1) {
            // The script ended while blocked; forget it.
            it = sBlockedCalls.erase(it);
            continue;
        }
        if (call.frames >= kBlockedCallReportFrames) {
            if (listed < kMaxCallsPerReport) {
                SPDLOG_WARN(
                    "[GameTrace]   script {} blocked in {} for {} s", it->first, DescribeAddress(call.func),
                    call.frames / kGameRate
                );
                listed++;
            } else {
                skipped++;
            }
        }
        ++it;
    }
    if (listed == 0) {
        SPDLOG_WARN(
            "[GameTrace]   no script call has been blocked for {} s or more", kBlockedCallReportFrames / kGameRate
        );
    } else if (skipped > 0) {
        SPDLOG_WARN("[GameTrace]   ... and {} more", skipped);
    }
}

} // namespace

extern "C" void GameTrace_Frame(void) {
    sGameFrame++;
    sFramesSinceFlowChange++;
    if (!sHaveFrameState || CurGameModeID != sGameMode) {
        SPDLOG_INFO("[GameTrace] game mode {} -> {}", sHaveFrameState ? sGameMode : -1, CurGameModeID);
        sGameMode = CurGameModeID;
        sFramesSinceFlowChange = 0;
    }
    if (!sHaveFrameState || gBattleState != sBattleState || gBattleSubState != sBattleSubState) {
        SPDLOG_INFO(
            "[GameTrace] battle state {}/{} -> {}/{}", sBattleState, sBattleSubState, gBattleState, gBattleSubState
        );
        sBattleState = gBattleState;
        sBattleSubState = gBattleSubState;
        sFramesSinceFlowChange = 0;
    }
    sHaveFrameState = true;

    if (CurGameModeID == kGameModeBattle
        && (sFramesSinceFlowChange == kBattleStallFrames
            || (sFramesSinceFlowChange > kBattleStallFrames
                && (sFramesSinceFlowChange - kBattleStallFrames) % kBattleStallRepeatFrames == 0)))
    {
        ReportBattleStall();
    }

    sStatGameFrames.fetch_add(1, std::memory_order_relaxed);
    sStatGameMode.store(CurGameModeID, std::memory_order_relaxed);
    sStatBattleState.store(gBattleState, std::memory_order_relaxed);
    sStatBattleSubState.store(gBattleSubState, std::memory_order_relaxed);
}

extern "C" void GameTrace_EvtCall(const void* script, const void* func, int32_t status, int32_t initialCall) {
    if (status != kApiStatusBlock) {
        sBlockedCalls.erase(script);
        return;
    }

    BlockedCall& call = sBlockedCalls[script];
    if (initialCall || call.func != func) {
        call.func = func;
        call.frames = 0;
    }
    call.frames++;
    call.lastFrame = sGameFrame;
    // Reported only when a battle stalls (ReportBattleStall); on its own a blocked
    // call is usually an AI or animation loop doing its job.
}

extern "C" void GameTrace_TaggedValue(const char* where, intptr_t value, const void* script) {
    sTaggedValuesSeen++;
    sStatTaggedValues.store(sTaggedValuesSeen, std::memory_order_relaxed);
    if (sTaggedValuesSeen <= kTaggedReportsInFull || sTaggedValuesSeen % kTaggedReportEvery == 0) {
        SPDLOG_WARN(
            "[GameTrace] tagged pointer 0x{:016x} in {} (script {}, game mode {}, battle state {}/{}, "
            "seen {} times)",
            static_cast<uintptr_t>(value), where, script, CurGameModeID, gBattleState, gBattleSubState,
            sTaggedValuesSeen
        );
    }
}

extern "C" void GameTrace_GetStats(GameTraceStats* out) {
    out->gameFrames = sStatGameFrames.load(std::memory_order_relaxed);
    out->gameMode = sStatGameMode.load(std::memory_order_relaxed);
    out->battleState = sStatBattleState.load(std::memory_order_relaxed);
    out->battleSubState = sStatBattleSubState.load(std::memory_order_relaxed);
    out->flowStalls = sStatFlowStalls.load(std::memory_order_relaxed);
    out->taggedValues = sStatTaggedValues.load(std::memory_order_relaxed);
}
