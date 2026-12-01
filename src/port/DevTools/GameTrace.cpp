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

constexpr int32_t kApiStatusBlock = 0;       // ApiStatus_BLOCK in include/evt.h
constexpr uint32_t kFirstBlockReport = 300;  // ~10 s at the game's 30 Hz logic rate
constexpr uint32_t kRepeatBlockReport = 900; // then every ~30 s while it stays blocked
constexpr uint32_t kTaggedReportsInFull = 20;
constexpr uint32_t kTaggedReportEvery = 1000;

struct BlockedCall {
    const void* func = nullptr;
    uint32_t frames = 0;
};

std::unordered_map<const void*, BlockedCall> sBlockedCalls;
uint32_t sTaggedValuesSeen = 0;

// Mirrors for GameTrace_GetStats, read from the render thread.
std::atomic<uint64_t> sStatGameFrames { 0 };
std::atomic<int32_t> sStatGameMode { 0 };
std::atomic<int32_t> sStatBattleState { 0 };
std::atomic<int32_t> sStatBattleSubState { 0 };
std::atomic<uint32_t> sStatBlockedReports { 0 };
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

} // namespace

extern "C" void GameTrace_Frame(void) {
    if (!sHaveFrameState || CurGameModeID != sGameMode) {
        SPDLOG_INFO("[GameTrace] game mode {} -> {}", sHaveFrameState ? sGameMode : -1, CurGameModeID);
        sGameMode = CurGameModeID;
    }
    if (!sHaveFrameState || gBattleState != sBattleState || gBattleSubState != sBattleSubState) {
        SPDLOG_INFO(
            "[GameTrace] battle state {}/{} -> {}/{}", sBattleState, sBattleSubState, gBattleState, gBattleSubState
        );
        sBattleState = gBattleState;
        sBattleSubState = gBattleSubState;
    }
    sHaveFrameState = true;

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

    if (call.frames == kFirstBlockReport
        || (call.frames > kFirstBlockReport && (call.frames - kFirstBlockReport) % kRepeatBlockReport == 0))
    {
        sStatBlockedReports.fetch_add(1, std::memory_order_relaxed);
        SPDLOG_WARN(
            "[GameTrace] script {} blocked in {} for {} frames (game mode {}, battle state {}/{})", script,
            DescribeAddress(func), call.frames, CurGameModeID, gBattleState, gBattleSubState
        );
    }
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
    out->blockedReports = sStatBlockedReports.load(std::memory_order_relaxed);
    out->taggedValues = sStatTaggedValues.load(std::memory_order_relaxed);
}
