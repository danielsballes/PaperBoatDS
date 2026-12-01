#pragma once

#include "port/DevTools/JumpLogic.h"

#include <optional>

// The game side of the debug jump tools: warp to a map entrance, or start a
// battle where the player stands, through the game's own map change and the DX
// debug menu's battle start. The UI posts a jump from its thread; the jump runs
// at the start of the next game frame, on the game thread (set_game_mode() runs
// the new mode's init right away, so it must never be called from the UI).
namespace Paperboat::DebugJump {

// Where the game is, as published by the game thread once per frame.
struct Snapshot {
    Jump::GameState state;
    int32_t area = -1;
    int32_t map = -1;
    int32_t entry = -1;
    int32_t storyProgress = 0;
    int32_t battleId = -1; // valid in battle
};

// The game's areas, maps and battle formations. Built once, read-only after.
const Jump::Catalog& GetCatalog();

Snapshot GetSnapshot();

// Queues a jump for the next game frame, replacing one still queued, and
// remembers it as the jump the on-screen button repeats. Returns its ticket.
uint32_t Request(const Jump::Target& target);
bool HasPending();
Jump::Report LastReport();

// The last requested jump, stored in a CVar across sessions.
std::optional<Jump::Target> LastJump();

} // namespace Paperboat::DebugJump
