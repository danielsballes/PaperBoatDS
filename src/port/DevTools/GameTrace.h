#ifndef PORT_GAME_TRACE_H
#define PORT_GAME_TRACE_H

#include <stdint.h>

// Lightweight, always-on game-flow trace for bugs that leave no other trace,
// such as the prologue Bowser battle staying black on Android with heap pointer
// tagging on while the music keeps playing. Everything goes to Paperboat.log:
//
// - every game mode and battle state/substate change (info), so the last line
//   says where the flow stopped;
// - a script API call that keeps returning ApiStatus_BLOCK for seconds (warn),
//   named through dladdr, since a script waiting forever is what a black screen
//   with music usually is;
// - an Android-tagged pointer (non-zero, non-0xFF top byte) reaching the script
//   variable code (warn), which classifies values by numeric range.
//
// Cheap enough to leave in release builds: one comparison per frame and per
// script call, logging only on change.

#ifdef __cplusplus
extern "C" {
#endif

// Once per game frame, from step_game_loop.
void GameTrace_Frame(void);

// After every script API call, with what it returned.
void GameTrace_EvtCall(const void* script, const void* func, int32_t status, int32_t initialCall);

// A tagged pointer seen where scripts handle values; `where` names the caller.
void GameTrace_TaggedValue(const char* where, intptr_t value, const void* script);

// Snapshot for the debug overlay. Written on the game thread, read on the render
// thread: every field is copied from atomics.
typedef struct GameTraceStats {
    uint64_t gameFrames;      // step_game_loop calls since start
    int32_t gameMode;
    int32_t battleState;
    int32_t battleSubState;
    uint32_t blockedReports;  // "script blocked" warnings logged
    uint32_t taggedValues;    // tagged pointers seen by the script engine
} GameTraceStats;

void GameTrace_GetStats(GameTraceStats* out);

#ifdef __cplusplus
}
#endif

// True for an Android heap pointer tag in the top byte. 0x00 and 0xFF are plain
// positive and negative values (script variables are large negative numbers).
#define GAMETRACE_IS_TAGGED(value) \
    ((((uintptr_t) (value)) >> 56) != 0 && (((uintptr_t) (value)) >> 56) != 0xFF)

#endif // PORT_GAME_TRACE_H
